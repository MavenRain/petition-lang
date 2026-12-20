/* Resolve all inputs before writing. The host supplies the slots,
   program keys and current pairs to the dedicated reader. */
#include "store/internal.h"
#include "store/target.h"
#include <strings.h>

typedef enum { BIND_FILE, NEW_FILE, CHECK_FILE } Operation;

static int issue(Store *s, const GgufRequest *req, GgufError *e) {
  char detail[192];
  unsigned i;
  for (i = 0; i < req->count; i++) {
    if (e->id && req->entries[i].id != e->id) continue;
    s->focus = (int)req->entries[i].slot;
    break;
  }
  snprintf(detail,sizeof detail,"check the exact route and file at byte %zu",e->byte);
  return fault(s,e->code,detail);
}

static int invalid_route(Store *s) {
  return fault(s,"G_ROUTE","supply one to four different slots with increasing IDs from 1 to 255");
}

static int route_id(const char *text, unsigned *id) {
  unsigned i, x = 0;
  if (!*text || *text == '0') return 0;
  for (i = 0; text[i]; i++) {
    if (i == 3 || text[i] < '0' || text[i] > '9') return 0;
    x = x*10+(unsigned)(text[i]-'0');
  }
  if (x > UINT8_MAX) return 0;
  *id = x;
  return 1;
}

static int resolve(Store *s, const Machine *m, GgufRequest *req, int count, char **args) {
  unsigned step = s->db ? 2 : 4, i, j;
  s->focus = 0;
  s->request = NULL;
  if (count <= 0 || (unsigned)count > GGUF_ROUTES*step || (unsigned)count%step)
    return invalid_route(s);
  req->count = (unsigned)count/step;
  for (i = 0; i < req->count; i++) {
    GgufRoute *r = req->entries+i;
    const char *name = args[i*step+1];
    const Slot *slot;
    for (j = 0; j <= NAME_LIMIT && name[j]; j++) {}
    s->focus = 0;
    s->request = NULL;
    if (!j || j > NAME_LIMIT) return fault(s,"STORE_NAME","choose a checked binding");
    s->request = name;
    s->focus = name_slot(s,name);
    if (!s->focus) return fault(s,"STORE_NAME","the binding is absent");
    slot = s->slots+s->focus;
    r->slot = (unsigned)s->focus;
    if (!route_id(args[i*step],&r->id) || (i && req->entries[i-1].id >= r->id))
      return invalid_route(s);
    for (j = 0; j < i; j++) if (r->slot == req->entries[j].slot) return invalid_route(s);
    r->program.table = kernel_table(m,name,NULL,NULL);
    if (slot->profile != KERNEL || !r->program.table)
      return fault(s,"STORE_TARGET","choose a checked issue table");
    memcpy(r->program.key,s->db ? slot->old.digest : slot->now.digest,32);
  }
  return 1;
}

static int external_pair(Store *s, GgufRoute *r, char **files) {
  GgufError error;
  RomError e;
  uint8_t *both;
  size_t nw, nc;
  e = rom_sizes(r->program.table,&nw,&nc);
  if (e != ROM_OK) return fault(s,rom_code(e),rom_cause(e));
  both = space(s,nw+nc);
  if (!both) return 0;
  if (!gguf_read_pair(files[0],both,nw,&error) || !gguf_read_pair(files[1],both+nw,nc,&error))
    return fault(s,error.code,"read the complete weight and certificate files");
  r->weights.data = both;
  r->weights.size = nw;
  r->certificate.data = both+nw;
  r->certificate.size = nc;
  return 1;
}

static int stale(Store *s) {
  return fault(s,"STORE_ROUTE","register this exact entry, base and certificate at a unique route");
}

/* A stale row must stay visible even if it has an invalid BLOB.
   Check both coordinates. A duplicate in either position fails. */
static int read_route(Store *s, const GgufRoute *r, GgufBinding *out) {
  sqlite3_stmt *q;
  const unsigned char *hash;
  const void *p;
  int rc, ok = 0;
  if (!prepare(s,&q,"SELECT slot,hash,id,CASE WHEN typeof(binding)='blob' AND length(binding)=?3 "
                    "THEN binding END FROM routes WHERE slot=?1 OR id=?2")) return 0;
  if (sqlite3_bind_int(q,1,(int)r->slot) || sqlite3_bind_int(q,2,(int)r->id) ||
      sqlite3_bind_int(q,3,GGUF_BINDING)) return complete(s,q,0);
  rc = sqlite3_step(q);
  if (rc == SQLITE_ROW && sqlite3_column_type(q,0) == SQLITE_INTEGER &&
      sqlite3_column_int64(q,0) == r->slot && sqlite3_column_type(q,1) == SQLITE_TEXT &&
      (hash = sqlite3_column_text(q,1)) && sqlite3_column_bytes(q,1) == 64 &&
      !memcmp(hash,s->slots[r->slot].old.hex,64) &&
      sqlite3_column_type(q,2) == SQLITE_INTEGER && sqlite3_column_int64(q,2) == r->id &&
      sqlite3_column_type(q,3) == SQLITE_BLOB && sqlite3_column_bytes(q,3) == GGUF_BINDING &&
      (p = sqlite3_column_blob(q,3))) {
    memcpy(out->bytes,p,GGUF_BINDING);
    rc = sqlite3_step(q);
    ok = rc == SQLITE_DONE;
  }
  if (!ok && (rc == SQLITE_ROW || rc == SQLITE_DONE)) stale(s);
  return complete(s,q,ok);
}

static int change_route(Store *s, const GgufRoute *r, const GgufBinding *value) {
  sqlite3_stmt *q;
  sqlite3_int64 before = sqlite3_total_changes64(s->db), changes;
  int ok;
  if (!prepare(s,&q,value
        ? "INSERT INTO routes(slot,hash,id,binding) VALUES(?,?,?,?) ON CONFLICT(id) DO NOTHING"
        : "DELETE FROM routes WHERE slot=?")) return 0;
  ok = !sqlite3_bind_int(q,1,(int)r->slot);
  if (value)
    ok = ok && !sqlite3_bind_text(q,2,s->slots[r->slot].old.hex,64,SQLITE_STATIC) &&
         !sqlite3_bind_int(q,3,(int)r->id) &&
         !sqlite3_bind_blob(q,4,value->bytes,GGUF_BINDING,SQLITE_STATIC);
  if (!complete(s,q,ok && sqlite3_step(q) == SQLITE_DONE)) return 0;
  changes = sqlite3_changes64(s->db);
  if ((value && changes != 1) || changes > 1 ||
      sqlite3_total_changes64(s->db)-before != changes) return stale(s);
  return 1;
}

static int save_routes(Store *s, const GgufRequest *req, const char *base) {
  GgufBinding values[GGUF_ROUTES], check;
  GgufError error;
  unsigned i;
  if (!gguf_bind_file(base,req,values,&error)) return issue(s,req,&error);
  /* Clear only the selected slots. This permits exchanging two IDs
     atomically. An ID still in use by another slot remains reserved. */
  for (i = 0; i < req->count; i++) {
    s->focus = (int)req->entries[i].slot;
    if (!change_route(s,req->entries+i,NULL)) return 0;
  }
  for (i = 0; i < req->count; i++) {
    s->focus = (int)req->entries[i].slot;
    if (!change_route(s,req->entries+i,values+i)) return 0;
  }
  for (i = 0; i < req->count; i++) {
    s->focus = (int)req->entries[i].slot;
    if (!read_route(s,req->entries+i,&check)) return 0;
    if (memcmp(check.bytes,values[i].bytes,GGUF_BINDING)) return stale(s);
  }
  return 1;
}

static int sidecar(const char *path) {
  size_t n = 0;
  while (n <= PATH_LIMIT && path[n]) n++;
  return n > PATH_LIMIT || (n >= 8 && !strcasecmp(path+n-8,"-journal")) ||
         (n >= 4 && (!strcasecmp(path+n-4,"-wal") || !strcasecmp(path+n-4,"-shm")));
}

static int prepare_routes(Store *s, const Machine *m, Operation op, int count, char **args) {
  int start = op == NEW_FILE ? 3 : op == BIND_FILE ? 1 : 2;
  unsigned i;
  GgufRequest *req;
  GgufError error;
  if (count < start || (op == NEW_FILE && strcmp(args[1],"-o")))
    return fault(s,"USAGE","use BASE -o NEW, BASE FILE or a binding request");
  req = space(s,sizeof *req);
  if (!req || !resolve(s,m,req,count-start,args+start)) return 0;
  for (i = 0; i < req->count; i++) {
    GgufRoute *r = req->entries+i;
    s->focus = (int)r->slot;
    if (s->db) {
      if (!linked_pair(s,r)) return 0;
      if (op != BIND_FILE) {
        GgufBinding *link = space(s,sizeof *link);
        if (!link || !read_route(s,r,link)) return 0;
        r->registered = link;
      }
    } else if (!external_pair(s,r,args+start+4*i+2)) return 0;
  }
  if (op == BIND_FILE) return save_routes(s,req,args[0]);
  if (op == CHECK_FILE)
    return gguf_check_file(args[0],args[1],req,&error) || issue(s,req,&error);
  if (s->db && sidecar(args[2])) return fault(s,"G_DEST","reserve journal and sidecar paths");
  s->pending = space(s,sizeof *s->pending);
  if (!s->pending) return 0;
  return gguf_stage(s->pending,args[0],args[2],req,&error) || issue(s,req,&error);
}

int publish_routes(Store *s) {
  const GgufRequest *req = s->pending->request;
  GgufError error;
  return gguf_publish(s->pending,&error) || issue(s,req,&error);
}

int route_command(Store *s, int count, char **args) {
  Operation op = !strcmp(args[0],"gguf") ? NEW_FILE :
                 !strcmp(args[0],"bind-gguf") ? BIND_FILE : CHECK_FILE;
  return check_all(s) && prepare_routes(s,&s->checked_kernel,op,count-1,args+1);
}

/* Find the named source slot within the explicit insertion request.
   Leave both images and the complete route check to the proof API. */
int source_routes(Arena *arena, const DeclList *ds, const Machine *m, const char *name,
                  int count, char **args, GgufRequest *request, unsigned *id, Diag *diag) {
  Store s = {0};
  unsigned i;
  int ok;
  s.arena = *arena;
  *id = 0;
  memset(request,0,sizeof *request);
  ok = source_entries(&s,ds) && resolve(&s,m,request,count,args);
  if (ok) {
    for (i = 0; i < request->count; i++)
      if (!strcmp(name,args[4*i+1])) *id = request->entries[i].id;
    if (!*id) ok = fault(&s,"G_ROUTE","select one table from the complete request");
  }
  for (i = 0; ok && i < request->count; i++) {
    s.focus = (int)request->entries[i].slot;
    ok = external_pair(&s,request->entries+i,args+4*i+2);
  }
  *arena = s.arena;
  if (ok) return 0;
  *diag = s.diag;
  return !strcmp(diag->code,"G_IO") || !strcmp(diag->code,"OOM") ? 2 : 1;
}

int source_gguf(Arena *arena, const DeclList *ds, const Machine *m, int write,
                int count, char **args, Diag *diag) {
  Store s = {0};
  int ok;
  s.arena = *arena;
  ok = source_entries(&s,ds) && prepare_routes(&s,m,write ? NEW_FILE : CHECK_FILE,count,args);
  if (ok && write) ok = publish_routes(&s);
  *arena = s.arena;
  if (ok) return 0;
  *diag = s.diag;
  return !strcmp(diag->code,"G_IO") || !strcmp(diag->code,"G_DEST") ||
         !strcmp(diag->code,"USAGE") ? 2 : 1;
}

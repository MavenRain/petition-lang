/* The checking rules select the entry. No command accepts a user key. */
#include "store/internal.h"
#include "store/target.h"

typedef struct {
  RomProgram program;
  size_t nw, nc;
  uint8_t *bytes;
} Pair;

static int success(Store *s, RomError error) {
  return error == ROM_OK || fault(s,rom_code(error),rom_cause(error));
}

static int sizes(Store *s, Pair *b, const Machine *m, const char *name) {
  b->program.table = kernel_table(m,name,NULL,NULL);
  if (!b->program.table) return fault(s,"STORE_TARGET","choose a checked issue table");
  return success(s,rom_sizes(b->program.table,&b->nw,&b->nc));
}

static int read_part(Store *s, const char *path, uint8_t *out, size_t expected) {
  FILE *f = fopen(path,"rb");
  size_t n;
  int next, error;
  if (!f) return fault(s,"IO","cannot open the target input");
  n = fread(out,1,expected,f);
  next = n == expected && !ferror(f) ? fgetc(f) : EOF;
  error = ferror(f);
  if (fclose(f) || error) return fault(s,"IO","cannot read the target input");
  return (n == expected && next == EOF) || success(s,W_SIZE);
}

static int check_pair(Store *s, const Pair *b) {
  return success(s,rom_check(&b->program,b->bytes,b->nw,b->bytes+b->nw,b->nc));
}

/* Size comes only from the checked table. The supplied directory never
   controls allocation. Keep the record unpadded in memory and in SQLite. */
static int make_pair(Store *s, Pair *b, int count, char **files) {
  RomCertificate *c;
  b->bytes = space(s,b->nw+b->nc);
  if (!b->bytes) return 0;
  if (count && !read_part(s,files[0],b->bytes,b->nw)) return 0;
  if (count == 2)
    return read_part(s,files[1],b->bytes+b->nw,b->nc) && check_pair(s,b);
  c = space(s,sizeof *c);
  if (!c) return 0;
  if (!count) {
    RomWeights *w = space(s,sizeof *w);
    if (!w || !success(s,rom_compile(&b->program,w,c))) return 0;
    if (w->size != b->nw) return success(s,W_SIZE);
    memcpy(b->bytes,w->bytes,b->nw);
  } else if (!success(s,rom_certify(&b->program,b->bytes,b->nw,c))) return 0;
  if (c->size != b->nc) return success(s,W_SIZE);
  memcpy(b->bytes+b->nw,c->bytes,b->nc);
  return check_pair(s,b);
}

typedef struct { int count; char **files; } TargetFiles;

/* A commitment needs only the resolved program. The other commands
   use the same whole-file checks as check-weights. */
static int resolve_pair(Arena *arena, const DeclList *ds, const Machine *m, const char *entry,
                        const TargetFiles *input, Pair *b, Diag *diag) {
  Store s = {0};
  int ok, line = 0, col = 0;
  s.arena = *arena;
  s.request = entry;
  ok = sizes(&s,b,m,entry) && source_key(&s,ds,entry,b->program.key);
  if (ok && input) {
    s.focus = name_slot(&s,entry);
    ok = make_pair(&s,b,input->count,input->files);
  }
  *arena = s.arena;
  if (!ok) {
    *diag = s.diag;
    kernel_table(m,entry,&line,&col);
    if (line && !diag->line) diag_at(diag,line,col);
    return !strcmp(diag->code,"IO") ? 2 : 1;
  }
  return 0;
}

int source_target(Arena *arena, const DeclList *ds, const Machine *m, const char *entry,
                  int count, char **files, const uint8_t **out, size_t *size, Diag *diag) {
  Pair b = {0};
  TargetFiles input = {count,files};
  int status = resolve_pair(arena,ds,m,entry,&input,&b,diag);
  if (status) return status;
  *out = b.bytes + (count ? b.nw : 0);
  *size = count ? b.nc : b.nw;
  return 0;
}

int source_stark(Arena *arena, const DeclList *ds, const Machine *m, const char *entry,
                 char **files, StarkTarget *out, Diag *diag) {
  Pair b = {0};
  TargetFiles input = {2,files};
  int status = resolve_pair(arena,ds,m,entry,files ? &input : NULL,&b,diag);
  if (status) return status;
  out->program = b.program;
  out->weights = b.bytes;
  out->certificate = files ? b.bytes+b.nw : NULL;
  out->nw = files ? b.nw : 0;
  out->nc = files ? b.nc : 0;
  return 0;
}

static int save_link(Store *s, const Pair *b, const Slot *a) {
  sqlite3_stmt *q;
  int ok;
  if (!prepare(s,&q,"INSERT INTO certificates(slot,hash,token) VALUES(?,?,?) "
                    "ON CONFLICT(slot) DO UPDATE SET hash=excluded.hash,token=excluded.token")) return 0;
  ok = !sqlite3_bind_int(q,1,a->id) &&
       !sqlite3_bind_text(q,2,a->old.hex,64,SQLITE_STATIC) &&
       !sqlite3_bind_blob(q,3,b->bytes,(int)(b->nw+b->nc),SQLITE_STATIC) &&
       sqlite3_step(q) == SQLITE_DONE;
  return complete(s,q,ok);
}

static int read_link(Store *s, Pair *b, const Slot *a) {
  sqlite3_stmt *q;
  int rc, ok = 0;
  const void *p;
  const unsigned char *key;
  /* SQLite can check the stored BLOB length without loading the BLOB.
     Keep an invalid row visible so it cannot hide behind a valid row. */
  if (!prepare(s,&q,"SELECT slot,hash,CASE WHEN typeof(token)='blob' AND length(token)=?2 "
                    "THEN token END FROM certificates WHERE slot=?1")) return 0;
  if (sqlite3_bind_int(q,1,a->id) || sqlite3_bind_int(q,2,(int)(b->nw+b->nc)))
    return complete(s,q,0);
  rc = sqlite3_step(q);
  if (rc == SQLITE_ROW && sqlite3_column_type(q,0) == SQLITE_INTEGER &&
      sqlite3_column_int64(q,0) == a->id && sqlite3_column_type(q,1) == SQLITE_TEXT &&
      sqlite3_column_type(q,2) == SQLITE_BLOB &&
      (key = sqlite3_column_text(q,1)) && sqlite3_column_bytes(q,1) == 64 &&
      !memcmp(key,a->old.hex,64) && sqlite3_column_bytes(q,2) == (int)(b->nw+b->nc) &&
      (p = sqlite3_column_blob(q,2))) {
    b->bytes = space(s,b->nw+b->nc);
    if (!b->bytes) return complete(s,q,0);
    memcpy(b->bytes,p,b->nw+b->nc);
    rc = sqlite3_step(q);
    ok = rc == SQLITE_DONE;
  }
  if (!ok && (rc == SQLITE_ROW || rc == SQLITE_DONE))
    fault(s,"STORE_TARGET","supply a complete certificate for the current entry");
  return complete(s,q,ok) && check_pair(s,b);
}

/* A route must read this particular slot's complete certificate.
   Never look up a link by digest alone. */
int linked_pair(Store *s, GgufRoute *route) {
  Pair b = {0};
  b.program = route->program;
  if (!success(s,rom_sizes(b.program.table,&b.nw,&b.nc)) ||
      !read_link(s,&b,&s->slots[route->slot])) return 0;
  route->weights.data = b.bytes;
  route->weights.size = b.nw;
  route->certificate.data = b.bytes+b.nw;
  route->certificate.size = b.nc;
  return 1;
}

int target_command(Store *s, int count, char **args) {
  int issue = !strcmp(args[0],"certify");
  int weights = !strcmp(args[0],"target");
  const Slot *a;
  Pair b = {0};
  s->request = args[1];
  if (!check_all(s)) return 0;
  s->focus = name_slot(s,args[1]);
  if (!s->focus) return fault(s,"STORE_NAME","the binding is absent");
  a = &s->slots[s->focus];
  if (!sizes(s,&b,&s->checked_kernel,args[1])) return 0;
  memcpy(b.program.key,a->old.digest,32);
  if (issue) {
    sqlite3_int64 before = sqlite3_total_changes64(s->db);
    if (!make_pair(s,&b,count-2,args+2) || !save_link(s,&b,a) || !read_link(s,&b,a)) return 0;
    return sqlite3_total_changes64(s->db)-before == 1 ||
           fault(s,"STORE_TARGET","the certificate write changed other rows");
  }
  if (!read_link(s,&b,a)) return 0;
  s->binary = b.bytes + (weights ? 0 : b.nw);
  s->binary_size = weights ? b.nw : b.nc;
  return 1;
}

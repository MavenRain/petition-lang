/* The application file, its invariants and the atomic row replacement. */
#include "store/internal.h"

#define APPLICATION_ID 0x50544e31

static const char schema[] =
  "PRAGMA application_id=0x50544e31;PRAGMA user_version=2;"
  "CREATE TABLE basis(id INTEGER PRIMARY KEY CHECK(id=1),"
    "rules INTEGER NOT NULL, domain BLOB NOT NULL) STRICT;"
  "CREATE TABLE objects(hash TEXT PRIMARY KEY CHECK(length(hash)=64),"
    "bytes BLOB NOT NULL) STRICT;"
  "CREATE TABLE slots(id INTEGER PRIMARY KEY, profile INTEGER NOT NULL CHECK(profile IN (1,2)),"
    "hash TEXT NOT NULL REFERENCES objects(hash), role INTEGER NOT NULL CHECK(role BETWEEN 0 AND 2),"
    "subject INTEGER REFERENCES slots(id), proof INTEGER NOT NULL CHECK(proof IN (0,1)),"
    "source TEXT NOT NULL, line INTEGER NOT NULL, col INTEGER NOT NULL, sites BLOB NOT NULL,"
    "CHECK((role=2)=(subject IS NOT NULL)), UNIQUE(id,hash)) STRICT;"
  "CREATE INDEX identities ON slots(hash);"
  "CREATE TABLE bindings(slot INTEGER PRIMARY KEY REFERENCES slots(id),"
    "name TEXT NOT NULL UNIQUE) STRICT;"
  "CREATE TABLE refs(caller INTEGER NOT NULL REFERENCES slots(id), position INTEGER NOT NULL,"
    "callee INTEGER NOT NULL REFERENCES slots(id) CHECK(callee<caller),"
    "part TEXT NOT NULL CHECK(part IN ('type','body')),"
    "conversion INTEGER NOT NULL CHECK(conversion=1), PRIMARY KEY(caller,position)) STRICT;"
  "CREATE INDEX callers ON refs(callee,caller);"
  "CREATE TABLE certificates(slot INTEGER PRIMARY KEY, hash TEXT NOT NULL, token BLOB NOT NULL,"
    "FOREIGN KEY(slot,hash) REFERENCES slots(id,hash)) STRICT;"
  "CREATE TABLE routes(slot INTEGER PRIMARY KEY REFERENCES certificates(slot) ON DELETE CASCADE,"
    "hash TEXT NOT NULL, id INTEGER NOT NULL UNIQUE CHECK(id BETWEEN 1 AND 255),"
    "binding BLOB NOT NULL CHECK(length(binding)=520),"
    "FOREIGN KEY(slot,hash) REFERENCES slots(id,hash)) STRICT";

int sql_error(Store *s) {
  char detail[384];
  snprintf(detail, sizeof detail, "SQLite %d (%d): %s", sqlite3_extended_errcode(s->db),
           sqlite3_system_errno(s->db), sqlite3_errmsg(s->db));
  return fault(s, "STORE_SQL", detail);
}

int execute(Store *s, const char *sql) {
  int ok = sqlite3_exec(s->db, sql, NULL, NULL, NULL) == SQLITE_OK;
  if (!ok) {
    char detail[384];
    snprintf(detail, sizeof detail, "%.18s: SQLite %d (%d): %s", sql,
             sqlite3_extended_errcode(s->db), sqlite3_system_errno(s->db), sqlite3_errmsg(s->db));
    return fault(s, "STORE_SQL", detail);
  }
  return 1;
}

int prepare(Store *s, sqlite3_stmt **q, const char *sql) {
  return sqlite3_prepare_v2(s->db, sql, -1, q, NULL) == SQLITE_OK || sql_error(s);
}

int complete(Store *s, sqlite3_stmt *q, int ok) {
  if (!ok && !s->diag.set) sql_error(s);
  if (sqlite3_finalize(q) != SQLITE_OK) return sql_error(s);
  return ok;
}

static int number(Store *s, const char *sql, sqlite3_int64 *result) {
  sqlite3_stmt *q;
  if (!prepare(s, &q, sql)) return 0;
  if (sqlite3_step(q) != SQLITE_ROW || sqlite3_column_type(q, 0) != SQLITE_INTEGER) {
    complete(s, q, 0);
    return 0;
  }
  *result = sqlite3_column_int64(q, 0);
  return complete(s, q, sqlite3_step(q) == SQLITE_DONE);
}

static int equal_blob(sqlite3_stmt *q, int col, const void *bytes, size_t size) {
  const void *data = sqlite3_column_blob(q, col);
  return data && sqlite3_column_bytes(q, col) == (int)size && !memcmp(data, bytes, size);
}

static int version(Store *s) {
  return fault(s, "STORE_VERSION", "the file, rules or embedded domain do not match");
}

static int exact_text(sqlite3_stmt *q, int col, const char *want) {
  const unsigned char *p = sqlite3_column_text(q, col);
  return p && sqlite3_column_bytes(q, col) == (int)strlen(want) &&
         !memcmp(p, want, strlen(want));
}

int open_schema(Store *s, int create) {
  sqlite3_int64 id, v, n;
  sqlite3_stmt *q;
  int ok;
  if (!number(s, "PRAGMA foreign_keys", &n)) return 0;
  if (n != 1) return fault(s, "STORE_SQL", "foreign key checks are required");
  if (!number(s, "PRAGMA application_id", &id) ||
      !number(s, "PRAGMA user_version", &v)) return 0;
  if (!id && !v && create) {
    if (!number(s, "SELECT count(*) FROM main.sqlite_schema", &n)) return 0;
    if (n) return version(s);
    if (!execute(s, schema) || !prepare(s, &q, "INSERT INTO basis VALUES(1,?,?)"))
      return 0;
    ok = sqlite3_bind_int(q, 1, RULES) == SQLITE_OK &&
         sqlite3_bind_blob(q, 2, domain_source, (int)domain_source_len, SQLITE_STATIC) == SQLITE_OK &&
         sqlite3_step(q) == SQLITE_DONE;
    if (!complete(s, q, ok)) return 0;
  } else if (id != APPLICATION_ID || v != 2) return version(s);
  if (!prepare(s, &q, "SELECT rules,domain FROM basis WHERE id=1")) return 0;
  ok = sqlite3_step(q) == SQLITE_ROW && sqlite3_column_int64(q, 0) == RULES &&
       equal_blob(q, 1, domain_source, domain_source_len) && sqlite3_step(q) == SQLITE_DONE;
  if (!ok) version(s);
  if (!complete(s, q, ok)) return 0;
  if (!prepare(s, &q, "PRAGMA journal_mode")) return 0;
  ok = sqlite3_step(q) == SQLITE_ROW && exact_text(q, 0, "delete") &&
       sqlite3_step(q) == SQLITE_DONE;
  if (!ok) fault(s, "STORE_JOURNAL", "use a closed file in DELETE journal mode");
  return complete(s, q, ok);
}

static int integrity(Store *s) {
  sqlite3_stmt *q;
  sqlite3_int64 n;
  int ok;
  if (!prepare(s, &q, "PRAGMA integrity_check(1)")) return 0;
  ok = sqlite3_step(q) == SQLITE_ROW && exact_text(q, 0, "ok") &&
       sqlite3_step(q) == SQLITE_DONE;
  if (!ok) invalid(s);
  if (!complete(s, q, ok) || !prepare(s, &q, "PRAGMA foreign_key_check")) return 0;
  ok = sqlite3_step(q) == SQLITE_DONE;
  if (!ok) invalid(s);
  if (!complete(s, q, ok) ||
      !number(s, "SELECT EXISTS(SELECT 1 FROM objects o WHERE NOT EXISTS"
                 "(SELECT 1 FROM slots WHERE hash=o.hash)) OR "
                 "(SELECT count(*) FROM slots)<>(SELECT count(*) FROM bindings)", &n))
    return 0;
  return !n || invalid(s);
}

static const char *copy_text(Store *s, sqlite3_stmt *q, int col, int limit) {
  int n = sqlite3_column_bytes(q, col);
  const unsigned char *p = sqlite3_column_text(q, col);
  char *v;
  if (!p || n <= 0 || n > limit || memchr(p, 0, (size_t)n)) return NULL;
  v = space(s, (size_t)n+1);
  if (v) memcpy(v, p, (size_t)n);
  return v;
}

static int copy_blob(Store *s, sqlite3_stmt *q, int col, Blob *b) {
  int n = sqlite3_column_bytes(q, col);
  const void *p;
  if (n <= 0 || (unsigned)n > RECORD_LIMIT || !(p = sqlite3_column_blob(q, col)))
    return invalid(s);
  b->p = space(s, (size_t)n);
  if (!b->p) return 0;
  b->size = b->capacity = (size_t)n;
  memcpy(b->p, p, b->size);
  return 1;
}

static int load_slot(Store *s, sqlite3_stmt *q) {
  Slot *slot;
  int line, col;
  if (s->count >= STORE_SLOTS || sqlite3_column_int64(q, 0) != s->count+1) return invalid(s);
  s->focus = ++s->count;
  slot = &s->slots[s->count];
  slot->id = s->count;
  slot->profile = (Profile)sqlite3_column_int(q, 1);
  slot->decl.name = copy_text(s, q, 2, NAME_LIMIT);
  slot->role = (Role)sqlite3_column_int(q, 3);
  slot->subject = sqlite3_column_int(q, 4);
  slot->proof = sqlite3_column_int(q, 5);
  slot->source = copy_text(s, q, 6, PATH_LIMIT);
  line = sqlite3_column_int(q, 7);
  col = sqlite3_column_int(q, 8);
  if (!slot->decl.name || !slot->source ||
      (slot->profile != KIT && slot->profile != KERNEL) ||
      slot->profile != sqlite3_column_int64(q, 1) ||
      sqlite3_column_int64(q, 3) < DEFINITION || sqlite3_column_int64(q, 3) > CONTRACT ||
      (slot->proof != 0 && slot->proof != 1) || slot->proof != sqlite3_column_int64(q, 5) ||
      (slot->role == CONTRACT ? slot->subject < 1 || slot->subject >= slot->id
                              : sqlite3_column_type(q, 4) != SQLITE_NULL) ||
      line <= 0 || col <= 0 || (unsigned)line > SOURCE_MAX_BYTES+1 ||
      (unsigned)col > SOURCE_MAX_BYTES+1 ||
      line != sqlite3_column_int64(q, 7) || col != sqlite3_column_int64(q, 8))
    return invalid(s);
  slot->decl.origin = ORIGIN_PROGRAM;
  slot->decl.kind = DECL_DEF;
  slot->decl.line = line;
  slot->decl.col = col;
  if (!register_slot(s, slot) || !copy_blob(s, q, 9, &slot->old.sites) ||
      !copy_blob(s, q, 11, &slot->old.bytes)) return 0;
  fingerprint(&slot->old);
  if (!exact_text(q, 10, slot->old.hex))
    return fault(s, "STORE_COLLISION", "the stored bytes do not match their key");
  return 1;
}

static int load_edges(Store *s) {
  sqlite3_stmt *q;
  int last = 0, pos = 0, rc;
  unsigned n = 0;
  if (!prepare(s, &q, "SELECT caller,position,callee,part,conversion FROM refs"
                       " ORDER BY caller,position")) return 0;
  while ((rc = sqlite3_step(q)) == SQLITE_ROW) {
    int id = sqlite3_column_int(q, 0);
    int link = sqlite3_column_int(q, 2);
    int type = exact_text(q, 3, "type");
    if (id != last) {
      last = id;
      pos = 0;
    }
    if (id < 1 || id > s->count || link < 1 || link >= id ||
        ++n > 2*TERM_LIMIT || sqlite3_column_int64(q, 1) != pos++ ||
        (!type && !exact_text(q, 3, "body")) || sqlite3_column_int64(q, 4) != 1)
      return complete(s, q, invalid(s));
    if (!append_ref(s, &s->slots[id].old, link, type)) return complete(s, q, 0);
  }
  return complete(s, q, rc == SQLITE_DONE);
}

int load_rows(Store *s) {
  int i, rc;
  sqlite3_stmt *q;
  if (!integrity(s) || !prepare(s, &q,
      "SELECT s.id,s.profile,b.name,s.role,s.subject,s.proof,s.source,s.line,s.col,"
      "s.sites,s.hash,o.bytes FROM slots s JOIN bindings b ON b.slot=s.id"
      " JOIN objects o ON o.hash=s.hash ORDER BY s.id")) return 0;
  while ((rc = sqlite3_step(q)) == SQLITE_ROW)
    if (!load_slot(s, q)) return complete(s, q, 0);
  s->focus = 0;
  if (!complete(s, q, rc == SQLITE_DONE) || !load_edges(s)) return 0;
  for (i = 1; i <= s->count; i++) {
    s->focus = i;
    if (!decode(s, &s->slots[i])) return 0;
  }
  s->focus = 0;
  return 1;
}

static int intern(Store *s, const Record *r) {
  sqlite3_stmt *q;
  int ok;
  if (!prepare(s, &q, "INSERT INTO objects VALUES(?,?) ON CONFLICT(hash) DO NOTHING"))
    return 0;
  ok = !sqlite3_bind_text(q, 1, r->hex, -1, SQLITE_STATIC) &&
       !sqlite3_bind_blob(q, 2, r->bytes.p, (int)r->bytes.size, SQLITE_STATIC) &&
       sqlite3_step(q) == SQLITE_DONE;
  if (!complete(s, q, ok) || !prepare(s, &q, "SELECT bytes FROM objects WHERE hash=?"))
    return 0;
  ok = !sqlite3_bind_text(q, 1, r->hex, -1, SQLITE_STATIC) && sqlite3_step(q) == SQLITE_ROW;
  if (ok && !equal_blob(q, 0, r->bytes.p, r->bytes.size))
    ok = fault(s, "STORE_COLLISION", "a content key has two different records");
  return complete(s, q, ok && sqlite3_step(q) == SQLITE_DONE);
}

static int by_id(Store *s, int id, const char *sql) {
  sqlite3_stmt *q;
  if (!prepare(s, &q, sql)) return 0;
  return complete(s, q, !sqlite3_bind_int(q, 1, id) && sqlite3_step(q) == SQLITE_DONE);
}

static int write_slot(Store *s, Slot *a) {
  int fresh = !a->old.bytes.size, ok, pos = 0;
  Record *r = &a->now;
  sqlite3_stmt *q;
  Ref *e;
  if (!intern(s, r)) return 0;
  if (!fresh && strcmp(r->hex, a->old.hex) &&
      !by_id(s, a->id, "DELETE FROM certificates WHERE slot=?")) return 0;
  if (!prepare(s, &q, fresh ?
      "INSERT INTO slots(id,profile,hash,role,subject,proof,source,line,col,sites)"
      " VALUES(?,?,?,?,?,?,?,?,?,?)" :
      "UPDATE slots SET profile=?2,hash=?3,role=?4,subject=?5,proof=?6,source=?7,"
      "line=?8,col=?9,sites=?10 WHERE id=?1")) return 0;
  ok = !sqlite3_bind_int(q, 1, a->id) && !sqlite3_bind_int(q, 2, a->profile) &&
       !sqlite3_bind_text(q, 3, r->hex, -1, SQLITE_STATIC) &&
       !sqlite3_bind_int(q, 4, a->role) && (!a->subject || !sqlite3_bind_int(q, 5, a->subject)) &&
       !sqlite3_bind_int(q, 6, a->proof) && !sqlite3_bind_text(q, 7, a->source, -1, SQLITE_STATIC) &&
       !sqlite3_bind_int(q, 8, a->decl.line) && !sqlite3_bind_int(q, 9, a->decl.col) &&
       !sqlite3_bind_blob(q, 10, r->sites.p, (int)r->sites.size, SQLITE_STATIC) &&
       sqlite3_step(q) == SQLITE_DONE && sqlite3_changes(s->db) == 1;
  if (!complete(s, q, ok)) return 0;
  if (fresh) {
    if (!prepare(s, &q, "INSERT INTO bindings(slot,name) VALUES(?,?)")) return 0;
    ok = !sqlite3_bind_int(q, 1, a->id) &&
         !sqlite3_bind_text(q, 2, a->decl.name, -1, SQLITE_STATIC) && sqlite3_step(q) == SQLITE_DONE;
    if (!complete(s, q, ok)) return 0;
  } else if (!by_id(s, a->id, "DELETE FROM refs WHERE caller=?")) return 0;
  if (!r->first) return 1;
  if (!prepare(s, &q, "INSERT INTO refs VALUES(?,?,?,?,1)")) return 0;
  for (e = r->first; e; e = e->next) {
    if (sqlite3_bind_int(q, 1, a->id) || sqlite3_bind_int(q, 2, pos++) ||
        sqlite3_bind_int(q, 3, e->target) ||
        sqlite3_bind_text(q, 4, e->in_type ? "type" : "body", -1, SQLITE_STATIC) ||
        sqlite3_step(q) != SQLITE_DONE || sqlite3_reset(q)) return complete(s, q, 0);
  }
  return complete(s, q, 1);
}

int write_rows(Store *s) {
  int i;
  for (i = 1; i <= s->count; i++) {
    Slot *slot = &s->slots[i];
    if (!slot->affected) continue;
    s->focus = i;
    if (!write_slot(s, slot)) return 0;
  }
  s->focus = 0;
  return execute(s, "DELETE FROM objects WHERE NOT EXISTS"
                    "(SELECT 1 FROM slots WHERE slots.hash=objects.hash)");
}

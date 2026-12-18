/* Binding operations. Keep the rename independent of callers. */
#include "store/internal.h"

int rename_binding(Store *s, const char *old, const char *name) {
  sqlite3_stmt *q;
  int rc, ok;
  Profile profile;
  sqlite3_int64 baseline = sqlite3_total_changes64(s->db);
  s->request = old;
  if (!prepare(s, &q, "SELECT s.profile,s.line,s.col,"
      "EXISTS(SELECT 1 FROM bindings WHERE name=?2) FROM bindings b"
      " JOIN slots s ON s.id=b.slot WHERE b.name=?1")) return 0;
  if (sqlite3_bind_text(q, 1, old, -1, SQLITE_STATIC) ||
      sqlite3_bind_text(q, 2, name, -1, SQLITE_STATIC)) return complete(s, q, 0);
  rc = sqlite3_step(q);
  if (rc == SQLITE_DONE)
    return complete(s, q, fault(s, "STORE_NAME", "the original binding is absent"));
  if (rc != SQLITE_ROW) return complete(s, q, 0);
  profile = (Profile)sqlite3_column_int(q, 0);
  if (sqlite3_column_int(q, 3) || !valid_name(s, profile, name)) {
    fault(s, "STORE_NAME", "choose a fresh identifier in this profile");
    diag_at(&s->diag, sqlite3_column_int(q, 1), sqlite3_column_int(q, 2));
    return complete(s, q, 0);
  }
  if (!complete(s, q, sqlite3_step(q) == SQLITE_DONE) ||
      !prepare(s, &q, "UPDATE bindings SET name=? WHERE name=?")) return 0;
  ok = !sqlite3_bind_text(q, 1, name, -1, SQLITE_STATIC) &&
       !sqlite3_bind_text(q, 2, old, -1, SQLITE_STATIC) &&
       sqlite3_step(q) == SQLITE_DONE && sqlite3_changes(s->db) == 1;
  if (!complete(s, q, ok)) return 0;
  if (sqlite3_total_changes64(s->db) - baseline != 1)
    return fault(s, "STORE_SQL", "a rename must change exactly one binding");
  return 1;
}

int query_store(Store *s, const char *form, const char *arg) {
  sqlite3_stmt *q;
  const char *sql;
  int rc, rows = 0, callers = !strcmp(form, "callers");
  size_t used = 0, cap;
  s->request = arg;
  if (!strcmp(form, "hash")) {
    if (strlen(arg) != 64 || strspn(arg, "0123456789abcdef") != 64)
      return fault(s, "STORE_HASH", "supply 64 lower case hex digits");
    sql = "SELECT id FROM slots JOIN bindings ON slot=id WHERE hash=? ORDER BY name";
  } else {
    if (strcmp(form, "name") && !callers)
      return fault(s, "USAGE", "query by name, hash or callers");
    s->focus = name_slot(s, arg);
    if (!s->focus) return fault(s, "STORE_NAME", "the binding is absent");
    sql = callers ?
      "SELECT slot FROM bindings WHERE slot IN (SELECT caller FROM refs WHERE callee="
      "(SELECT slot FROM bindings WHERE name=?)) ORDER BY name" :
      "SELECT slot FROM bindings WHERE name=?";
  }
  cap = (size_t)s->count * 256u + 1;
  s->answer = space(s, cap);
  if (!s->answer || !prepare(s, &q, sql)) return 0;
  if (sqlite3_bind_text(q, 1, arg, -1, SQLITE_STATIC)) return complete(s, q, 0);
  while ((rc = sqlite3_step(q)) == SQLITE_ROW) {
    int id = sqlite3_column_int(q, 0), n;
    Slot *a;
    const char *role;
    if (id < 1 || id > s->count || ++rows > s->count) return complete(s, q, invalid(s));
    a = &s->slots[id];
    role = a->role == TEST ? "test" : a->role == CONTRACT ? "contract" :
           a->proof ? "proof" : "definition";
    n = snprintf(s->answer+used, cap-used, "%s %s %s %s%s%s\n",
                 a->decl.name, a->old.hex, a->profile == KIT ? "kit" : "kernel", role,
                 a->subject ? " " : "", a->subject ? s->slots[a->subject].decl.name : "");
    if (n < 0 || (size_t)n >= cap-used) return complete(s, q, invalid(s));
    used += (size_t)n;
  }
  if (!complete(s, q, rc == SQLITE_DONE)) return 0;
  return rows || callers || fault(s, "STORE_HASH", "no current slot has this key");
}

/* Run in a writable scratch directory. Never open a user database. */
#ifdef __APPLE__
#define _DARWIN_C_SOURCE
#else
#define _POSIX_C_SOURCE 200809L
#endif
#include <sqlite3.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static int exec_sql(sqlite3 *db, const char *sql, int expected) {
  int rc = sqlite3_exec(db, sql, NULL, NULL, NULL);
  if (rc == expected) return 1;
  fprintf(stderr, "SQLite returned %d, expected %d (%s)\n", rc, expected,
          sqlite3_errmsg(db));
  return 0;
}

/* Require one row with one non-null value. Check that the query ended. */
static int scalar(sqlite3 *db, const char *sql, const char *want) {
  sqlite3_stmt *q = NULL;
  const unsigned char *value;
  int ok = sqlite3_prepare_v2(db, sql, -1, &q, NULL) == SQLITE_OK &&
           sqlite3_column_count(q) == 1 && sqlite3_step(q) == SQLITE_ROW;
  if (ok) {
    value = sqlite3_column_text(q, 0);
    ok = value && strcmp((const char *)value, want) == 0 &&
         sqlite3_step(q) == SQLITE_DONE;
  }
  if (sqlite3_finalize(q) != SQLITE_OK) ok = 0;
  if (!ok) fprintf(stderr, "Expected %s from %s\n", want, sql);
  return ok;
}

static int original(sqlite3 *db) {
  return scalar(db, "SELECT count(*) FROM defs", "1") &&
         scalar(db, "SELECT count(*) FROM names", "1") &&
         scalar(db, "SELECT hex(body) FROM names JOIN defs USING (id)"
                    " WHERE name='entry' AND id=1", "00FF01");
}

static int transactions(sqlite3 *db) {
  if (!scalar(db, "PRAGMA journal_mode=DELETE", "delete") ||
      !exec_sql(db, "PRAGMA foreign_keys=ON", SQLITE_OK) ||
      !scalar(db, "PRAGMA foreign_keys", "1") ||
      !exec_sql(db, "BEGIN IMMEDIATE;"
                    "CREATE TABLE defs(id INTEGER PRIMARY KEY, body BLOB NOT NULL);"
                    "CREATE TABLE names(name TEXT PRIMARY KEY NOT NULL,"
                    " id INTEGER NOT NULL REFERENCES defs(id));"
                    "INSERT INTO defs VALUES(1,x'00FF01');"
                    "INSERT INTO names VALUES('entry',1);COMMIT", SQLITE_OK) ||
      !sqlite3_get_autocommit(db) || !original(db)) return 0;
  puts("commit: one definition and one binding");

  if (!exec_sql(db, "BEGIN IMMEDIATE;INSERT INTO defs VALUES(2,x'02');"
                    "UPDATE names SET id=2 WHERE name='entry'", SQLITE_OK) ||
      !scalar(db, "SELECT id FROM names WHERE name='entry'", "2") ||
      !exec_sql(db, "INSERT INTO names VALUES('bad',3)", SQLITE_CONSTRAINT) ||
      sqlite3_extended_errcode(db) != SQLITE_CONSTRAINT_FOREIGNKEY ||
      sqlite3_get_autocommit(db) ||
      !exec_sql(db, "ROLLBACK", SQLITE_OK) || !sqlite3_get_autocommit(db) ||
      !original(db)) return 0;
  puts("rollback: foreign key violation, no new definition, binding restored");
  return 1;
}

static int close_db(sqlite3 *db) {
  int rc = sqlite3_close(db);
  if (rc != SQLITE_OK) fprintf(stderr, "close failed (%d)\n", rc);
  return rc == SQLITE_OK;
}

int main(void) {
  char dir[] = "petition-store.XXXXXX";
  char source[sizeof dir + 16], moved[sizeof dir + 16];
  const char *owned = source;
  sqlite3 *db = NULL;
  int ok;
  if (!mkdtemp(dir)) {
    perror("mkdtemp");
    return 1;
  }
  snprintf(source, sizeof source, "%s/one.db", dir);
  snprintf(moved, sizeof moved, "%s/two.db", dir);
  printf("SQLite headers %s, library %s\n", SQLITE_VERSION, sqlite3_libversion());
  ok = sqlite3_open_v2(source, &db, SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE,
                       NULL) == SQLITE_OK && transactions(db);
  if (!close_db(db)) ok = 0;
  if (ok) {
    /* Move only the closed main file. No journal follows it. */
    if (rename(source, moved) != 0) {
      perror("rename");
      ok = 0;
    } else {
      owned = moved;
      db = NULL;
      ok = sqlite3_open_v2(moved, &db, SQLITE_OPEN_READONLY, NULL) == SQLITE_OK &&
           sqlite3_db_readonly(db, "main") == 1 && original(db) &&
           scalar(db, "PRAGMA integrity_check", "ok") &&
           exec_sql(db, "DELETE FROM names", SQLITE_READONLY) && original(db);
      if (!close_db(db)) ok = 0;
    }
  }
  if (remove(owned) != 0) {
    perror("remove scratch file");
    ok = 0;
  }
  if (rmdir(dir) != 0) {
    perror("scratch directory not empty");
    ok = 0;
  }
  if (!ok) {
    fputs("storage probe failed\n", stderr);
    return 1;
  }
  puts("reopen: main file alone, read-only, integrity ok, write refused");
  puts("cleanup: no side files");
  return 0;
}

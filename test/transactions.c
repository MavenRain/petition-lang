/* Check the storage interface, the rows and the rollback boundary. */
#define _DARWIN_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#include "store/store.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <spawn.h>
#include <sys/wait.h>

static char work[] = "build/txn-XXXXXX";
static char path[128], source[128], out[8192], err[8192];
static sqlite3 *db;
static unsigned runs, failures, observed;

static void check(int ok, const char *law) {
  if (!ok) {
    fprintf(stderr, "storage failure %s\n%.500s\n%.500s\n%s\n",
            law, out, err, db ? sqlite3_errmsg(db) : "closed");
    exit(1);
  }
}

static void sql(sqlite3 *d, const char *s) {
  char *msg = NULL;
  if (sqlite3_exec(d, s, NULL, NULL, &msg) != SQLITE_OK) {
    fprintf(stderr, "%s\n", msg ? msg : "SQL failed");
    sqlite3_free(msg);
    check(0, s);
  }
}

static void value(sqlite3 *d, const char *s, const char *want) {
  sqlite3_stmt *q = NULL;
  const unsigned char *v;
  check(sqlite3_prepare_v2(d, s, -1, &q, NULL) == SQLITE_OK &&
        sqlite3_step(q) == SQLITE_ROW, s);
  v = sqlite3_column_text(q, 0);
  if (!v || strcmp((const char *)v, want)) {
    fprintf(stderr, "want %s, got %s\n", want, v ? (const char *)v : "NULL");
    check(0, s);
  }
  check(sqlite3_step(q) == SQLITE_DONE && sqlite3_finalize(q) == SQLITE_OK, s);
}

static void readback(FILE *f, char *p) {
  size_t n;
  check(!fseek(f, 0, SEEK_SET), "seek");
  n = fread(p, 1, sizeof out, f);
  check(n < sizeof out && !ferror(f) && !fclose(f), "capture");
  p[n] = 0;
}

static void run(const char *fault, int count, char **argv) {
  FILE *o = tmpfile(), *e = tmpfile();
  int status;
  check(o && e, "streams");
  runs++;
  status = store_run(db, count, argv, o, e);
  readback(o, out);
  readback(e, err);
  check(sqlite3_get_autocommit(db) && !sqlite3_next_stmt(db, NULL), "closed transaction");
  if (!fault) check(!status && !*err, argv[0]);
  else {
    check(status == 1 && !*out && strstr(err, fault), fault);
    failures++;
  }
}

#define RUN(code, ...) run(code, (int)(sizeof((char *[]){__VA_ARGS__}) / sizeof(char *)), (char *[]){__VA_ARGS__})
#define ADD "add", "test/store/kit.lang", "test", "within", "contract", "minimum", "units"
#define EDIT "update", "test/store/success.lang"
#define BEFORE "SELECT hash FROM old_slots WHERE id=1"
#define CURRENT "SELECT hash FROM slots WHERE id=1"

static void fresh(void) {
  check(sqlite3_open(path, &db) == SQLITE_OK, "new store");
}

static void close_test(void) {
  check(sqlite3_close(db) == SQLITE_OK, "close");
  db = NULL;
  check(!unlink(path), "unlink scratch store");
}

static void file(const char *text) {
  FILE *f = fopen(source, "wb");
  check(f && fputs(text, f) >= 0 && !fclose(f), "candidate");
}

static void sha_laws(void) {
  unsigned char actual[32];
  char hex[65];
  static const struct { const char *message, *want; } kat[] = {
    {"", "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855"},
    {"abc", "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"},
    {"abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq",
     "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1"}
  };
  size_t i, j;
  for (i = 0; i < sizeof kat / sizeof kat[0]; i++) {
    store_digest(kat[i].message, strlen(kat[i].message), actual);
    for (j = 0; j < 32; j++) snprintf(hex + 2*j, 3, "%02x", (unsigned)actual[j]);
    check(!strcmp(hex, kat[i].want), "SHA-256 vector");
  }
}

static void snapshot(int save) {
  static const char *tables[] = {"objects", "slots", "bindings", "refs", "certificates", "basis"};
  size_t i;
  char q[512];
  for (i = 0; i < sizeof tables / sizeof tables[0]; i++) {
    const char *t = tables[i];
    if (save) {
      snprintf(q, sizeof q, "CREATE TEMP TABLE old_%s AS SELECT * FROM %s", t, t);
      sql(db, q);
    } else {
      snprintf(q, sizeof q, "SELECT (SELECT count(*) FROM (SELECT * FROM old_%s EXCEPT SELECT * FROM %s))"
               "+(SELECT count(*) FROM (SELECT * FROM %s EXCEPT SELECT * FROM old_%s))", t,t,t,t);
      value(db, q, "0");
    }
  }
}

/* A separate client holds and releases a read-only snapshot on request.
   Use a fresh process so the two clients also have independent file locks. */
static FILE *send_to_reader, *reply;
static pid_t child;
extern char **environ;

static int read_client(const char *filename) {
  int cmd;
  check(sqlite3_open_v2(filename, &db, SQLITE_OPEN_READONLY, NULL) == SQLITE_OK &&
        sqlite3_db_readonly(db, "main") == 1, "independent read-only client");
  while ((cmd = getchar()) != EOF) {
    sqlite3_stmt *q = NULL;
    if (cmd == 'h') sql(db, "BEGIN");
    if (cmd == 'r') sql(db, "ROLLBACK");
    if (cmd == 'c') {
      value(db, "SELECT count(*) FROM certificates WHERE slot IN (1,2,3,4,5,17)", "0");
      value(db, "SELECT count(*) FROM certificates WHERE slot IN (15,16)", "2");
    }
    check(!sqlite3_prepare_v2(db, "SELECT hash,(SELECT count(*) FROM certificates)"
          " FROM slots WHERE id=1", -1, &q, NULL) && sqlite3_step(q) == SQLITE_ROW,
          "read while writing");
    printf("%s %d\n", (const char *)sqlite3_column_text(q, 0), sqlite3_column_int(q, 1));
    check(!sqlite3_finalize(q) && !fflush(stdout), "send observation");
  }
  check(!sqlite3_close(db), "close reader");
  return 0;
}

static void open_reader(char *exe) {
  int a[2], b[2];
  posix_spawn_file_actions_t acts;
  char *args[] = {exe, "--reader", path, NULL};
  check(!pipe(a) && !pipe(b) && !posix_spawn_file_actions_init(&acts), "reader channels");
  check(!posix_spawn_file_actions_adddup2(&acts, a[0], 0) &&
        !posix_spawn_file_actions_adddup2(&acts, b[1], 1) &&
        !posix_spawn_file_actions_addclose(&acts, a[1]) &&
        !posix_spawn_file_actions_addclose(&acts, b[0]) &&
        !posix_spawn(&child, exe, &acts, NULL, args, environ), "reader process");
  posix_spawn_file_actions_destroy(&acts);
  close(a[0]);
  close(b[1]);
  send_to_reader = fdopen(a[1], "w");
  reply = fdopen(b[0], "r");
  check(send_to_reader && reply, "reader streams");
}

static void inspect(int cmd, const char *hash, int want) {
  char line[96], got[65];
  int count;
  check(fputc(cmd, send_to_reader) != EOF && !fflush(send_to_reader) &&
        fgets(line, sizeof line, reply) && sscanf(line, "%64s %d", got, &count) == 2 &&
        count == want && (!hash || !strcmp(got, hash)), "independent snapshot");
}

static void close_reader(void) {
  int status;
  check(!fclose(send_to_reader) && waitpid(child, &status, 0) == child &&
        WIFEXITED(status) && !WEXITSTATUS(status) && !fclose(reply), "close reader");
}

/* Called inside the writer after the first slot change, before commit. */
static void see_old(sqlite3_context *ctx, int n, sqlite3_value **a) {
  check(n == 1, "prior key");
  inspect('v', (const char *)sqlite3_value_text(a[0]), 20);
  observed++;
  sqlite3_result_int(ctx, 1);
}

static void interrupted(const char *stage, const char *fault) {
  char previous[1024];
  RUN(NULL, "query", "callers", "units");
  check(strlen(out) < sizeof previous, "prior caller query");
  strcpy(previous, out);
  sql(db, stage);
  RUN(fault, EDIT);
  sql(db, "DROP TRIGGER fault");
  snapshot(0);
  RUN(NULL, "query", "callers", "units");
  check(!strcmp(out, previous), "rollback of query result");
  RUN(NULL, "verify");
}

static void transactions(char *exe) {
  fresh();
  RUN(NULL, ADD);
  value(db, "PRAGMA journal_mode", "delete");
  value(db, "PRAGMA foreign_keys", "1");
  value(db, "SELECT count(*) FROM bindings", "20");
  value(db, "SELECT count(*) FROM objects", "18");
  value(db, "SELECT hex(bytes) FROM objects WHERE hash=(" CURRENT ")",
        "50544E0101000000010000000801000000034E6174030000000000000002");
  value(db, "SELECT count(*) FROM refs WHERE callee=1 AND caller=5 "
            "AND part='type' AND conversion=1", "4");
  value(db, "SELECT count(*) FROM refs WHERE caller=20 AND callee=10 "
            "AND part='body' AND conversion=1", "1");
  value(db, "SELECT count(*) FROM refs WHERE caller=17 AND callee IN (1,15)", "2");
  sql(db, "INSERT INTO certificates SELECT id,hash,x'00ff' FROM slots");
  RUN("STORE_TARGET", "target", "units");
  snapshot(1);
  interrupted("CREATE TEMP TRIGGER fault AFTER INSERT ON objects "
              "BEGIN UPDATE objects SET bytes=x'00FF' WHERE hash=new.hash; END", "STORE_COLLISION");
  interrupted("CREATE TEMP TRIGGER fault AFTER INSERT ON objects "
              "BEGIN UPDATE objects SET bytes=cast(substr(bytes,1,length(bytes)-1)||x'ff' AS blob)"
              " WHERE hash=new.hash; END", "STORE_COLLISION");
  interrupted("CREATE TEMP TRIGGER fault AFTER UPDATE ON slots WHEN new.id=2 "
              "BEGIN UPDATE bindings SET name='unexpected' WHERE slot=1; END", "STORE_CORRUPT");
  interrupted("CREATE TEMP TRIGGER fault BEFORE INSERT ON objects "
              "BEGIN SELECT raise(ABORT,'object'); END", "STORE_SQL");
  interrupted("CREATE TEMP TRIGGER fault BEFORE DELETE ON certificates "
              "BEGIN SELECT raise(ABORT,'certificate'); END", "STORE_SQL");
  interrupted("CREATE TEMP TRIGGER fault AFTER UPDATE ON slots WHEN new.id=2 "
              "BEGIN SELECT raise(ABORT,'slot'); END", "STORE_SQL");
  interrupted("CREATE TEMP TRIGGER fault BEFORE INSERT ON refs "
              "BEGIN SELECT raise(ABORT,'edge'); END", "STORE_SQL");
  sql(db, "CREATE TEMP TRIGGER fault AFTER UPDATE ON bindings WHEN new.slot=1 "
          "BEGIN UPDATE bindings SET name='unexpected' WHERE slot=2; END");
  RUN("STORE_SQL", "rename", "units", "quantity");
  sql(db, "DROP TRIGGER fault");
  snapshot(0);
  sql(db, "CREATE TEMP TRIGGER fault BEFORE INSERT ON bindings "
          "BEGIN SELECT raise(ABORT,'binding'); END");
  file("def extra : Nat := units\n");
  RUN("STORE_SQL", "add", source);
  sql(db, "DROP TRIGGER fault");
  snapshot(0);
  open_reader(exe);
  check(sqlite3_create_function(db, "see_old", 1, SQLITE_UTF8, NULL,
                                see_old, NULL, NULL) == SQLITE_OK, "install observer");
  sql(db, "CREATE TEMP TRIGGER snapshot AFTER UPDATE OF hash ON slots WHEN new.id=1 "
          "BEGIN SELECT see_old(old.hash); END");
  inspect('h', NULL, 20);
  RUN("STORE_SQL", EDIT);
  check(observed == 1, "writer reached publication before busy commit");
  check(strstr(err, "COMMIT") && strstr(err, "path=units") &&
        strstr(err, "source=test/store/success.lang"), "commit failure names the edit");
  snapshot(0);
  inspect('r', NULL, 20);
  RUN(NULL, EDIT);
  check(observed == 2, "reader saw old version until successful commit");
  inspect('c', NULL, 14);
  value(db, "SELECT (" BEFORE ") <> (" CURRENT ")", "1");
  value(db, "SELECT count(*) FROM slots JOIN old_slots USING(id) "
            "WHERE slots.hash<>old_slots.hash", "6");
  value(db, "SELECT count(*) FROM pragma_foreign_key_check", "0");
  close_reader();
  RUN(NULL, "verify");
  close_test();
}

typedef struct { unsigned steps, scans, refs, writes; } Cost;

static int profile(unsigned event, void *payload, void *stmt, void *unused) {
  Cost *c = payload;
  (void)unused;
  if (event == SQLITE_TRACE_PROFILE) {
    c->steps += (unsigned)sqlite3_stmt_status(stmt, SQLITE_STMTSTATUS_VM_STEP, 1);
    c->scans += (unsigned)sqlite3_stmt_status(stmt, SQLITE_STMTSTATUS_FULLSCAN_STEP, 1);
  }
  return 0;
}

static int authorize(void *data, int action, const char *a, const char *b,
                     const char *schema, const char *trigger) {
  Cost *c = data;
  (void)b;
  (void)schema;
  (void)trigger;
  if (action == SQLITE_READ && a && !strcmp(a, "refs")) c->refs++;
  return SQLITE_OK;
}

static Cost measure(unsigned n) {
  FILE *f = fopen(source, "wb");
  unsigned i;
  int before;
  Cost c = {0};
  char expected[24];
  check(f && fputs("def root : Nat := 1\n", f) >= 0, "root");
  for (i = 0; i < n; i++)
    check(fprintf(f, "def caller%u : Nat := natAdd root %u\n", i, i) > 0, "caller");
  check(!fclose(f), "generated source");
  fresh();
  RUN(NULL, "add", source);
  snprintf(expected, sizeof expected, "%u", n);
  value(db, "SELECT count(*) FROM refs WHERE callee=1", expected);
  snapshot(1);
  check(!sqlite3_trace_v2(db, SQLITE_TRACE_PROFILE, profile, &c) &&
        !sqlite3_set_authorizer(db, authorize, &c), "trace");
  before = sqlite3_total_changes(db);
  RUN(NULL, "rename", "root", "renamed");
  c.writes = (unsigned)(sqlite3_total_changes(db) - before);
  check(!sqlite3_trace_v2(db, 0, NULL, NULL) &&
        !sqlite3_set_authorizer(db, NULL, NULL), "stop trace");
  printf("rename callers=%u vm=%u fullscan=%u refs=%u changes=%u\n",
         n, c.steps, c.scans, c.refs, c.writes);
  check(c.steps && !c.refs && c.writes == 1, "one write, no reference reads");
  value(db, "SELECT name FROM bindings WHERE slot=1", "renamed");
  sql(db, "UPDATE old_bindings SET name='renamed' WHERE slot=1");
  snapshot(0);
  RUN(NULL, "verify");
  close_test();
  return c;
}

static void costs(void) {
  Cost base = measure(0);
  unsigned n;
  for (n = 1; n <= 1024; n *= 32) {
    Cost c = measure(n);
    check(c.steps <= base.steps + 16 && c.scans == base.scans, "bounded rename work");
  }
}

/* An alpha-equivalent occurrence still needs a legal binder. */
static void recheck_scope(void) {
  fresh();
  RUN(NULL, "add", "test/store/kernel.lang");
  snapshot(1);
  file("def liftLaw : PathP (fun Left => El (at along Left)) startPoint endPoint"
       " := line (fun t => coe along 0 t startPoint)\n");
  RUN("K_SCOPE", "update", source);
  snapshot(0);
  file("def liftLaw : PathP (fun meet => El (at along meet)) startPoint endPoint"
       " := line (fun t => coe along 0 t startPoint)\n");
  RUN("K_SCOPE", "update", source);
  snapshot(0);
  RUN(NULL, "verify");
  close_test();
}

/* Change the target between equal slots. The key stays put until an edit. */
static void aliases(void) {
  fresh();
  file("def a : Nat := 2\ndef b : Nat := 2\ndef pick : Nat := a\n"
       "def calculation : Nat := natMul pick 2\n");
  RUN(NULL, "add", source);
  snapshot(1);
  file("def pick : Nat := b\n");
  RUN(NULL, "update", source);
  value(db, "SELECT count(*) FROM slots JOIN old_slots USING(id) "
            "WHERE slots.hash<>old_slots.hash", "0");
  value(db, "SELECT callee FROM refs WHERE caller=3", "2");
  RUN(NULL, "query", "callers", "a");
  check(!*out, "empty caller list");
  RUN(NULL, "query", "callers", "b");
  check(!strncmp(out, "pick ", 5), "new caller list");
  file("def a : Nat := 4\n");
  RUN(NULL, "update", source);
  check(strstr(out, "affected=1 ") != NULL, "no old caller");
  file("def b : Nat := 5\n");
  RUN(NULL, "update", source);
  check(strstr(out, "affected=3 ") != NULL, "all new callers");
  value(db, "SELECT count(*) FROM slots JOIN old_slots USING(id) "
            "WHERE slots.hash<>old_slots.hash", "4");
  RUN(NULL, "verify");
  close_test();
}

static void assumptions(void) {
  fresh();
  RUN(NULL, ADD);
  file("def bound : Nat := 4\ndef shipment : Index := makeLot 4 19\n");
  RUN(NULL, "update", source);
  check(strstr(out, "affected=4 types_reused=18 bodies_checked=4 ") != NULL,
        "fresh types for dependent index and function annotation");
  printf("conversion edit %s", out);
  RUN(NULL, "verify");
  file("def bound : Nat := 3\ndef shipment : Index := makeLot 3 19\n");
  RUN(NULL, "update", source);
  check(strstr(out, "affected=4 types_reused=18 bodies_checked=4 ") != NULL,
        "restore the indexed type and all callers");
  RUN(NULL, "verify");
  close_test();
}

static void corpus(void) {
  static char *accepted[] = {
    "examples/algebra.lang", "examples/bounded.lang", "examples/equality.lang",
    "examples/formers.lang", "examples/functions.lang", "examples/inventory.lang",
    "examples/laws.lang", "examples/monad.lang", "examples/sigma.lang", "examples/universes.lang",
    "test/kernel/computation.lang", "test/kernel/execution.lang", "test/kernel/overlap.lang",
    "test/kernel/substitution.lang", "test/safety/controls.lang", "test/safety/variable-safe.lang",
    "test/safety/type-field.lang", "probe/indexed.lang"
  };
  static const char *dirs[] = {"test/safety", "test/emit", "test/kernel"};
  char pathbuf[256], item[96], code[64];
  size_t i;
  unsigned bad = 0;
  for (i = 0; i < sizeof accepted / sizeof accepted[0]; i++) {
    fresh();
    RUN(NULL, "add", accepted[i]);
    snapshot(1);
    RUN(NULL, "update", accepted[i]);
    snapshot(0);
    RUN(NULL, "verify");
    close_test();
  }
  fresh();
  for (i = 0; i < sizeof dirs / sizeof dirs[0]; i++) {
    FILE *list;
    snprintf(pathbuf, sizeof pathbuf, "%s/expect.txt", dirs[i]);
    list = fopen(pathbuf, "r");
    check(list != NULL, "S2 refusal list");
    while (fscanf(list, "%95s %63s", item, code) == 2) {
      snprintf(pathbuf, sizeof pathbuf, "%s/%s", dirs[i], item);
      RUN(code, "add", pathbuf);
      value(db, "SELECT count(*) FROM main.sqlite_schema", "0");
      bad++;
    }
    check(feof(list) && !fclose(list), "complete refusal list");
  }
  check(bad >= 78, "refusal coverage");
  close_test();
  printf("store replay %zu accepted files, %u rejected imports\n",
         sizeof accepted / sizeof accepted[0], bad);
}

static void margin(void) {
  FILE *f = fopen(source, "wb");
  int i;
  check(f != NULL, "large profile");
  for (i = 0; i < 2500; i++) fprintf(f, "def val%d : Nat := 1\n", i);
  for (i = 0; i < 500; i++) fprintf(f, "def keep%d : Nat -> Nat := fun x => x\n", i);
  check(!ferror(f) && !fclose(f), "report budget case");
  fresh();
  RUN(NULL, "add", source);
  RUN(NULL, "rename", "keep0", "k");
  RUN(NULL, "rename", "val1", "aLongerNameForOne");
  RUN(NULL, "verify");
  f = fopen(source, "wb");
  check(f != NULL, "over limit");
  for (i = 2500; i < 2900; i++) fprintf(f, "def val%d : Nat := 1\n", i);
  check(!ferror(f) && !fclose(f), "report limit");
  RUN("STORE_BOUND", "add", source);
  value(db, "SELECT count(*) FROM bindings", "3000");
  RUN(NULL, "verify");
  close_test();
}

static void diagnostics(void) {
  fresh();
  RUN(NULL, ADD);
  RUN("TYPE_MISMATCH", "update", "test/store/conversion.lang");
  check(strstr(err, "shipment: 11:25-11:32:") != NULL, "complete stored makeLot span");
  RUN("EVAL_OVERFLOW", "update", "test/store/unsafe.lang");
  check(strstr(err, "scaleBy: 13:38-13:44:") != NULL, "stored operation span");
  file("\n\ndef units : Nat := missing\n");
  RUN("NAME_UNKNOWN", "update", source);
  check(strstr(err, "units: 3:20-3:27:") != NULL, "proposed token span");
  file("\n\ndef units : Nat := )\n");
  RUN("PARSE_EXPECT", "update", source);
  check(strstr(err, "units: 3:20-3:21:") != NULL, "parser position");
  file("def units : Nat := 4\ndef factor : Nat := 2\n");
  RUN("EVAL_OVERFLOW", "update", source);
  check(strstr(err, "path=factor -> scaleBy") != NULL, "multiple root failure");
  value(db, "SELECT hex(substr(bytes,-1)) FROM objects WHERE hash=(" CURRENT ")", "02");
  close_test();
}

/* A file with relaxed CHECKs passes integrity_check, so the slot loader must refuse each row. */
static const char *const relaxations[] = {
  "UPDATE slots SET profile=4294967297 WHERE id=1",
  "UPDATE slots SET role=7 WHERE id=1",
  "UPDATE slots SET role=4294967296 WHERE id=1",
  "UPDATE slots SET proof=2 WHERE id=1",
  "UPDATE slots SET proof=4294967296 WHERE id=1",
  "UPDATE slots SET subject=1 WHERE id=1",
};

static void relaxed(const char *tamper) {
  fresh();
  RUN(NULL, ADD);
  check(sqlite3_db_config(db, SQLITE_DBCONFIG_DEFENSIVE, 0, (int *)0) == SQLITE_OK,
        "schema edits allowed");
  sql(db, "PRAGMA writable_schema=ON;"
          "UPDATE sqlite_schema SET sql=replace(replace(replace(replace(sql,"
          "' CHECK(profile IN (1,2))',''),' CHECK(role BETWEEN 0 AND 2)',''),"
          "' CHECK(proof IN (0,1))',''),"
          "'CHECK((role=2)=(subject IS NOT NULL)), ','') WHERE name='slots';"
          "PRAGMA writable_schema=OFF");
  check(sqlite3_close(db) == SQLITE_OK, "close relaxed store");
  fresh();
  value(db, "SELECT instr(sql,'CHECK(profile')+instr(sql,'CHECK(role')+instr(sql,'CHECK(proof')+"
            "instr(sql,'CHECK((role') "
            "FROM sqlite_schema WHERE name='slots'", "0");
  sql(db, tamper);
  value(db, "PRAGMA integrity_check", "ok");
  RUN("STORE_CORRUPT", "verify");
  RUN("STORE_CORRUPT", EDIT);
  close_test();
}

static void corruption(void) {
  unsigned i;
  fresh();
  RUN(NULL, ADD);
  sql(db, "UPDATE basis SET domain=x'00'");
  RUN("STORE_VERSION", "verify");
  RUN("STORE_VERSION", EDIT);
  close_test();
  fresh();
  RUN(NULL, ADD);
  sql(db, "DELETE FROM refs WHERE callee=1");
  RUN("STORE_CORRUPT", "verify");
  RUN("STORE_CORRUPT", EDIT);
  close_test();
  fresh();
  RUN(NULL, ADD);
  sql(db, "UPDATE objects SET bytes=x'ff' WHERE hash=(" CURRENT ")");
  RUN("STORE_COLLISION", "verify");
  RUN("STORE_COLLISION", EDIT);
  close_test();
  fresh();
  sql(db, "CREATE TABLE user_data(x);INSERT INTO user_data VALUES (42)");
  RUN("STORE_VERSION", ADD);
  value(db, "SELECT x FROM user_data", "42");
  value(db, "SELECT count(*) FROM sqlite_schema WHERE name='slots'", "0");
  close_test();
  for (i = 0; i < sizeof relaxations / sizeof *relaxations; i++) relaxed(relaxations[i]);
}

int main(int argc, char **argv) {
  if (argc == 3 && !strcmp(argv[1], "--reader")) return read_client(argv[2]);
  check(mkdtemp(work) != NULL, "scratch");
  snprintf(path, sizeof path, "%s/store.db", work);
  snprintf(source, sizeof source, "%s/edit.lang", work);
  printf("SQLite headers %s library %s\n", SQLITE_VERSION, sqlite3_libversion());
  sha_laws();
  recheck_scope();
  transactions(argv[0]);
  costs();
  corruption();
  margin();
  diagnostics();
  corpus();
  aliases();
  assumptions();
  check(!unlink(source) && !rmdir(work), "cleanup");
  printf("S3 SQL %u commands, %u expected failures, %u reader observations\n",
         runs, failures, observed);
  return 0;
}

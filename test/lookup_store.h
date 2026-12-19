#define SNAP_HEAD "def snap : IssueTable group 2 3 := tableOf group 2 3 \"PIT1/1/1|https://github.com/a/"
#define SNAP_X SNAP_HEAD "x/issues|0203"
#define SNAP_END "\"\n"

static void lookup_edits(void) {
  static const char *const changes[] = {
    SNAP_X "01020001010200ff" SNAP_END,
    SNAP_X "ffff0001010200ff" SNAP_END,
    SNAP_X "ffff010001010200ff" SNAP_END,
    SNAP_X "ffff01ff01010200ff" SNAP_END,
    "def snap : IssueTable group 2 2 := tableOf group 2 2 "
    "\"PIT1/1/1|https://github.com/a/x/issues|0202ffff01ff01010200ff\"\n",
    "def root : Codebase := codebase \"https://github.com/a/z\"\n"
    "def snap : IssueTable group 2 2 := tableOf group 2 2 "
    "\"PIT1/1/1|https://github.com/a/z/issues|0202ffff01ff01010200ff\"\n",
    "def snap : IssueTable group 3 2 := tableOf group 3 2 "
    "\"PIT1/1/1|https://github.com/a/z/issues|0302ffff01ff01010200ff010200\"\n"
  };
  char prior[sizeof out], key[65];
  unsigned i;
  fresh();
  RUN(NULL, "add", "test/store/lookup.lang", "contract", "agree", "snap", "test", "requireBytes");
  value(db, "SELECT rules FROM basis", "5");
  value(db, "SELECT count(*) FROM objects WHERE hex(substr(bytes,1,9))='50544E020200000005'", "11");
  value(db, "SELECT count(*) FROM slots WHERE proof=1", "4");
  value(db, "SELECT count(*) FROM refs WHERE caller=7 AND callee=3 AND part='type' AND conversion=1", "1");
  value(db, "SELECT count(*) FROM refs WHERE caller=4 AND callee=3 AND conversion=1", "2");
  value(db, "SELECT count(*) FROM objects WHERE instr(bytes,cast("
            "'PIT1/1/1|https://github.com/a/x/issues|020301010200ff010200' AS blob))>0", "1");
  RUN(NULL, "query", "name", "agree");
  check(sscanf(out, "agree %64[0-9a-f]", key) == 1 && strlen(key) == 64, "address law key");
  RUN(NULL, "query", "callers", "snap");
  strcpy(prior, out);
  sql(db, "CREATE TEMP TABLE starting AS SELECT id,hash FROM slots");
  RUN(NULL, "update", "test/store/lookup-alpha.lang");
  check(strstr(out, "affected=2 ") && strstr(out, "contracts=1 proofs=2 "), "both binder changes");
  RUN(NULL, "rename", "snap", "renamedTable");
  RUN(NULL, "verify");
  RUN(NULL, "query", "callers", "renamedTable");
  check(strstr(out, "agree ") && strstr(out, "selected ") && strstr(out, "renamedTable"),
        "renamed subject and direct callers");
  RUN(NULL, "query", "hash", key);
  check(strstr(out, "agree ") && strstr(out, "contract renamedTable"), "contract and stable key");
  value(db, "SELECT count(*) FROM slots JOIN starting USING(id,hash)", "11");
  RUN(NULL, "rename", "renamedTable", "snap");
  sql(db, "INSERT INTO certificates SELECT id,hash,x'ff' FROM slots");
  RUN("STORE_TARGET", "target", "snap");
  snapshot(1);
  RUN("K_ENDPOINT", "update", "test/store/lookup-failure.lang");
  check(strstr(err, "requireBytes: 12:3-12:7:") && strstr(err, "source=test/store/lookup.lang") &&
        strstr(err, "path=snap -> selected -> requireBytes hint="), "edit path and proof span");
  printf("S6 dependent refusal %s", err);
  snapshot(0);
  file("def root : Codebase := codebase \"https://github.com/a/y\"\n");
  RUN("K_TABLE_INDEX", "update", source);
  check(strstr(err, "path=root -> group -> snap") != NULL, "stored index check");
  snapshot(0);
  file(SNAP_X "01030200ff010200" SNAP_END);
  RUN("K_TOKEN", "update", source);
  check(strstr(err, "path=snap -> selected") != NULL, "stored address check");
  snapshot(0);
  file(SNAP_X "01010100010200" SNAP_END);
  RUN("K_OUTPUT", "update", source);
  snapshot(0);
  file(SNAP_X "01010200ff010100" SNAP_END);
  RUN("K_TOKEN", "update", source);
  snapshot(0);
  file("def agree : Path Codebase root root := refl\n");
  RUN("STORE_CONTRACT", "update", source);
  snapshot(0);
  file("def carried : Trace selected := events\n");
  RUN("STORE_PROOF", "update", source);
  snapshot(0);
  file("def agree : (x : Address snap) -> Path (Trace x) (runTrace x) (recordTrace x) := "
       "fun selected => refl\n");
  RUN("K_SCOPE", "update", source);
  snapshot(0);
  RUN(NULL, "query", "callers", "snap");
  check(!strcmp(out, prior), "lookup callers after rollback");
  for (i = 0; i < sizeof changes / sizeof *changes; i++) {
    sql(db, "INSERT OR IGNORE INTO certificates SELECT id,hash,x'00' FROM slots");
    sql(db, "CREATE TEMP TABLE previous AS SELECT id,hash FROM slots");
    file(changes[i]);
    RUN(NULL, "update", source);
    check(strstr(out, i == 5 ? "affected=10 " : "affected=8 ") &&
          strstr(out, "tests=1 contracts=1 proofs=4 slots=11"), "all address proofs checked");
    printf("S6 table edit %u %s", i, out);
    value(db, "SELECT count(*) FROM slots JOIN previous USING(id,hash) WHERE id BETWEEN 3 AND 10", "0");
    value(db, "SELECT count(*) FROM slots JOIN previous USING(id,hash)", i == 5 ? "1" : "3");
    value(db, "SELECT count(*) FROM certificates", i == 5 ? "1" : "3");
    value(db, "SELECT count(*) FROM certificates WHERE slot BETWEEN 3 AND 10", "0");
    sql(db, "DROP TABLE previous");
    RUN(NULL, "verify");
    RUN("STORE_TARGET", "target", "events");
  }
  sql(db, "UPDATE basis SET rules=3");
  RUN("STORE_VERSION", "verify");
  RUN("STORE_VERSION", "query", "name", "snap");
  RUN("STORE_VERSION", "update", source);
  RUN("STORE_VERSION", "rename", "snap", "oldTable");
  value(db, "SELECT rules FROM basis", "3");
  close_test();
}

static void stale_trace(void) {
  fresh();
  RUN(NULL, "add", "test/store/lookup-vector.lang", "contract", "savedLaw", "savedTrace");
  RUN(NULL, "verify");
  RUN(NULL, "rename", "binaryRow", "requested");
  RUN(NULL, "verify");
  sql(db, "INSERT INTO certificates SELECT id,hash,x'ff' FROM slots");
  snapshot(1);
  /* The selected middle row is unchanged. Change only the final byte
     of the last row. The old trace must lose its table index. */
  file("def snapshot : IssueTable tickets 3 4 := tableOf tickets 3 4 "
       "\"PIT1/1/1|https://github.com/acme/shop/issues|030401010002010200ffffff04007f80fe\"\n");
  RUN("K_TRACE_INDEX", "update", source);
  check(strstr(err, "savedTrace: 7:3-") && strstr(err, "source=test/store/lookup-vector.lang") &&
        strstr(err, "path=snapshot -> requested -> savedTrace"), "old trace after another row changed");
  printf("S6 stale trace %s", err);
  snapshot(0);
  RUN(NULL, "verify");
  RUN("STORE_TARGET", "target", "savedTrace");
  close_test();
}

static void lookup_records(void) {
  static char *inputs[] = {"examples/lookup.lang", "test/lookup/laws.lang",
                           "test/lookup/transport.lang", "test/store/lookup.lang",
                           "test/store/lookup-vector.lang"};
  unsigned i, start = runs, bad = failures, cases = 0;
  char name[96], code[64], path_name[160], site[128];
  int line, col;
  FILE *f;
  lookup_edits();
  stale_trace();
  fresh();
  RUN(NULL, "add", "examples/inventory.lang");
  RUN(NULL, "add", "test/kernel/computation.lang", "test", "imageLaw",
      "contract", "inverseLaw", "reverseP");
  RUN(NULL, "add", "examples/cells.lang", "test", "respect", "contract", "arriving", "answer");
  RUN(NULL, "add", "examples/links.lang", "test", "linkPath", "contract", "trips", "project");
  value(db, "SELECT count(*) FROM slots", "94");
  RUN(NULL, "add", "examples/lookup.lang", "test", "emptyLaw", "contract", "lookupLaw", "snapshot");
  value(db, "SELECT count(*) FROM slots", "107");
  RUN(NULL, "verify");
  RUN("STORE_TARGET", "target", "snapshot");
  close_test();
  for (i = 0; i < sizeof inputs / sizeof *inputs; i++) {
    fresh();
    RUN(NULL, "add", inputs[i]);
    RUN(NULL, "update", inputs[i]);
    RUN(NULL, "verify");
    close_test();
  }
  f = fopen("test/lookup/expect.txt", "r");
  check(f != NULL, "lookup refusals");
  while (fscanf(f, "%95s %63s %d:%d", name, code, &line, &col) == 4) {
    snprintf(path_name, sizeof path_name, "test/lookup/%s", name);
    fresh();
    RUN(code, "add", path_name);
    snprintf(site, sizeof site, "langc: %s: bad: %d:%d-", code, line, col);
    check(!strncmp(err, site, strlen(site)) && strstr(err, path_name) &&
          strstr(err, "path=bad hint="), "lookup store diagnostic");
    value(db, "SELECT count(*) FROM sqlite_schema", "0");
    close_test();
    cases++;
  }
  check(feof(f) && !fclose(f) && cases == 12, "all lookup refusals");
  printf("S6 SQL %u commands, %u expected failures, %zu full replays\n",
         runs - start, failures - bad, sizeof inputs / sizeof *inputs);
}

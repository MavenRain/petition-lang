/* Exercise the actual resolved entries. Compare all six tables on refusal. */
static void save_part(const char *p, const char *bytes, size_t n) {
  FILE *f = fopen(p,"wb");
  check(f && fwrite(bytes,1,n,f) == n && !fclose(f),"external certificate fixture");
}

static void external_links(char *weights, char *cases) {
  char w[128], c[128];
  snprintf(w,sizeof w,"%s/issued.ptw",work);
  snprintf(c,sizeof c,"%s/issued.ptc",work);
  save_part(w,weights,5559);
  save_part(c,cases,236);
  RUN(NULL,"certify","romTable",w,c);
  snapshot(0);
  cases[225] ^= 1;
  save_part(c,cases,236);
  RUN("W_POSITION","certify","romTable",w,c);
  check(strstr(err,"romTable: 4:1-4:4:") && strstr(err,"path=romTable "), "case location");
  snapshot(0);
  cases[225] ^= 1;
  save_part(c,cases,235);
  RUN("W_SIZE","certify","romTable",w,c);
  snapshot(0);
  save_part(c,cases,236);
  weights[96] ^= 1;
  save_part(w,weights,5559);
  RUN("W_CERT","certify","romTable",w,c);
  snapshot(0);
  weights[96] ^= 1;
  weights[20] ^= 1;
  save_part(w,weights,5559);
  RUN("W_PROGRAM","certify","romTable",w,c);
  snapshot(0);
  weights[20] ^= 1;
  check(!unlink(w) && !unlink(c),"remove pair");
  RUN("IO","certify","romTable",w,c);
  snapshot(0);
  sql(db,"CREATE TEMP TRIGGER other AFTER UPDATE ON certificates BEGIN UPDATE basis SET rules=4; END");
  RUN("STORE_TARGET","certify","romTable");
  sql(db,"DROP TRIGGER other");
  snapshot(0);
  RUN(NULL,"target","romTable");
  check(out_bytes == 5559 && !memcmp(out,weights,5559),"previously checked target after rollback");
}

/* The last case is row 31, position 63 with input 223, then stop. */
static void maximum_link(void) {
  unsigned i, j;
  char owner[40], name[101];
  unsigned char digest[32];
  static const unsigned char last[] = {31,63,255,224,0,223,1,0,1,18,14,64};
  FILE *f = fopen(source,"wb");
  check(!!f,"large table file");
  memset(owner,'a',39);
  owner[39] = 0;
  memset(name,'x',100);
  name[100] = 0;
  fprintf(f,"def root : Codebase := codebase \"https://github.com/%s/%s\"\n"
            "def c : Issues root := issuesOf root\n"
            "def t : IssueTable c 32 63 := tableOf c 32 63 \"PIT1/1/1|https://github.com/%s/%s/issues|203f",
          owner,name,owner,name);
  for (i = 0; i < 32; i++) {
    fprintf(f,"%04x3f",65535-i);
    for (j = 0; j < 63; j++) fprintf(f,"%02x",(63*i+j)%256);
  }
  fputs("\"\ndef layer : Rom t := romOf t\n",f);
  check(!ferror(f) && !fclose(f),"write maximum source");
  fresh();
  RUN(NULL,"add",source);
  RUN(NULL,"certify","t");
  value(db,"SELECT length(token) FROM certificates WHERE slot=3","65294");
  RUN(NULL,"target","t");
  check(out_bytes == 40590 && !memcmp(out,"PTW\1",4),"maximum weights");
  store_digest(out,out_bytes,digest);
  RUN(NULL,"certificate","t");
  check(out_bytes == 24704 && !memcmp(out,"PTC\1",4) && !memcmp(out+96,digest,32) &&
        !memcmp(out+out_bytes-12,last,12),"last prediction at maximum size");
  RUN(NULL,"verify");
  sql(db,"UPDATE certificates SET token=zeroblob(65295)");
  RUN("STORE_TARGET","target","t");
  RUN("STORE_TARGET","certificate","t");
  sql(db,"UPDATE certificates SET token=zeroblob(1048576)");
  RUN("STORE_TARGET","target","t");
  value(db,"SELECT length(token) FROM certificates WHERE slot=3","1048576");
  close_test();
  puts("S7 largest store link 65294 bytes, final position 63, prediction 64");
}

/* The 107 existing definitions and the eight S7 declarations share
   one store. Two equal records have distinct dependency and link slots. */
static void joint_layers(void) {
  char original[5559];
  fresh();
  RUN(NULL,"add","examples/inventory.lang");
  RUN(NULL,"add","test/kernel/computation.lang","test","imageLaw","contract","inverseLaw","reverseP");
  RUN(NULL,"add","examples/cells.lang");
  RUN(NULL,"add","examples/links.lang","test","linkPath","contract","trips","project");
  value(db,"SELECT count(*) FROM slots","94");
  RUN(NULL,"add","examples/lookup.lang","test","emptyLaw","contract","lookupLaw","snapshot");
  value(db,"SELECT count(*) FROM slots","107");
  RUN(NULL,"rename","stock","stockList");
  RUN(NULL,"certify","snapshot");
  RUN(NULL,"target","snapshot");
  check(out_bytes == sizeof original,"joint target");
  memcpy(original,out,sizeof original);
  RUN(NULL,"add","test/weights/laws.lang","test","byteLaw","contract","agrees","block");
  value(db,"SELECT count(*) FROM slots","115");
  value(db,"SELECT count(DISTINCT hash) FROM slots JOIN bindings ON id=slot "
           "WHERE name IN ('snapshot','romTable')","1");
  RUN("STORE_TARGET","target","romTable");
  RUN("STORE_TARGET","certificate","romTable");
  RUN(NULL,"certify","romTable");
  RUN(NULL,"update","test/weights/alpha.lang");
  RUN(NULL,"rename","romTable","aliasTable");
  RUN(NULL,"verify");
  RUN(NULL,"target","aliasTable");
  check(out_bytes == sizeof original && !memcmp(out,original,sizeof original),"same body and key");
  value(db,"SELECT count(*) FROM certificates","2");
  value(db,"SELECT count(DISTINCT token) FROM certificates","1");
  file("def romRoot : Codebase := codebase \"https://github.com/acme/shop\"\n");
  RUN(NULL,"update",source);
  check(strstr(out,"affected=8 ") != NULL,"only the changed side");
  value(db,"SELECT count(*) FROM certificates","1");
  RUN("STORE_TARGET","target","aliasTable");
  RUN(NULL,"target","snapshot");
  check(out_bytes == sizeof original && !memcmp(out,original,sizeof original),"unaffected link");
  RUN(NULL,"verify");
  close_test();
  puts("S7 joint 94, 107 and 115 slots, equal keys, independent links and revocation");
}

static void weight_records(void) {
  static const char edit[] =
    "def romTable : IssueTable romIssues 3 4 := tableOf romIssues 3 4 "
    "\"PIT1/1/1|https://github.com/acme/shop/issues|030401010002010200ffffff04007f80fe\"\n";
  static const char failure[] =
    "def romTable : IssueTable romIssues 3 4 := tableOf romIssues 3 4 "
    "\"PIT1/1/1|https://github.com/acme/shop/issues|030401010002010201ffffff04007f80fe\"\n";
  char prior[5559], prior_cases[236];
  unsigned before = runs, bad = failures;
  fresh();
  RUN(NULL, "add", "test/weights/laws.lang", "test", "byteLaw", "contract", "agrees", "block");
  check(strstr(out, "contracts=1 proofs=2 slots=8") != NULL, "layer checks");
  value(db, "SELECT rules FROM basis", "6");
  value(db, "SELECT count(*) FROM objects WHERE hex(substr(bytes,1,9))='50544E020200000006'", "8");
  value(db, "SELECT count(*) FROM refs WHERE caller=4 AND callee=3 AND conversion=1", "2");
  value(db, "SELECT count(*) FROM refs WHERE caller=5 AND callee=4 AND part='type'", "4");
  value(db, "SELECT count(*) FROM refs WHERE caller=7 AND callee=4 AND part='body'", "1");
  RUN("STORE_TARGET", "target", "romTable");
  RUN("STORE_TARGET", "certify", "block");
  RUN("STORE_TARGET", "certificate", "romTable");
  sql(db, "INSERT INTO certificates SELECT id,hash,x'ff' FROM slots WHERE id=3");
  RUN("STORE_TARGET", "target", "romTable");
  check(strstr(err,"romTable: 4:1-4:4:") != NULL, "target location");
  RUN(NULL, "certify", "romTable");
  value(db, "SELECT length(token) FROM certificates WHERE slot=3", "5795");
  value(db, "SELECT count(*) FROM certificates WHERE slot=3 AND lower(hex(substr(token,21,32)))=hash"
            " AND substr(token,1,4)=x'50545701' AND substr(token,5560,4)=x'50544301'", "1");
  RUN(NULL, "target", "romTable");
  check(out_bytes == sizeof prior && !memcmp(out, "PTW\1", 4), "current weights");
  memcpy(prior, out, sizeof prior);
  RUN(NULL, "certificate", "romTable");
  check(out_bytes == 236 && !memcmp(out, "PTC\1", 4), "complete certificate");
  memcpy(prior_cases,out,sizeof prior_cases);
  sql(db, "CREATE TEMP TABLE first_keys AS SELECT id,hash FROM slots");
  sql(db, "CREATE TEMP TABLE original AS SELECT * FROM certificates");
  RUN(NULL, "update", "test/weights/alpha.lang");
  RUN(NULL, "rename", "romTable", "renamedTable");
  RUN(NULL, "verify");
  RUN(NULL, "target", "renamedTable");
  check(out_bytes == sizeof prior && !memcmp(out,prior,sizeof prior), "alpha and rename keep bundle");
  value(db, "SELECT count(*) FROM slots JOIN first_keys USING(id,hash)", "8");
  value(db, "SELECT count(*) FROM certificates JOIN original USING(slot,hash,token)", "1");
  RUN(NULL, "rename", "renamedTable", "romTable");
  sql(db, "UPDATE certificates SET token=cast(substr(token,1,5784)||x'09'||substr(token,5786) AS blob)");
  RUN("W_POSITION", "target", "romTable");
  RUN("W_POSITION", "certificate", "romTable");
  sql(db, "UPDATE certificates SET token=(SELECT token FROM original)");
  snapshot(1);
  external_links(prior,prior_cases);
  file(failure);
  RUN("K_ENDPOINT", "update", source);
  check(strstr(err, "byteLaw:") && strstr(err,"path=romTable -> request -> byteLaw"),
        "retained indexed result and failure path");
  printf("S7 dependent refusal %s", err);
  snapshot(0);
  file("def agrees : Path Codebase romRoot romRoot := refl\n");
  RUN("STORE_CONTRACT", "update", source);
  snapshot(0);
  file("def byteLaw : Trace request := checkedRun\n");
  RUN("STORE_PROOF", "update", source);
  snapshot(0);
  sql(db, "CREATE TEMP TRIGGER damage AFTER UPDATE ON certificates BEGIN "
          "UPDATE certificates SET token=x'00' WHERE slot=3; END");
  RUN("STORE_TARGET", "certify", "romTable");
  sql(db, "DROP TRIGGER damage");
  snapshot(0);
  sql(db, "CREATE TEMP TRIGGER keep BEFORE DELETE ON certificates BEGIN SELECT RAISE(ABORT,'test'); END");
  file(edit);
  RUN("STORE_SQL", "update", source);
  sql(db, "DROP TRIGGER keep");
  snapshot(0);
  RUN(NULL, "target", "romTable");
  RUN(NULL, "update", source);
  check(strstr(out,"affected=6 ") && strstr(out,"bodies_checked=6 tests=1 contracts=1 proofs=2 slots=8"),
        "whole affected proof closure");
  printf("S7 changed table %s", out);
  value(db, "SELECT count(*) FROM certificates", "0");
  value(db, "SELECT count(*) FROM slots JOIN first_keys USING(id,hash)", "2");
  RUN("STORE_TARGET", "target", "romTable");
  sql(db, "INSERT INTO certificates SELECT id,slots.hash,original.token FROM slots,original WHERE id=3");
  RUN("W_PROGRAM", "target", "romTable");
  RUN(NULL, "certify", "romTable");
  RUN(NULL, "target", "romTable");
  check(out_bytes == sizeof prior && memcmp(out,prior,sizeof prior), "fresh bytes for replacement");
  memcpy(prior, out, sizeof prior);
  /* Change the resolved record while preserving the entire PIT frame. */
  file("def romRoot : Codebase := codebase \"https://github.com/acme/shop\"\n");
  RUN(NULL, "update", source);
  check(strstr(out,"affected=8 ") && strstr(out,"tests=1 contracts=1 proofs=2 slots=8"), "changed index");
  value(db, "SELECT count(*) FROM certificates", "0");
  RUN("STORE_TARGET", "target", "romTable");
  RUN(NULL, "certify", "romTable");
  RUN(NULL, "target", "romTable");
  check(out_bytes == sizeof prior && memcmp(out+20,prior+20,32) &&
        !memcmp(out+52,prior+52,sizeof prior-52), "same table, different program");
  RUN(NULL, "verify");
  sql(db, "UPDATE basis SET rules=4");
  RUN("STORE_VERSION", "verify");
  RUN("STORE_VERSION", "target", "romTable");
  RUN("STORE_VERSION", "certificate", "romTable");
  RUN("STORE_VERSION", "certify", "romTable");
  RUN("STORE_VERSION", "update", source);
  RUN("STORE_VERSION", "query", "name", "romTable");
  RUN("STORE_VERSION", "rename", "romTable", "renamedTable");
  value(db, "SELECT rules FROM basis", "4");
  close_test();
  fresh();
  RUN(NULL, "add", "test/weights/transport.lang");
  RUN(NULL, "update", "test/weights/transport.lang");
  RUN(NULL, "verify");
  close_test();
  maximum_link();
  joint_layers();
  printf("S7 SQL %u commands, %u expected refusals\n", runs-before, failures-bad);
}

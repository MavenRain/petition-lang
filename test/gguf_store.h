/* Use real slots, two independent certificate links to a single key,
   an indirect entry, and a second collection. */
#include "gguf_fixture.h"

static int deny_commit(void *arg, int op, const char *what, const char *b,
                       const char *c, const char *d) {
  (void)arg;
  (void)b;
  (void)c;
  (void)d;
  if (op == SQLITE_TRANSACTION && what && !strcmp(what,"COMMIT")) return SQLITE_DENY;
  return SQLITE_OK;
}

static void route_records(void) {
  char original[128], dest[128], old[128];
  uint8_t raw[8192];
  Fixture gg = fixture(raw,128);
  snprintf(original,sizeof original,"%s/original.gguf",work);
  snprintf(dest,sizeof dest,"%s/release.gguf",work);
  snprintf(old,sizeof old,"%s/old.gguf",work);
  save_part(original,(const char *)raw,gg.size);
  fresh();
  RUN(NULL,"add","test/gguf/laws.lang","test","packetLaw","contract","allPacked","loaded");
  value(db,"PRAGMA user_version","2");
  value(db,"SELECT rules FROM basis","6");
  value(db,"SELECT count(*) FROM objects WHERE hex(substr(bytes,1,9))='50544E020200000006'","16");
  value(db,"SELECT count(*) FROM slots","17");
  value(db,"SELECT count(DISTINCT hash) FROM slots WHERE id BETWEEN 3 AND 5","2");
  value(db,"SELECT count(*) FROM refs WHERE caller=10 AND callee=5 AND part='type'","1");
  value(db,"SELECT count(*) FROM refs WHERE caller=10 AND callee=9 AND part='body'","1");
  value(db,"SELECT count(*) FROM refs WHERE caller=11 AND callee=10 AND part='body'","1");
  RUN(NULL,"certify","parcels");
  RUN(NULL,"certify","pickup");
  RUN(NULL,"certify","depot");
  RUN("STORE_TARGET","bind-gguf",original,"1","parcels","2","twin");
  value(db,"SELECT count(*) FROM routes","0");
  RUN(NULL,"certify","twin");
  RUN("STORE_ROUTE","gguf",original,"-o",dest,"1","parcels");
  check(access(dest,F_OK) != 0,"missing route has no output");
  RUN(NULL,"bind-gguf",original,"1","parcels","7","pickup","255","depot");
  RUN("STORE_ROUTE","gguf",original,"-o",dest,"2","twin");
  RUN("STORE_ROUTE","bind-gguf",original,"1","twin");
  value(db,"SELECT count(*) FROM routes","3");
  RUN(NULL,"bind-gguf",original,"2","twin");
  value(db,"SELECT count(*) FROM routes WHERE length(binding)=520 AND "
           "hex(substr(binding,1,5))='5054473101'","4");
  value(db,"SELECT count(DISTINCT binding) FROM routes WHERE slot IN (3,4)","2");
  value(db,"SELECT count(DISTINCT token) FROM certificates WHERE slot IN (3,4)","1");
  RUN(NULL,"gguf",original,"-o",old,"1","parcels","2","twin","7","pickup","255","depot");
  check(!out_bytes,"only the GGUF file");
  sql(db,"CREATE TEMP TABLE prior_links AS SELECT * FROM routes");
  sql(db,"CREATE TEMP TABLE prior_keys AS SELECT id,hash FROM slots");
  RUN(NULL,"update","test/gguf/alpha.lang");
  RUN(NULL,"rename","twin","secondParcel");
  value(db,"SELECT count(*) FROM slots JOIN prior_keys USING(id,hash)","17");
  value(db,"SELECT count(*) FROM routes JOIN prior_links USING(slot,hash,id,binding)","4");
  RUN(NULL,"check-gguf",original,old,"1","parcels","2","secondParcel","7","pickup","255","depot");
  RUN("STORE_NAME","gguf",original,"-o",dest,"2","twin");
  RUN(NULL,"verify");
  snapshot(1);
  RUN("G_ROUTE","gguf",original,"-o",dest,"1","parcels","2","parcels");
  RUN("STORE_ROUTE","gguf",original,"-o",dest,"1","secondParcel");
  RUN("G_ROUTE","check-gguf",original,old,"1","parcels");
  RUN("G_DEST","gguf",original,"-o",old,"7","pickup");
  RUN("G_DEST","gguf",original,"-o",original,"7","pickup");
  snapshot(0);
  raw[gg.data+1] ^= 127;
  save_part(original,(const char *)raw,gg.size);
  RUN("STORE_ROUTE","gguf",original,"-o",dest,"7","pickup");
  raw[gg.data+1] ^= 127;
  save_part(original,(const char *)raw,gg.size);
  snapshot(0);
  sql(db,"CREATE TEMP TRIGGER alter_link AFTER INSERT ON routes WHEN new.slot=5 "
         "BEGIN UPDATE routes SET binding=zeroblob(520) WHERE slot=3; END");
  RUN("STORE_ROUTE","bind-gguf",original,"9","parcels","28","pickup");
  sql(db,"DROP TRIGGER alter_link");
  snapshot(0);
  sql(db,"CREATE TEMP TRIGGER deny_link BEFORE INSERT ON routes WHEN new.slot=5 "
         "BEGIN SELECT RAISE(ABORT,'interrupted'); END");
  RUN("STORE_SQL","bind-gguf",original,"9","parcels","28","pickup");
  sql(db,"DROP TRIGGER deny_link");
  snapshot(0);
  sql(db,"UPDATE routes SET binding=(SELECT binding FROM prior_links WHERE slot=3) WHERE slot=4");
  RUN("STORE_ROUTE","gguf",original,"-o",dest,"2","secondParcel");
  sql(db,"UPDATE routes SET binding=(SELECT binding FROM prior_links WHERE slot=4) WHERE slot=4");
  sql(db,"UPDATE certificates SET token=(SELECT token FROM old_certificates WHERE slot=5) WHERE slot=3");
  RUN("W_PROGRAM","gguf",original,"-o",dest,"1","parcels");
  sql(db,"UPDATE certificates SET token=(SELECT token FROM old_certificates WHERE slot=3) WHERE slot=3");
  snapshot(0);
  check(sqlite3_set_authorizer(db,deny_commit,NULL) == SQLITE_OK,"block commit");
  RUN("STORE_SQL","gguf",original,"-o",dest,"1","parcels");
  RUN("STORE_SQL","bind-gguf",original,"16","parcels");
  check(sqlite3_set_authorizer(db,NULL,NULL) == SQLITE_OK,"enable commit");
  check(access(dest,F_OK) != 0,"no release on commit failure");
  snapshot(0);
  RUN("K_ENDPOINT","update","test/gguf/bad-edit.lang");
  check(strstr(err,"path=parcels -> pickup") && strstr(err,"packetLaw"),
        "direct and transitive proof obligations");
  snapshot(0);
  sql(db,"CREATE TEMP TRIGGER denied BEFORE DELETE ON routes WHEN old.slot=5 "
         "BEGIN SELECT RAISE(ABORT,'interrupted'); END");
  RUN("STORE_SQL","update","test/gguf/edit.lang");
  sql(db,"DROP TRIGGER denied");
  snapshot(0);
  RUN(NULL,"check-gguf",original,old,"1","parcels","2","secondParcel","7","pickup","255","depot");
  RUN(NULL,"update","test/gguf/edit.lang");
  value(db,"SELECT count(*) FROM slots JOIN prior_keys USING(id,hash) WHERE id IN (3,5,9,10,11,14,17)","0");
  value(db,"SELECT count(*) FROM slots JOIN prior_keys USING(id,hash) WHERE id IN (4,6,7,8)","4");
  value(db,"SELECT count(*) FROM routes","2");
  value(db,"SELECT count(*) FROM routes WHERE slot IN (4,8)","2");
  value(db,"SELECT count(*) FROM certificates","2");
  RUN("STORE_TARGET","gguf",original,"-o",dest,"7","pickup");
  RUN(NULL,"certify","pickup");
  RUN("STORE_ROUTE","gguf",original,"-o",dest,"7","pickup");
  sql(db,"INSERT INTO routes SELECT slot,(SELECT hash FROM slots WHERE id=5),id,binding "
         "FROM prior_links WHERE slot=5");
  RUN("STORE_ROUTE","gguf",original,"-o",dest,"7","pickup");
  check(access(dest,F_OK) != 0,"stale route blocked");
  RUN(NULL,"certify","parcels");
  RUN(NULL,"bind-gguf",original,"1","parcels","7","pickup");
  RUN("W_PROGRAM","check-gguf",original,old,"1","parcels","2","secondParcel","7","pickup","255","depot");
  RUN(NULL,"gguf",original,"-o",dest,"2","secondParcel","7","pickup","255","depot");
  RUN(NULL,"check-gguf",original,dest,"2","secondParcel","7","pickup","255","depot");
  RUN(NULL,"verify");
  /* Changing only the repository spelling keeps the PIT frame,
     all packed bytes and all decisions. Its record key changes. */
  sql(db,"CREATE TEMP TABLE last_keys AS SELECT id,hash FROM slots");
  sql(db,"CREATE TEMP TABLE last_links AS SELECT * FROM routes");
  sql(db,"CREATE TEMP TABLE last_pairs AS SELECT * FROM certificates");
  RUN(NULL,"update","test/gguf/case.lang");
  value(db,"SELECT count(*) FROM slots JOIN last_keys USING(id,hash)","3");
  value(db,"SELECT count(*) FROM slots JOIN last_keys USING(id,hash) WHERE id IN (6,7,8)","3");
  value(db,"SELECT slot FROM routes","8");
  value(db,"SELECT slot FROM certificates","8");
  RUN("STORE_TARGET","check-gguf",original,dest,"2","secondParcel","7","pickup","255","depot");
  RUN(NULL,"certify","parcels");
  RUN(NULL,"certify","secondParcel");
  RUN(NULL,"certify","pickup");
  RUN("STORE_ROUTE","check-gguf",original,dest,"2","secondParcel","7","pickup","255","depot");
  /* PTW length 5262+4*3+6*5+17*15 = 5559. SQL indexes start at 1. */
  value(db,"SELECT count(*) FROM certificates a JOIN last_pairs b USING(slot) WHERE "
           "a.hash<>b.hash AND substr(a.token,21,32)<>substr(b.token,21,32) AND "
           "substr(a.token,53,5507)=substr(b.token,53,5507) AND "
           "substr(a.token,5688)=substr(b.token,5688) AND length(a.token)>5688","3");
  RUN(NULL,"bind-gguf",original,"1","parcels","2","secondParcel","7","pickup");
  value(db,"SELECT count(*) FROM routes a JOIN last_links b USING(slot,id) WHERE "
           "a.hash<>b.hash AND a.binding<>b.binding AND "
           "substr(a.binding,105)=substr(b.binding,105)","3");
  RUN("W_PROGRAM","check-gguf",original,dest,"2","secondParcel","7","pickup","255","depot");
  RUN(NULL,"bind-gguf",original,"1","secondParcel","2","parcels");
  value(db,"SELECT id FROM routes WHERE slot=4","1");
  value(db,"SELECT id FROM routes WHERE slot=3","2");
  RUN("STORE_ROUTE","check-gguf",original,dest,"2","secondParcel","7","pickup","255","depot");
  RUN(NULL,"verify");
  sql(db,"UPDATE basis SET rules=5");
  RUN("STORE_VERSION","verify");
  RUN("STORE_VERSION","bind-gguf",original,"1","parcels");
  RUN("STORE_VERSION","gguf",original,"-o",dest,"7","pickup");
  value(db,"SELECT rules FROM basis","5");
  sql(db,"UPDATE basis SET rules=6; PRAGMA user_version=1");
  RUN("STORE_VERSION","verify");
  value(db,"PRAGMA user_version","1");
  close_test();
  check(!unlink(original) && !unlink(dest) && !unlink(old),"remove local files");
  puts("S8 four entries, two equal keys, alpha, rename, seven relations, route revocation and rollback");
}

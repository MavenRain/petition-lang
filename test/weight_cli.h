/* The source decision precedes every artifact read or publication. */
#include "weight_reader.h"
static void binary_file(const char *path, const void *data, size_t size) {
  FILE *f = fopen(path, "wb");
  need(f && fwrite(data, 1, size, f) == size && !fclose(f), "write binary fixture");
}

static void no_artifact(char **cmd, const char *site) {
  int rc = run(cmd);
  verify(rc == 1 && !output_size && strstr(err,site) != NULL, cmd[2], cmd[1], site);
  verify(access(dst, F_OK) && errno == ENOENT, cmd[2], cmd[1], "absent");
  binary_file(dst, sentinel, sizeof sentinel);
  rc = run(cmd);
  verify(rc == 1 && !output_size && strstr(err,site) != NULL, cmd[2], cmd[1], site);
  verify(read_all(fopen(dst,"rb"),buf) == sizeof sentinel &&
         !memcmp(buf,sentinel,sizeof sentinel), cmd[2], cmd[1], "old bytes");
  need(!unlink(dst), "remove sentinel");
}

static void refuse_source(char *path, char *name, char *code, const char *site) {
  char *make[] = {CLI,"weights",path,name,"-o",dst,NULL};
  char *issue[] = {CLI,"certificate",path,name,dst,"-o",dst,NULL};
  char *check[] = {CLI,"check-weights",path,name,dst,dst,NULL};
  refused(path,code);
  verify(strstr(previous,site) != NULL, path, "source location", site);
  no_artifact(make,previous);
  no_artifact(issue,previous);
  verify(run(check) == 1 && !output_size && !strcmp(err,previous),path,check[1],code);
}

static void guest_weights(void) {
  static const struct { char *head, *term, *code; } invalid[] = {
    {"Rom ", "key := romOf t", "K_TYPE"},
    {"Rom t := romOf ", "key", "K_TYPE"},
    {"Trace key := romTrace ", "t key", "K_TYPE"},
    {"Trace key := romTrace layer ", "t", "K_TYPE"},
    {"Trace key := ", "romTrace layer", "K_ARITY"},
    {"Trace key := ", "romTrace layer key key", "K_ARITY"},
    {"Rom t := ", "romOf t t", "K_ARITY"},
    {"Rom t := ", "moveLookup fixedKey 0 1 layer", "K_TRANSPORT"},
    {"Rom t := moveLookup fixedKey ", "origin 1 layer", "K_DIMENSION"},
    {"", "Prod (Rom t) (Trace key) := pair layer (romTrace layer key)", "K_BOUND"},
    {"Stop key := stopOf ", "(first (stepAt (romTrace layer key) (position key 0)))", "K_TYPE"},
    {"Position key := COUNT ", "(finalOf (romTrace layer key))", "K_HALT"}
  };
  char *files[] = {"test/weights/laws.lang","test/weights/transport.lang"};
  unsigned i;
  for (i = 0; i < 2; i++) {
    char *cmd[] = {CLI,"check",files[i],NULL};
    verify(!run(cmd) && !strcmp(out,"ok\n") && !*err,files[i],"check","all laws");
    cmd[1] = "build";
    verify(!run(cmd) && strstr(out,"Rom ") && strstr(out,i ? "PathP" : "Trace addr") &&
           !*err,files[i],"build","precise judgments");
  }
  value(files[0],"checkedRun",NULL,NULL,NULL,
        "trace 505452010101030497050d053ada774746311da4e92a13a693065e397ef1d822b18505de45530364"
        "02010100000200ff0000010002010000000101000000ff00010200ff010001ffffffffffffffffffffffffffff\n");
  refuse_source("test/weights/wrong-table.lang","t","K_TYPE","bad: 8:33:");
  refuse_source("test/weights/wrong-transport.lang","t","K_TRANSPORT","bad: 9:41:");
  refuse_source("test/weights/last-address.lang","t","K_ENDPOINT","bad: 9:18:");
  for (i = 0; i < sizeof invalid/sizeof *invalid; i++) {
    FILE *f = fopen(src,"wb");
    need(f != NULL,"start static refusal");
    fputs(ROW_PREFIX "def layer : Rom t := romOf t\n", f);
    fprintf(f,"def bad : %s%s\n",invalid[i].head,invalid[i].term);
    need(!ferror(f) && !fclose(f),"finish refusal");
    refuse_source(src,"t",invalid[i].code,"bad: 8:");
    need(!unlink(src),"remove static refusal");
  }
  {
    FILE *f = fopen(src,"wb");
    need(f != NULL,"work example");
    fputs(ROW_PREFIX,f);
    for (i = 0; i < 300; i++) fprintf(f,"def block%u : Rom t := romOf t\n",i);
    need(!ferror(f) && !fclose(f),"finish work input");
    refused(src,"K_BOUND");
    verify(strstr(previous,"work") != NULL,src,"layer work","bounded");
    need(!unlink(src),"remove work input");
  }
}

static void external_weights(void) {
  static const struct { unsigned offset; unsigned char value; const char *code; } wrong[] = {
    {0,255,"W_FORMAT"}, {5,4,"W_PROGRAM"}, {5,5,"W_PROGRAM"}, {7,2,"W_FORMAT"}, {8,9,"W_ARITH"},
    {9,2,"W_ROUTE"}, {10,0,"W_ROUTE"}, {12,1,"W_TABLE"}, {14,2,"W_INPUT"},
    {15,4,"W_CONTEXT"}, {16,4,"W_PREDICT"}, {17,12,"W_TENSOR"}, {19,1,"W_STOP"},
    {84,255,"W_SHAPE"}, {92,255,"W_OFFSET"}, {96,0,"W_MAP"}, {102,2,"W_TENSOR"},
    {107,0,"W_SHAPE"}, {110,255,"W_OFFSET"}, {362,255,"W_WEIGHT"}
  };
  char *example = "examples/lookup.lang";
  char *make[] = {CLI,"weights",example,"snapshot","-o",src,NULL};
  char *issue[] = {CLI,"certificate",example,"snapshot",src,"-o",dst,NULL};
  char *check[] = {CLI,"check-weights",example,"snapshot",src,dst,NULL};
  char *wrong_kind[] = {CLI,"weights",example,"binaryRow","-o",dst,NULL};
  char *same[] = {CLI,"weights","test/weights/laws.lang","romTable",NULL};
  char w[5560], c[237];
  unsigned i;
  int rc = run(make);
  verify(!rc && !output_size && !*err,example,"weights","file only");
  if (rc) return;
  need(read_all(fopen(src,"rb"),buf) == 5559 && !memcmp(buf,"PTW\1",4),"PTW bytes");
  memcpy(w,buf,sizeof w);
  verify(!run(issue) && !output_size && !*err,example,"certificate","file only");
  need(read_all(fopen(dst,"rb"),buf) == 236 && !memcmp(buf,"PTC\1",4),"PTC bytes");
  memcpy(c,buf,sizeof c);
  reader_only(w,c);
  verify(run(make) == 2 && !output_size && strstr(err,"IO:") &&
         read_all(fopen(src,"rb"),buf) == 5559 && !memcmp(w,buf,5559),
         example,"weights","existing destination stays unchanged");
  issue[6] = src;
  verify(run(issue) == 2 && !output_size && strstr(err,"IO:") &&
         read_all(fopen(src,"rb"),buf) == 5559 && !memcmp(w,buf,5559),
         example,"certificate","aliased input stays unchanged");
  issue[6] = dst;
  verify(run(issue) == 2 && !output_size && strstr(err,"IO:") &&
         read_all(fopen(dst,"rb"),buf) == 236 && !memcmp(c,buf,236),
         example,"certificate","existing destination stays unchanged");
  verify(!run(check) && !strcmp(out,"ok\n") && !*err,example,"check-weights","checked");
  verify(!run(same) && !*err && output_size == 5559 && !memcmp(out,w,5559),
         example,"alpha","same entry despite different unrelated declarations and names");
  make[4] = NULL;
  issue[5] = NULL;
  verify(!run(make) && !*err && output_size == 5559 && !memcmp(out,w,5559),example,"weights","stdout");
  verify(!run(issue) && !*err && output_size == 236 && !memcmp(out,c,236),example,"certificate","stdout");
  issue[5] = "-o";
  for (i = 0; i < 5; i++) {
    static const char *codes[] = {"W_SIZE","W_SIZE","W_POSITION","W_CERT","W_PROGRAM"};
    unsigned len = i == 0 ? 235 : i == 1 ? 237 : 236;
    unsigned j = i == 2 ? 225 : i == 3 ? 96 : 20;
    char site[96];
    if (i >= 2) c[j] ^= 1;
    binary_file(dst,c,len);
    snprintf(site,sizeof site,"langc: %s: snapshot: 4:1:",codes[i]);
    verify(run(check) == 1 && !output_size && strstr(err,site),example,"bad PTC",site);
    if (i >= 2) c[j] ^= 1;
  }
  need(!unlink(dst),"remove test certificate");
  no_artifact(wrong_kind,"STORE_TARGET: binaryRow:");
  for (i = 0; i < sizeof wrong/sizeof *wrong; i++) {
    unsigned j = wrong[i].offset;
    char orig = w[j], site[96];
    need((unsigned char)orig != wrong[i].value,"mutation must change the image");
    w[j] = (char)wrong[i].value;
    binary_file(src,w,5559);
    snprintf(site,sizeof site,"langc: %s: snapshot: 4:1:",wrong[i].code);
    no_artifact(issue,site);
    w[j] = orig;
  }
  binary_file(src,w,5558);
  no_artifact(issue,"W_SIZE: snapshot: 4:1:");
  binary_file(src,w,5560);
  no_artifact(issue,"W_SIZE: snapshot: 4:1:");
  need(!unlink(src),"remove test weights");
  verify(run(issue) == 2 && !output_size && strstr(err,"IO: snapshot: 4:1:") &&
         access(dst,F_OK) && errno == ENOENT,example,"certificate","missing input");
  verify(run(check) == 2 && !output_size && strstr(err,"IO: snapshot: 4:1:"),
         example,"check-weights","missing input");
  issue[4] = tmp;
  verify(run(issue) == 2 && !output_size && strstr(err,"IO: snapshot: 4:1:") &&
         access(dst,F_OK) && errno == ENOENT,example,"certificate","failed stream read");
}

static void weight_cli(void) {
  unsigned n = cases, m = failures, r = refusals;
  guest_weights();
  external_weights();
  printf("S7 CLI %u commands, %u source refusals, %u failures\n",cases-n,refusals-r,failures-m);
}

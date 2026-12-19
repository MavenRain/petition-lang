/* The CLI test links the GGUF reader without its writer. */
#include "gguf_oracle.h"
#include "gguf.h"

/* A site such as "byte 4" must not match "byte 40": skip a hit
   that a digit follows. */
static int has_site(const char *text, const char *site) {
  const char *hit = strstr(text,site);
  size_t n = strlen(site);
  while (hit && hit[n] >= '0' && hit[n] <= '9') hit = strstr(hit+1,site);
  return hit != NULL;
}

static void gguf_refused(char **cmd, const char *code, const char *site) {
  char diagnostic[4096];
  int rc = run(cmd);
  verify(rc && !output_size && strstr(err,code) && (!site || has_site(err,site)),
         cmd[2],cmd[1],code);
  need(strlen(err) < sizeof diagnostic,"bounded GGUF diagnostic");
  strcpy(diagnostic,err);
  verify(access(dst,F_OK) && errno == ENOENT,cmd[2],cmd[1],"new destination absent");
  binary_file(dst,sentinel,sizeof sentinel);
  verify(run(cmd) == rc && !output_size && !strcmp(err,diagnostic),
         cmd[2],cmd[1],"same failure and location");
  verify(read_all(fopen(dst,"rb"),buf) == sizeof sentinel && !memcmp(buf,sentinel,sizeof sentinel),
         cmd[2],cmd[1],"unchanged old output");
  need(!unlink(dst),"remove sentinel");
}

static void gguf_guest(void) {
  static const struct { char *term, *code; } invalid[] = {
    {"GgufBlock t 0 := storeBlock layer 0","K_BOUND"},
    {"GgufBlock t 256 := storeBlock layer 256","K_BOUND"},
    {"GgufBlock t 1 := storeBlock layer 0","K_BOUND"},
    {"GgufBlock t 1 := storeBlock layer 256","K_BOUND"},
    {"GgufBlock t 1 := storeBlock layer 2","K_TYPE"},
    {"GgufBlock t 1 := storeBlock t 1","K_TYPE"},
    {"GgufBlock key 1 := storeBlock layer 1","K_TYPE"},
    {"GgufBlock t := storeBlock layer 1","K_ARITY"},
    {"GgufBlock t 1 := storeBlock layer","K_ARITY"},
    {"Rom t := loadBlock layer","K_TYPE"},
    {"Rom t := loadBlock packed 1","K_ARITY"},
    {"Trace key := romTrace packed key","K_TYPE"},
    {"Prod (GgufBlock t 1) (Trace key) := pair packed (runTrace key)","K_BOUND"},
    {"On (Address t) (GgufBlock t 1) := fun k => packed","K_FORM"},
    {"Together (GgufBlock t 1) (Rom t) := together packed layer","K_FORM"},
    {"GgufBlock t 1 := moveLookup fixedKey 0 1 packed","K_TRANSPORT"},
    {"GgufBlock t 1 := moveLookup fixedKey origin 1 packed","K_DIMENSION"},
    {"Stop key := stopOf (first (stepAt (romTrace (loadBlock packed) key) (position key 0)))","K_TYPE"}
  };
  char *good[] = {"test/gguf/laws.lang","test/gguf/transport.lang"};
  char *bad[] = {"test/gguf/wrong-route.lang","test/gguf/wrong-table.lang","test/gguf/wrong-endpoint.lang"};
  char *codes[] = {"K_TYPE","K_TYPE","K_ENDPOINT"};
  char *make[] = {CLI,"gguf",NULL,dst,"-o",dst,"1","t",dst,dst,NULL};
  char *check[] = {CLI,"check-gguf",NULL,dst,dst,"1","t",dst,dst,NULL};
  unsigned i;
  FILE *f;
  for (i = 0; i < 2; i++) {
    char *cmd[] = {CLI,"check",good[i],NULL};
    verify(!run(cmd) && !strcmp(out,"ok\n") && !*err,good[i],"check","laws");
    cmd[1] = "build";
    verify(!run(cmd) && strstr(out,"GgufBlock ") && strstr(out,i ? "PathP" : "Trace addr") &&
           !*err,good[i],"build","indexed blocks");
  }
  for (i = 0; i < 3; i++) {
    refused(bad[i],codes[i]);
    make[2] = check[2] = bad[i];
    gguf_refused(make,codes[i],previous);
    verify(run(check) == 1 && !output_size && !strcmp(err,previous),bad[i],check[1],"source first");
  }
  for (i = 0; i < sizeof invalid/sizeof *invalid; i++) {
    f = fopen(src,"wb");
    need(f != NULL,"new refusal");
    fputs(ROW_PREFIX "def layer : Rom t := romOf t\n"
          "def packed : GgufBlock t 1 := storeBlock layer 1\n",f);
    fprintf(f,"def bad : %s\n",invalid[i].term);
    need(!ferror(f) && !fclose(f),"write refusal");
    refused(src,invalid[i].code);
    verify(strstr(previous,"bad: 9:") != NULL,src,"block location","bad: 9:");
    need(!unlink(src),"remove refusal");
  }
  f = fopen(src,"wb");
  need(!!f,"proof work file");
  fputs(ROW_PREFIX "def layer : Rom t := romOf t\n",f);
  for (i = 0; i < 220; i++)
    fprintf(f,"def stored%u : GgufBlock t 7 := storeBlock layer 7\n",i);
  need(!ferror(f) && !fclose(f),"write block work");
  refused(src,"K_BOUND");
  verify(strstr(previous,"work") != NULL,src,"block introductions","work bound");
  need(!unlink(src),"remove work input");
}

static void separate_loader(const Sample *s, const uint8_t *raw, const Fixture *gg, size_t size) {
  static const char frame[] =
    "PIT1/1/1|https://github.com/acme/shop/issues|030401010002010200ffffff04007f80ff";
  uint8_t root[32], issues[32];
  LookupTable table;
  LookupBudget limits = {1,5,5,TRACE_LIMIT};
  Repository repo = {4,4,{'a','c','m','e'},{'s','h','o','p'}};
  GgufBytes input = {raw,gg->size}, file = {(const uint8_t *)buf,size};
  GgufRequest request = {0};
  GgufRoute *a = &request.entries[0];
  GgufError error;
  request.count = 1;
  need(lookup_prepare(&table,&repo,3,4,(const uint8_t *)frame,sizeof frame-1,limits) == LK_OK,
       "known table of the first entry");
  record_key("Codebase","codebase",NULL,0,"https://github.com/Acme/Shop",root);
  record_key("Issues","issuesOf",root,0,NULL,issues);
  record_key("IssueTable","tableOf",issues,1,frame,a->program.key);
  a->program.table = &table;
  a->id = 1;
  a->slot = 3;
  a->weights.data = s->w;
  a->weights.size = s->nw;
  a->certificate.data = s->c;
  a->certificate.size = s->nc;
  need(gguf_verify(input,file,&request,&error),"independent loader");
  a->slot = 4;
  need(!gguf_verify(input,file,&request,&error) && !strcmp(error.code,"G_ROUTE"),
       "equal key in a different slot");
  a->slot = 3;
  a->program.key[0] ^= 1;
  need(!gguf_verify(input,file,&request,&error) && !strcmp(error.code,"W_PROGRAM"),
       "substituted program");
}

/* Exercise the parser through the public writer. Each failed write
   must leave either an absent name or the original sentinel. */
static void invalid_bases(char **cmd, const Fixture *gg, const uint8_t *raw) {
  struct Mutation { size_t pos; uint64_t x; unsigned bytes; const char *code; };
  const struct Mutation v[] = {
    {4,4,4,"G_VERSION"},
    {8,UINT64_MAX,8,"G_COUNT"},
    {16,65,8,"G_COUNT"},
    {24,UINT64_MAX,8,"G_NAME"},
    {gg->value[1],4097,8,"G_STRING"},
    {gg->value[2],2,1,"G_BOOL"},
    {gg->value[7]-12,9,4,"G_TYPE"},
    {gg->value[7]-8,UINT64_MAX,8,"G_COUNT"},
    {gg->value[9],0,4,"G_ALIGN"},
    {gg->tensor[0]+21,65537,8,"G_SHAPE"},
    {gg->tensor[1]-12,UINT32_MAX,4,"G_TYPE"},
    {gg->tensor[2]-8,0,8,"G_OFFSET"},
    {gg->tensor[3]-8,UINT64_MAX,8,"G_OFFSET"},
    {gg->data+gg->end[2],255,1,"G_PADDING"}
  };
  uint8_t copy[8192];
  char at[48];
  unsigned i;
  need(gg->size < sizeof copy,"valid base size");
  for (i = 0; i < sizeof v/sizeof *v; i++) {
    memcpy(copy,raw,gg->size);
    little(copy+v[i].pos,v[i].x,v[i].bytes);
    binary_file(src,copy,gg->size);
    snprintf(at,sizeof at,"byte %zu",v[i].pos);
    gguf_refused(cmd,v[i].code,at);
  }
  memcpy(copy,raw,gg->size);
  memcpy(copy+gg->key[3]+8,"fixture.flag",12);
  binary_file(src,copy,gg->size);
  gguf_refused(cmd,"G_DUPLICATE",NULL);
  memcpy(copy+gg->key[3]+8,"petition.abc",12);
  binary_file(src,copy,gg->size);
  gguf_refused(cmd,"G_RESERVED",NULL);
  memcpy(copy,raw,gg->size);
  for (i = 0; i < 4; i++) little(copy+gg->tensor[3]+21+8*i,65536,8);
  binary_file(src,copy,gg->size);
  gguf_refused(cmd,"G_SIZE",NULL);
  binary_file(src,raw,gg->size-1);
  gguf_refused(cmd,"G_TRUNCATED",NULL);
  binary_file(src,raw,gg->size+1);
  gguf_refused(cmd,"G_TRAILING",NULL);
  need(!truncate(src,GGUF_BASE_LIMIT+1),"base cap plus one");
  gguf_refused(cmd,"G_SIZE","byte 0");
  binary_file(src,raw,gg->size);
}

static void gguf_files(void) {
  static uint8_t gold[CAP], raw[8192], weights[4][6000], certs[4][512];
  Fixture gg = fixture(raw,128);
  Expected image;
  char *names[] = {"parcels","twin","pickup","depot"}, *ids[] = {"1","2","7","255"};
  char *wrong[] = {"","0","01","+1","-1","1 ","256","257",MAX_N,"18446744073709551616"};
  unsigned slots[] = {3,4,5,8};
  Sample pair[4];
  char paths[4][2][128], alias[128], *program = "test/gguf/laws.lang";
  char *make[27] = {CLI,"gguf",program,src,"-o",dst};
  char *read[26] = {CLI,"check-gguf",program,src,dst};
  unsigned i;
  size_t n;
  snprintf(alias,sizeof alias,"%s/alias",tmp);
  binary_file(src,raw,gg.size);
  for (i = 0; i < 4; i++) {
    char *get[] = {CLI,"weights",program,names[i],"-o",paths[i][0],NULL};
    char *issue[] = {CLI,"certificate",program,names[i],paths[i][0],"-o",paths[i][1],NULL};
    snprintf(paths[i][0],128,"%s/%u.ptw",tmp,i);
    snprintf(paths[i][1],128,"%s/%u.ptc",tmp,i);
    need(!run(get) && !*err && !output_size,"weights for route");
    need(!run(issue) && !*err && !output_size,"certificate for route");
    pair[i].slot = slots[i];
    pair[i].id = (unsigned)atoi(ids[i]);
    pair[i].w = weights[i];
    pair[i].c = certs[i];
    pair[i].nw = read_all(fopen(paths[i][0],"rb"),buf);
    need(pair[i].nw <= sizeof weights[i],"small coefficient fixture");
    memcpy(weights[i],buf,pair[i].nw);
    pair[i].nc = read_all(fopen(paths[i][1],"rb"),buf);
    need(pair[i].nc <= sizeof certs[i],"small certificate fixture");
    memcpy(certs[i],buf,pair[i].nc);
    make[6+4*i] = read[5+4*i] = ids[i];
    make[7+4*i] = read[6+4*i] = names[i];
    make[8+4*i] = read[7+4*i] = paths[i][0];
    make[9+4*i] = read[8+4*i] = paths[i][1];
    if (!i || i == 3) {
      image = expected_file(gold,sizeof gold,raw,&gg,pair,i+1);
      verify(!run(make) && !*err && !output_size,program,"gguf","file only");
      n = read_all(fopen(dst,"rb"),buf);
      need(n == image.size && !memcmp(buf,gold,n),"all expected GGUF bytes");
      if (!i) separate_loader(pair,raw,&gg,n);
      verify(!run(read) && !strcmp(out,"ok\n") && !*err,program,"check-gguf","all routes");
      verify(run(make) && !output_size && strstr(err,"G_DEST") &&
             read_all(fopen(dst,"rb"),buf) == n && !memcmp(buf,gold,n),program,"gguf","no overwrite");
      gold[image.data+gg.at[3]+17] ^= 1;
      binary_file(dst,gold,n);
      verify(run(read) && !output_size && strstr(err,"G_ORIGINAL") && strstr(err,"byte "),
             program,"check-gguf","old binary payload");
      gold[image.data+gg.at[3]+17] ^= 1;
      binary_file(dst,gold,n-1);
      verify(run(read) && !output_size && strstr(err,"G_TRUNCATED"),
             program,"check-gguf","one byte short");
      binary_file(dst,gold,n+1);
      verify(run(read) && !output_size && strstr(err,"G_TRAILING"),
             program,"check-gguf","one byte long");
      need(!unlink(dst),"remove test output");
    }
  }
  need(pair[0].nw == pair[1].nw && !memcmp(weights[0],weights[1],pair[0].nw) &&
       pair[0].nw == pair[2].nw && memcmp(weights[0],weights[2],pair[0].nw),
       "shared table and separate dependencies");
  read[9] = NULL;
  binary_file(dst,gold,image.size);
  verify(run(read) && !output_size && strstr(err,"G_ROUTE"),program,"check-gguf","missing groups");
  read[9] = "2";
  read[6] = "twin";
  read[10] = "parcels";
  verify(run(read) && !output_size && strstr(err,"G_ROUTE"),program,"check-gguf","swapped slots");
  read[6] = "parcels";
  read[10] = "twin";
  need(!unlink(dst),"drop route test file");
  make[22] = "255";
  make[23] = names[0];
  make[24] = paths[0][0];
  make[25] = paths[0][1];
  gguf_refused(make,"G_ROUTE",NULL);
  make[22] = NULL;
  make[6] = NULL;
  gguf_refused(make,"G_ROUTE",NULL);
  for (i = 0; i < sizeof wrong/sizeof *wrong; i++) {
    make[6] = wrong[i];
    gguf_refused(make,"G_ROUTE",NULL);
  }
  make[6] = "2";
  gguf_refused(make,"G_ROUTE",NULL);
  make[6] = "3";
  gguf_refused(make,"G_ROUTE",NULL);
  make[6] = "1";
  make[11] = "parcels";
  gguf_refused(make,"G_ROUTE",NULL);
  make[11] = "twin";
  make[7] = "original";
  gguf_refused(make,"STORE_TARGET",NULL);
  make[7] = "unknown";
  gguf_refused(make,"STORE_NAME",NULL);
  make[7] = "parcels";
  make[8] = paths[2][0];
  gguf_refused(make,"W_PROGRAM","parcels: 4:1:");
  make[8] = paths[0][0];
  make[9] = paths[2][1];
  gguf_refused(make,"W_PROGRAM","parcels: 4:1:");
  make[9] = paths[0][1];
  binary_file(paths[3][1],certs[3],pair[3].nc-1);
  gguf_refused(make,"W_SIZE","depot: 11:1:");
  binary_file(paths[3][1],certs[3],pair[3].nc);
  certs[0][136] ^= 1;
  binary_file(paths[0][1],certs[0],pair[0].nc);
  gguf_refused(make,"W_STOP","parcels: 4:1:");
  certs[0][136] ^= 1;
  binary_file(paths[0][1],certs[0],pair[0].nc);
  raw[0] = 0;
  binary_file(src,raw,gg.size);
  gguf_refused(make,"G_FORMAT","byte 0");
  raw[0] = 'G';
  binary_file(src,raw,gg.size);
  invalid_bases(make,&gg,raw);
  need(!link(src,alias),"hard link to input");
  make[5] = alias;
  verify(run(make) && !output_size && strstr(err,"G_DEST"),program,"gguf","hard link");
  need(!unlink(alias) && !symlink("output.lang",alias),"final symbolic link");
  verify(run(make) && !output_size && strstr(err,"G_DEST"),program,"gguf","symbolic link");
  make[3] = alias;
  make[5] = dst;
  gguf_refused(make,"G_IO",NULL);
  make[3] = src;
  need(!unlink(alias),"drop alias");
  make[5] = src;
  verify(run(make) && !output_size && strstr(err,"G_DEST"),program,"gguf","input name");
  make[5] = paths[2][1];
  verify(run(make) && !output_size && strstr(err,"G_DEST"),program,"gguf","certificate name");
  need(read_all(fopen(src,"rb"),buf) == gg.size && !memcmp(buf,raw,gg.size),"same input");
  for (i = 0; i < 4; i++) {
    need(read_all(fopen(paths[i][0],"rb"),buf) == pair[i].nw &&
         !memcmp(buf,weights[i],pair[i].nw),"same weights");
    need(read_all(fopen(paths[i][1],"rb"),buf) == pair[i].nc &&
         !memcmp(buf,certs[i],pair[i].nc),"same certificate");
    need(!unlink(paths[i][0]) && !unlink(paths[i][1]),"drop route inputs");
  }
  need(!unlink(src),"drop test base");
}

static void gguf_cli(void) {
  unsigned start = cases, initial = refusals;
  gguf_guest();
  gguf_files();
  printf("S8 %u commands, %u guest refusals, %u failures\n",
         cases-start,refusals-initial,failures);
}

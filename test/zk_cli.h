/* Keep the opening on stdin. The verifier never receives it. */
static void private_refusal(char **args, const char *input, int expected, const char *code) {
  int status = run_input(args,input);
  verify(status == expected && !output_size && strstr(err,code),args[2],args[1],code);
}

/* Stdout refuses each write, so the command shows no commitment. */
static void sealed_refusal(char **args, const char *input, int expected, const char *code) {
  int status = run_io(args,input,1);
  verify(status == expected && !output_size && strstr(err,code),args[2],args[1],code);
}

static void zk_modes(char *c, char *hex, char *opening) {
  char path[128], alias[140], result[193], empty_in[128], empty_open[128], empty_id[193];
  char upper[193];
  char *file = "examples/lookup.lang", *table = "snapshot";
  char *commit[] = {CLI,"prove-zk",file,table,"--committed",path,src,c,"-o",dst,NULL};
  char *verify_id[] = {CLI,"verify-zk",file,table,hex,"--committed",result,src,c,dst,NULL};
  char *reveal[] = {CLI,"zk-open",file,table,result,NULL};
  char *predicate[] = {CLI,"prove-zk",file,table,"--predicate","prefix=00",src,c,NULL};
  char *condition[] = {CLI,"verify-zk",file,table,hex,"--predicate","prefix=00",src,c,dst,NULL};
  char *reader[] = {"build/zk-reader",src,c,hex,dst,"--committed",result,NULL};
  char *public_prove[] = {CLI,"prove-zk",file,table,"--public",src,c,"-o",dst,NULL};
  char *public_check[] = {CLI,"verify-zk",file,table,hex,"--public","00ff",src,c,dst,NULL};
  char *empty_commit[] = {CLI,"zk-commit",file,table,"-o",empty_open,NULL};
  struct stat st;
  uint8_t bytes[129] = {0};
  snprintf(path,sizeof path,"%s/result.opening",tmp);
  snprintf(alias,sizeof alias,"%s/./result.opening",tmp);
  snprintf(empty_in,sizeof empty_in,"%s/empty.token",tmp);
  snprintf(empty_open,sizeof empty_open,"%s/empty.opening",tmp);
  verify(!run(public_check) && !strcmp(out,"ok\n") && !*err,file,"--public","PTZ1");
  private_refusal(condition,NULL,1,"ZK_SIZE:");
  verify_id[6] = hex;
  private_refusal(verify_id,NULL,1,"ZK_SIZE:");
  verify_id[6] = result;
  private_refusal(commit,opening,2,"IO:");
  need(access(path,F_OK) != 0 && read_all(fopen(dst,"rb"),buf) == ZK_PROOF_SIZE &&
       !memcmp(buf,"PTZ\1",4),"keep earlier proof, create no opening");
  need(!unlink(dst),"remove public proof");
  need(!run_input(public_prove,opening) && !output_size && !*err,"explicit --public prove");
  verify(!run(public_check) && !strcmp(out,"ok\n") && !*err,file,"--public","explicit");
  need(!unlink(dst),"remove explicit public proof");
  commit[8] = NULL;
  private_refusal(commit,opening,2,"USAGE:");
  commit[8] = "-o";
  commit[9] = path;
  private_refusal(commit,opening,2,"USAGE:");
  need(access(path,F_OK) != 0,"identical paths create no file");
  commit[9] = alias;
  private_refusal(commit,opening,2,"IO:");
  need(access(path,F_OK) != 0,"aliased paths roll back");
  commit[9] = dst;
  sealed_refusal(commit,opening,2,"IO: -: cannot write stdout");
  need(access(dst,F_OK) && access(path,F_OK),"no pair after lost output commitment");
  binary_file(path,"earlier",7);
  private_refusal(commit,opening,2,"IO:");
  need(access(dst,F_OK) && read_all(fopen(path,"rb"),buf) == 7 &&
       !memcmp(buf,"earlier",7) && !unlink(path),"keep earlier opening, roll back proof");
  need(!run_input(commit,opening) && !*err && output_size == 193 && out[192] == '\n' &&
       strspn(out,"0123456789abcdef") == 192,"committed result ID only");
  memcpy(result,out,192);
  result[192] = 0;
  memcpy(upper,result,193);
  upper[0] = upper[0] >= 'a' && upper[0] <= 'f' ? (char)(upper[0]-32) : 'A';
  need(!stat(path,&st) && !(st.st_mode&077) &&
       read_all(fopen(path,"rb"),buf) == 128,"private result opening");
  memcpy(bytes,buf,128);
  need(read_all(fopen(dst,"rb"),buf) == ZK_COMMITTED_PROOF_SIZE &&
       !memcmp(buf,"PTZ\2",4) && buf[296] == 1,"committed frame");
  verify(!run_input(reveal,path) && !strcmp(out,"00ff\n") && !*err,file,"zk-open","00ff");
  sealed_refusal(reveal,path,2,"IO: -: cannot write stdout");
  reader[4] = path;
  reader[5] = "--open";
  verify(!run(reader) && !*err && strstr(out,"separate verifier checked PTZ2"),
         file,"--open","reader");
  reader[4] = dst;
  reader[5] = "--committed";
  reveal[4] = hex;
  private_refusal(reveal,path,1,"ZK_OPENING:");
  reveal[4] = "00";
  private_refusal(reveal,path,1,"ZK_OPENING:");
  reveal[4] = upper;
  private_refusal(reveal,path,1,"ZK_OPENING:");
  reveal[4] = result;
  bytes[3] ^= 1;
  binary_file(path,bytes,128);
  private_refusal(reveal,path,1,"ZK_OPENING:");
  bytes[3] ^= 1;
  binary_file(path,bytes,127);
  private_refusal(reveal,path,1,"ZK_OPENING:");
  binary_file(path,bytes,129);
  private_refusal(reveal,path,1,"ZK_OPENING:");
  need(!unlink(path),"remove result opening before verification");
  verify(!run(verify_id) && !strcmp(out,"ok\n") && !*err,file,"--committed","ok");
  verify(!run(reader) && !*err && strstr(out,"separate verifier checked PTZ2"),
         file,"--committed","reader");
  verify_id[6] = hex;
  private_refusal(verify_id,NULL,1,"ZK_HEADER:");
  verify_id[6] = "00";
  private_refusal(verify_id,NULL,1,"ZK_OPENING:");
  verify_id[6] = upper;
  private_refusal(verify_id,NULL,1,"ZK_OPENING:");
  verify_id[6] = result;
  private_refusal(condition,NULL,1,"ZK_SIZE:");
  private_refusal(public_check,NULL,1,"ZK_SIZE:");
  need(!unlink(dst),"remove committed proof");

  binary_file(empty_in,"257\n",4);
  need(!run_input(empty_commit,empty_in) && !*err && output_size == 193,"empty row input commit");
  need(!run_input(commit,empty_open) && !*err && output_size == 193 && out[192] == '\n' &&
       strspn(out,"0123456789abcdef") == 192,"empty row output commit");
  memcpy(empty_id,out,192);
  empty_id[192] = 0;
  reveal[4] = empty_id;
  verify(!run_input(reveal,path) && output_size == 1 && !strcmp(out,"\n") && !*err,
         file,"zk-open","empty");
  reveal[4] = result;
  need(!unlink(dst) && !unlink(path) && !unlink(empty_open) && !unlink(empty_in),
       "remove empty row committed artifacts");

  predicate[5] = "prefix=ff";
  private_refusal(predicate,opening,1,"ZK_PREDICATE:");
  predicate[5] = "length=01..4";
  private_refusal(predicate,opening,1,"ZK_PREDICATE:");
  predicate[5] = "prefix=00";
  need(!run_input(predicate,opening) && !*err && output_size == ZK_PREDICATE_PROOF_SIZE &&
       !memcmp(out,"PTZ\2",4) && out[296] == 2,"predicate frame");
  binary_file(dst,out,output_size);
  verify(!run(condition) && !strcmp(out,"ok\n") && !*err,file,"--predicate","ok");
  reader[5] = "--predicate";
  reader[6] = predicate[5];
  verify(!run(reader) && !*err && strstr(out,"separate verifier checked PTZ2"),
         file,"--predicate","reader");
  condition[6] = "nonempty";
  private_refusal(condition,NULL,1,"ZK_HEADER:");
  condition[6] = "contains=";
  private_refusal(condition,NULL,1,"ZK_PREDICATE:");
  private_refusal(verify_id,NULL,1,"ZK_SIZE:");
  private_refusal(public_check,NULL,1,"ZK_SIZE:");
  need(!unlink(dst),"remove predicate proof");
}

static void zk_inserted_modes(char *file, char *base, char *image, char *c,
                              char *hex, char *opening) {
  char path[128], result[193];
  char *prove[] = {CLI,"prove-zk",file,"duplicate","--committed",path,"--gguf",base,image,
                   "1","cases",src,c,"255","duplicate",src,c,"-o",dst,NULL};
  char *check[] = {CLI,"verify-zk",file,"duplicate",hex,"--committed",result,"--gguf",
                   base,image,"1","cases",src,c,"255","duplicate",src,c,dst,NULL};
  char *open_id[] = {CLI,"zk-open",file,"duplicate",result,NULL};
  char *packed[] = {CLI,"verify-zk",file,"duplicate",hex,"--committed",result,src,c,dst,NULL};
  snprintf(path,sizeof path,"%s/route.opening",tmp);
  need(!run_input(prove,opening) && !*err && output_size == 193,"routed output commitment");
  memcpy(result,out,192);
  result[192] = 0;
  need(read_all(fopen(dst,"rb"),buf) == ZK_COMMITTED_PROOF_SIZE &&
       !memcmp(buf,"PTZ\2\2\377\0\4",8),"committed slot");
  verify(!run_input(open_id,path) && !strcmp(out,"00ff\n") && !*err,file,"zk-open","routed");
  need(!unlink(path),"remove routed result opening");
  verify(!run(check) && !strcmp(out,"ok\n") && !*err,file,check[1],"committed route");
  private_refusal(packed,NULL,1,"ZK_HEADER:");
  check[3] = "cases";
  private_refusal(check,NULL,1,"ZK_HEADER:");
  check[3] = "duplicate";
  need(!unlink(dst),"remove routed committed proof");

  prove[4] = check[5] = packed[5] = "--predicate";
  prove[5] = check[6] = packed[6] = "one-of=empty,00ff";
  need(!run_input(prove,opening) && !output_size && !*err,"predicate to file");
  need(read_all(fopen(dst,"rb"),buf) == ZK_PREDICATE_PROOF_SIZE &&
       !memcmp(buf,"PTZ\2\2\377\0\4",8),"predicate slot");
  verify(!run(check) && !strcmp(out,"ok\n") && !*err,file,check[1],"predicate route");
  private_refusal(packed,NULL,1,"ZK_HEADER:");
  check[14] = "254";
  private_refusal(check,NULL,1,"ZK_ROUTE:");
}

static void zk_inserted(char *c, char *hex, char *opening) {
  char base[128], image[128], *file = "test/forward/laws.lang";
  char *insert[] = {CLI,"gguf",file,base,"-o",image,
                    "1","cases",src,c,"255","duplicate",src,c,NULL};
  char *prove[] = {CLI,"prove-zk",file,"duplicate","--gguf",base,image,
                   "1","cases",src,c,"255","duplicate",src,c,NULL};
  char *check[] = {CLI,"verify-zk",file,"duplicate",hex,"00ff","--gguf",base,image,
                   "1","cases",src,c,"255","duplicate",src,c,dst,NULL};
  char *packed[] = {CLI,"verify-zk",file,"duplicate",hex,"00ff",src,c,dst,NULL};
  static uint8_t bytes[8192];
  Fixture f = fixture(bytes,32);
  snprintf(base,sizeof base,"%s/zk-base",tmp);
  snprintf(image,sizeof image,"%s/zk-image",tmp);
  binary_file(base,bytes,f.size);
  need(!run(insert) && !output_size && !*err,"S13 insert two slots");
  need(!run_input(prove,opening) && !*err && output_size == ZK_PROOF_SIZE &&
       !memcmp(out,"PTZ\1\2\377\0\4",8),"S13 routed proof on stdout");
  binary_file(dst,out,output_size);
  verify(!run(check) && !strcmp(out,"ok\n") && !*err,file,check[1],"routed");
  private_refusal(packed,NULL,1,"ZK_HEADER:");
  check[3] = "cases";
  private_refusal(check,NULL,1,"ZK_HEADER:");
  check[3] = "duplicate";
  check[13] = "254";
  private_refusal(check,NULL,1,"ZK_ROUTE:");
  check[13] = "255";
  bytes[f.data] ^= 1;
  binary_file(base,bytes,f.size);
  private_refusal(check,NULL,1,"ZK_ROUTE:");
  need(!unlink(dst),"remove PTZ1");
  bytes[f.data] ^= 1;
  binary_file(base,bytes,f.size);
  zk_inserted_modes(file,base,image,c,hex,opening);
  need(!unlink(dst) && !unlink(image) && !unlink(base),"remove routed proof and images");
}

static void zk_cli(void) {
  char c[128], input[128], opening[128], hex[193], *file = "examples/lookup.lang";
  char *weights[] = {CLI,"weights",file,"snapshot","-o",src,NULL};
  char *cert[] = {CLI,"certificate",file,"snapshot",src,"-o",c,NULL};
  char *commit[] = {CLI,"zk-commit",file,"snapshot","-o",opening,NULL};
  char *prove[] = {CLI,"prove-zk",file,"snapshot",src,c,"-o",dst,NULL};
  char *check[] = {CLI,"verify-zk",file,"snapshot",hex,"00ff",src,c,dst,NULL};
  char *reader[] = {"build/zk-reader",src,c,hex,dst,NULL};
  char *leak[] = {CLI,"prove-zk",file,"snapshot","513",src,c,NULL};
  char *laws[] = {CLI,"check","--json","examples/private.lang",NULL};
  char *fmt[] = {CLI,"fmt","--check","examples/private.lang",NULL};
  unsigned start = cases, bad = failures;
  struct stat st;
  char secret[67] = {0};
  snprintf(c,sizeof c,"%s/zk.ptc",tmp);
  snprintf(input,sizeof input,"%s/token",tmp);
  snprintf(opening,sizeof opening,"%s/opening",tmp);
  verify(!run(laws) && !*err && strstr(out,"\"ok\":true") &&
         strstr(out,"\"parsed\":8,\"typed\":8,\"laws_discharged\":2"),
         laws[3],"check","S13 indexed output laws");
  verify(!run(fmt) && !*err && !output_size,fmt[3],"fmt","canonical");
  need(!run(weights) && !output_size && !*err,"S13 PTW");
  need(!run(cert) && !output_size && !*err,"S13 PTC");
  binary_file(input,"0513\n",5);
  private_refusal(commit,input,1,"ZK_INPUT:");
  binary_file(input,"513\0\n",5);
  private_refusal(commit,input,1,"ZK_INPUT:");
  binary_file(input,"514\n",4);
  private_refusal(commit,input,1,"ZK_INPUT:");
  need(access(opening,F_OK) != 0,"invalid token published no opening");
  binary_file(input,"513\n",4);
  sealed_refusal(commit,input,2,"IO: -: cannot write stdout");
  need(access(opening,F_OK) != 0,"lost commitment published no opening");
  need(!run_input(commit,input) && !*err && output_size == 193 && out[192] == '\n' &&
       strspn(out,"0123456789abcdef") == 192,"S13 commitment");
  memcpy(hex,out,192);
  hex[192] = 0;
  need(!stat(opening,&st) && !(st.st_mode&077) &&
       read_all(fopen(opening,"rb"),buf) == 66,"private opening");
  memcpy(secret,buf,66);
  private_refusal(commit,input,2,"IO:");
  need(read_all(fopen(opening,"rb"),buf) == 66 && !memcmp(buf,secret,66),"no replacement");
  private_refusal(leak,NULL,2,"USAGE:");
  binary_file(input,secret,65);
  private_refusal(prove,input,1,"ZK_INPUT:");
  binary_file(input,secret,67);
  private_refusal(prove,input,1,"ZK_INPUT:");
  need(access(dst,F_OK) != 0,"invalid opening published no proof");
  need(!run_input(prove,opening) && !output_size && !*err,"S13 proof to new file");
  need(read_all(fopen(dst,"rb"),buf) == ZK_PROOF_SIZE && !memcmp(buf,"PTZ\1",4),
       "S13 fixed wire size");
  verify(!run(check) && !strcmp(out,"ok\n") && !*err,file,check[1],"standalone");
  verify(!run(reader) && !*err && strstr(out,"S13 separate verifier checked PTZ1"),
         file,"reader","separate link");
  check[4] = "00";
  private_refusal(check,NULL,1,"ZK_INPUT:");
  check[4] = hex;
  check[5] = "00FF";
  private_refusal(check,NULL,1,"ZK_OUTPUT:");
  check[5] = "";
  private_refusal(check,NULL,1,"ZK_HEADER:");
  check[5] = "00ff";
  binary_file(dst,buf,ZK_PROOF_SIZE-1);
  private_refusal(check,NULL,1,"ZK_SIZE:");
  binary_file(dst,buf,ZK_PROOF_SIZE+1);
  private_refusal(check,NULL,1,"ZK_SIZE:");
  binary_file(dst,buf,ZK_PROOF_SIZE);
  zk_modes(c,hex,opening);
  zk_inserted(c,hex,opening);
  need(!unlink(opening) && !unlink(input) && !unlink(c) && !unlink(src),"S13 remove inputs");
  printf("S13 CLI %u commands, %u failures\n",cases-start,failures-bad);
}

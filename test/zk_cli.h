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
  need(!unlink(dst) && !unlink(image) && !unlink(base),"remove PTZ1 images");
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
  need(!unlink(dst),"remove standalone proof");
  zk_inserted(c,hex,opening);
  need(!unlink(opening) && !unlink(input) && !unlink(c) && !unlink(src),"S13 remove inputs");
  printf("S13 CLI %u commands, %u failures\n",cases-start,failures-bad);
}

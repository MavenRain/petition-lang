/* The expected input, key and output are independent of the proof. */
static void forward_refused(char **args, int status, const char *code) {
  int rc = run(args);
  verify(rc == status && !output_size && strstr(err,code),args[2],args[1],code);
}

static void forward_inserted(char *c, char *hex) {
  char base[128], image[128], *file = "test/forward/laws.lang";
  char *insert[] = {CLI,"gguf",file,base,"-o",image,
                    "1","cases",src,c,"255","duplicate",src,c,NULL};
  char *prove[] = {CLI,"prove-forward",file,"duplicate","513","--gguf",base,image,
                   "1","cases",src,c,"255","duplicate",src,c,"-o",dst,NULL};
  char *check[] = {CLI,"verify-forward",file,"duplicate",hex,"00ff","--gguf",base,image,
                   "1","cases",src,c,"255","duplicate",src,c,dst,NULL};
  char *packed[] = {CLI,"verify-forward",file,"duplicate",hex,"00ff",src,c,dst,NULL};
  static uint8_t bytes[8192];
  Fixture f = fixture(bytes,32);
  snprintf(base,sizeof base,"%s/forward-base",tmp);
  snprintf(image,sizeof image,"%s/forward-image",tmp);
  binary_file(base,bytes,f.size);
  need(!run(insert) && !output_size && !*err,"S12 insert both slots");
  need(!run(prove) && !output_size && !*err,"S12 routed proof");
  need(read_all(fopen(dst,"rb"),buf) == 1399240 &&
       !memcmp(buf,"PTF\1\2\377\0\4",8),"S12 second slot");
  verify(!run(check) && !strcmp(out,"ok\n") && !*err,file,check[1],"routed");
  forward_refused(packed,1,"FW_HEADER:");
  check[3] = "cases";
  forward_refused(check,1,"FW_HEADER:");
  check[3] = "duplicate";
  check[13] = "254";
  forward_refused(check,1,"FW_ROUTE:");
  check[13] = "255";
  check[14] = "cases";
  forward_refused(check,1,"G_ROUTE:");
  check[14] = "duplicate";
  need(!unlink(dst),"remove routed proof");
  prove[3] = "layer";
  no_artifact(prove,"G_ROUTE:");
  prove[3] = "duplicate";
  bytes[f.data] ^= 1;
  binary_file(base,bytes,f.size);
  no_artifact(prove,"FW_ROUTE:");
  need(!unlink(image) && !unlink(base),"remove addition");
}

static void forward_cli(void) {
  static char saved[1399241];
  char c[128], hex[193], *file = "examples/lookup.lang";
  char *laws[] = {"test/forward/laws.lang","test/forward/last.lang"};
  char *weights[] = {CLI,"weights",file,"snapshot","-o",src,NULL};
  char *cert[] = {CLI,"certificate",file,"snapshot",src,"-o",c,NULL};
  char *input[] = {CLI,"trace-commit",file,"snapshot","513",NULL};
  char *prove[] = {CLI,"prove-forward",file,"snapshot","513",src,c,"-o",dst,NULL};
  char *check[] = {CLI,"verify-forward",file,"snapshot",hex,"00ff",src,c,dst,NULL};
  char *reader[] = {"build/forward-reader",src,c,hex,dst,NULL};
  unsigned i, start = cases, bad = failures;
  snprintf(c,sizeof c,"%s/forward.ptc",tmp);
  for (i = 0; i < 2; i++) {
    char *args[] = {CLI,"check","--json",laws[i],NULL};
    char *format[] = {CLI,"fmt","--check",laws[i],NULL};
    char *counts[] = {"\"parsed\":11,\"typed\":11,\"laws_discharged\":2",
                      "\"parsed\":7,\"typed\":7,\"laws_discharged\":1"};
    verify(!run(args) && !*err && strstr(out,"\"ok\":true") && strstr(out,counts[i]) &&
           strstr(out,"\"diagnostics\":[]"),laws[i],"check","indexed laws");
    verify(!run(format) && !*err && !output_size,laws[i],"fmt","canonical");
  }
  refused("test/forward/wrong-slot.lang","K_TYPE");
  refused("test/forward/wrong-output.lang","K_ENDPOINT");
  need(!run(weights) && !output_size && !*err,"S12 PTW");
  need(!run(cert) && !output_size && !*err,"S12 PTC");
  need(!run(input) && !*err && output_size == 193 && out[192] == '\n' &&
       strspn(out,"0123456789abcdef") == 192,"S12 commitment");
  memcpy(hex,out,192);
  hex[192] = 0;
  need(!run(prove) && !output_size && !*err,"S12 new proof");
  need(read_all(fopen(dst,"rb"),buf) == 1399240 && !memcmp(buf,"PTF\1\0\1\0\0",8),
       "S12 proof bytes");
  memcpy(saved,buf,sizeof saved);
  verify(!run(check) && !strcmp(out,"ok\n") && !*err,file,check[1],"accepted");
  verify(!run(reader) && !*err && !strcmp(out,
         "S7 separate reader checked the PTN dependency keys, PTW and PTC\n"
         "S12 separate verifier checked PTF1 and refused a changed divisor\n"),
         file,"reader","separate link");
  forward_refused(prove,2,"IO:");
  need(read_all(fopen(dst,"rb"),buf) == 1399240 && !memcmp(buf,saved,1399240),"no replacement");
  prove[7] = NULL;
  verify(!run(prove) && !*err && output_size == 1399240 && !memcmp(out,saved,1399240),
         file,prove[1],"repeat on stdout");
  prove[7] = "-o";
  check[4] = "00";
  forward_refused(check,1,"FW_INPUT:");
  check[4] = hex;
  check[5] = "00FF";
  forward_refused(check,1,"FW_OUTPUT:");
  check[5] = "ff00";
  forward_refused(check,1,"FW_OUTPUT:");
  check[5] = "00ff";
  saved[361+1270+2*276] ^= 1;
  binary_file(dst,saved,1399240);
  forward_refused(check,1,"FW_AIR:");
  saved[361+1270+2*276] ^= 1;
  binary_file(dst,saved,1399239);
  forward_refused(check,1,"FW_SIZE:");
  binary_file(dst,saved,1399241);
  forward_refused(check,1,"FW_SIZE:");
  need(!unlink(dst),"remove proof");
  forward_refused(check,2,"IO:");
  prove[4] = "0513";
  no_artifact(prove,"FW_INPUT:");
  prove[4] = "514";
  no_artifact(prove,"FW_INPUT:");
  prove[4] = "513";
  forward_inserted(c,hex);
  prove[4] = "257";
  input[4] = "257";
  need(!run(input) && !*err && output_size == 193,"S12 empty commitment");
  memcpy(hex,out,192);
  check[5] = "";
  need(!run(prove) && !*err && !output_size,"S12 empty row proof");
  verify(!run(check) && !strcmp(out,"ok\n") && !*err,file,check[1],"empty output");
  need(!unlink(dst),"remove empty proof");
  prove[2] = "test/forward/wrong-output.lang";
  prove[3] = "t";
  no_artifact(prove,"K_ENDPOINT:");
  prove[2] = file;
  prove[3] = "snapshot";
  binary_file(c,sentinel,sizeof sentinel);
  no_artifact(prove,"W_SIZE:");
  forward_refused(check,1,"W_SIZE:");
  need(!unlink(src) && !unlink(c),"remove target");
  printf("S12 CLI %u commands, %u failures\n",cases-start,failures-bad);
}

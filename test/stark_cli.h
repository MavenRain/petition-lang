/* Use only the public commands. Pin the expected statement separately. */
static void stark_cli(void) {
  char *file = "examples/lookup.lang";
  char c[128], hex[193], saved[28169];
  char *weights[] = {CLI,"weights",file,"snapshot","-o",src,NULL};
  char *cert[] = {CLI,"certificate",file,"snapshot",src,"-o",c,NULL};
  char *input[] = {CLI,"trace-commit",file,"snapshot","513",NULL};
  char *prove[] = {CLI,"prove-trace",file,"snapshot","513",src,c,"-o",dst,NULL};
  char *check[] = {CLI,"verify-trace",file,"snapshot",hex,"00ff",src,c,dst,NULL};
  char *reader[] = {"build/stark-reader",src,c,hex,dst,NULL};
  char *laws[] = {"test/stark/laws.lang","test/stark/transport.lang","test/stark/last.lang"};
  unsigned i, start = cases, bad = failures;
  snprintf(c,sizeof c,"%s/trace.ptc",tmp);
  for (i = 0; i < 3; i++) {
    char *args[] = {CLI,"check",laws[i],NULL};
    verify(!run(args) && !strcmp(out,"ok\n") && !*err,laws[i],"check","indexed path");
  }
  refused("test/stark/wrong-address.lang","K_TYPE");
  refused("test/stark/wrong-output.lang","K_ENDPOINT");
  refused("test/stark/early-stop.lang","K_ENDPOINT");
  need(!run(weights) && !output_size && !*err,"S9 PTW");
  need(!run(cert) && !output_size && !*err,"S9 PTC");
  need(!run(input) && !*err && output_size == 193 && out[192] == '\n' &&
       strspn(out,"0123456789abcdef") == 192,"S9 commitment");
  memcpy(hex,out,192);
  hex[192] = 0;
  need(!run(prove) && !*err && !output_size,"S9 new proof");
  need(read_all(fopen(dst,"rb"),buf) == 28168,"S9 size");
  memcpy(saved,buf,sizeof saved);
  verify(!run(check) && !strcmp(out,"ok\n") && !*err,file,check[1],"checked");
  verify(!run(reader) && !*err && strstr(out,"S9 separate verifier"),file,"reader","independent link");
  verify(run(prove) == 2 && !output_size && strstr(err,"IO:") &&
         read_all(fopen(dst,"rb"),buf) == 28168 && !memcmp(buf,saved,28168),
         file,prove[1],"no replacement");
  prove[7] = NULL;
  verify(!run(prove) && !*err && output_size == 28168 && !memcmp(saved,out,28168),
         file,prove[1],"repeatable binary stdout");
  prove[7] = "-o";
  check[2] = "test/weights/laws.lang";
  check[3] = "romTable";
  verify(!run(check) && !strcmp(out,"ok\n") && !*err,file,check[1],"same resolved entry");
  check[2] = file;
  check[3] = "snapshot";
  hex[0] = 'G';
  verify(run(check) == 1 && !output_size && strstr(err,"SP_INPUT:"),file,check[1],"canonical input");
  need(!run(input) && output_size == 193,"restore commitment");
  hex[0] = out[0];
  check[5] = "00FF";
  verify(run(check) == 1 && !output_size && strstr(err,"SP_OUTPUT:"),file,check[1],"canonical output");
  check[5] = "0000";
  verify(run(check) == 1 && !output_size && strstr(err,"SP_OUTPUT:"),file,check[1],"wrong output");
  check[5] = "00ff";
  saved[370] ^= 1;
  binary_file(dst,saved,28168);
  verify(run(check) == 1 && !output_size && strstr(err,"SP_AIR:"),file,check[1],"bad feedback");
  saved[370] ^= 1;
  binary_file(dst,saved,28167);
  verify(run(check) == 1 && !output_size && strstr(err,"SP_SIZE:"),file,check[1],"short");
  binary_file(dst,saved,28169);
  verify(run(check) == 1 && !output_size && strstr(err,"SP_SIZE:"),file,check[1],"trailing byte");
  need(!unlink(dst),"remove test proof");
  verify(run(check) == 2 && !output_size && strstr(err,"IO:"),file,check[1],"missing proof");
  prove[4] = "0513";
  no_artifact(prove,"SP_INPUT:");
  prove[4] = "257";
  input[4] = "257";
  need(!run(input) && output_size == 193,"empty input digest");
  memcpy(hex,out,192);
  check[5] = "";
  need(!run(prove) && !*err && !output_size,"empty row proof");
  verify(!run(check) && !strcmp(out,"ok\n") && !*err,file,check[1],"empty output");
  need(!unlink(dst),"remove empty row proof");
  prove[2] = "test/stark/wrong-output.lang";
  prove[3] = "t";
  no_artifact(prove,"K_ENDPOINT:");
  prove[2] = file;
  prove[3] = "snapshot";
  binary_file(c,sentinel,sizeof sentinel);
  no_artifact(prove,"W_SIZE:");
  verify(run(check) == 1 && !output_size && strstr(err,"W_SIZE:"),file,check[1],"check PTC first");
  need(!unlink(src) && !unlink(c),"remove target pair");
  printf("S9 CLI %u commands, %u failures\n",cases-start,failures-bad);
}

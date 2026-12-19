/* This executable has the verifier and the S7 reader. It has no prover,
   weight compiler, source checker, database or store record codec. */
#include "stark.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void need(int ok, const char *reason) {
  if (!ok) {
    fprintf(stderr,"S9 reader: %s\n",reason);
    exit(1);
  }
}
#include "weight_reader.h"

static void get_file(const char *path, void *out, size_t n) {
  FILE *f = fopen(path,"rb");
  need(f && fread(out,1,n,f) == n && fgetc(f) == EOF && !ferror(f) && !fclose(f),path);
}

int main(int argc, char **argv) {
  static const uint8_t frame[] =
    "PIT1/1/1|https://github.com/acme/shop/issues|030401010002010200ffffff04007f80ff";
  Repository repo = {4,4,{'a','c','m','e'},{'s','h','o','p'}};
  LookupTable table;
  LookupBudget bounds = {1,5,5,TRACE_LIMIT};
  StarkTarget target;
  StarkClaim claim = {0};
  uint8_t weights[5559], certificate[236], proof[28168];
  need(argc == 5,"expect PTW PTC commitment proof");
  get_file(argv[1],weights,sizeof weights);
  get_file(argv[2],certificate,sizeof certificate);
  get_file(argv[4],proof,sizeof proof);
  need(strlen(argv[3]) == 192 &&
       lookup_hex((const uint8_t *)argv[3],192,claim.input.bytes,96),"input");
  claim.output.length = 2;
  claim.output.bytes[1] = 255;
  reader_only((const char *)weights,(const char *)certificate);
  need(lookup_prepare(&table,&repo,3,4,frame,sizeof frame-1,bounds) == LK_OK,"table");
  target.program.table = &table;
  memcpy(target.program.key,weights+20,32); /* checked by reader_only */
  target.weights = weights;
  target.nw = sizeof weights;
  target.certificate = certificate;
  target.nc = sizeof certificate;
  need(stark_verify(&target,&claim,proof,sizeof proof) == SP_OK,"complete proof");
  proof[360+7+3] ^= 1;
  need(stark_verify(&target,&claim,proof,sizeof proof) == SP_AIR,"feedback refusal");
  puts("S9 separate verifier checked the proof and refused changed feedback");
  return 0;
}

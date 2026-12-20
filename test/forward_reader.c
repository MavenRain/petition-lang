/* Link only readers, field operations and the forward verifier. */
#include "forward.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void need(int ok, const char *what) {
  if (!ok) {
    fprintf(stderr,"S12 reader failed at %s\n",what);
    exit(1);
  }
}
#include "weight_reader.h"

static void read_exact(const char *name, void *p, size_t size) {
  FILE *f = fopen(name,"rb");
  need(f && fread(p,1,size,f) == size && fgetc(f) == EOF && !ferror(f) && !fclose(f),name);
}

int main(int argc, char **argv) {
  static ForwardProof proof;
  static const uint8_t frame[] =
    "PIT1/1/1|https://github.com/acme/shop/issues|030401010002010200ffffff04007f80ff";
  Repository repo = {4,4,{'a','c','m','e'},{'s','h','o','p'}};
  LookupTable table;
  LookupBudget bounds = {1,5,5,TRACE_LIMIT};
  ForwardTarget target = {0};
  StarkTarget *t = &target.as.packed;
  StarkClaim expected = {0};
  uint8_t w[5559], c[236];
  need(argc == 5,"PTW PTC commitment PTF");
  read_exact(argv[1],w,sizeof w);
  read_exact(argv[2],c,sizeof c);
  read_exact(argv[4],proof.bytes,sizeof proof.bytes);
  need(strlen(argv[3]) == 192 &&
       lookup_hex((const uint8_t *)argv[3],192,expected.input.bytes,96),"commitment");
  expected.output.length = 2;
  expected.output.bytes[1] = 255;
  reader_only((const char *)w,(const char *)c);
  need(lookup_prepare(&table,&repo,3,4,frame,sizeof frame-1,bounds) == LK_OK,"prepare");
  target.kind = FORWARD_PACKED;
  t->program.table = &table;
  memcpy(t->program.key,w+20,32); /* reader_only checked this key. */
  t->weights = w;
  t->nw = sizeof w;
  t->certificate = c;
  t->nc = sizeof c;
  need(forward_verify(&target,&expected,proof.bytes,sizeof proof.bytes) == FW_OK,"proof");
  proof.bytes[360+1270+2*350+1] ^= 1;
  need(forward_verify(&target,&expected,proof.bytes,sizeof proof.bytes) == FW_AIR,"RMS");
  puts("S12 separate verifier checked PTF1 and refused a changed divisor");
  return 0;
}

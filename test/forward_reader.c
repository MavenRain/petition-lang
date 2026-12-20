/* Link only readers, field operations and the selected verifier. */
#include "zk.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void need(int ok, const char *what) {
  if (!ok) {
    fprintf(stderr,"execution reader failed at %s\n",what);
    exit(1);
  }
}
#include "weight_reader.h"

static void read_exact(const char *name, void *p, size_t size) {
  FILE *f = fopen(name,"rb");
  need(f && fread(p,1,size,f) == size && fgetc(f) == EOF && !ferror(f) && !fclose(f),name);
}

int main(int argc, char **argv) {
#ifdef PETITION_ZK_READER
  static uint8_t proof[ZK3_COMMITTED_PROOF_SIZE];
  ZkClaim expected = {0};
  uint8_t spent[8], zero[8] = {0};
#else
  static ForwardProof proof;
  StarkClaim expected = {0};
#endif
  static const uint8_t frame[] =
    "PIT1/1/1|https://github.com/acme/shop/issues|030401010002010200ffffff04007f80ff";
  Repository repo = {4,4,{'a','c','m','e'},{'s','h','o','p'}};
  LookupTable table;
  LookupBudget bounds = {1,5,5,TRACE_LIMIT};
  ForwardTarget target = {0};
  StarkTarget *t = &target.as.packed;
  uint8_t w[5559], c[236];
#ifdef PETITION_ZK_READER
  int ptz3 = argc > 5 && !strcmp(argv[5],"--ptz3");
  int mode = 5+ptz3;
  need(argc == mode || argc == mode+2,"PTW PTC input proof [--ptz3] [mode claim]");
#else
  need(argc == 5,"PTW PTC commitment proof");
#endif
  read_exact(argv[1],w,sizeof w);
  read_exact(argv[2],c,sizeof c);
  need(strlen(argv[3]) == 192 &&
       lookup_hex((const uint8_t *)argv[3],192,expected.input.bytes,96),"commitment");
  reader_only((const char *)w,(const char *)c);
  need(lookup_prepare(&table,&repo,3,4,frame,sizeof frame-1,bounds) == LK_OK,"prepare");
  target.kind = FORWARD_PACKED;
  t->program.table = &table;
  memcpy(t->program.key,w+20,32); /* reader_only checked this key. */
  t->weights = w;
  t->nw = sizeof w;
  t->certificate = c;
  t->nc = sizeof c;
#ifdef PETITION_ZK_READER
  if (argc == mode) {
    size_t n = ptz3 ? ZK3_PROOF_SIZE : ZK_PROOF_SIZE;
    expected.output.length = 2;
    expected.output.bytes[1] = 255;
    read_exact(argv[4],proof,n);
    need((ptz3 ? zk3_verify : zk_verify)(&target,&expected,proof,n) == ZK_OK,"proof");
    proof[n-1] ^= 1;
    need((ptz3 ? zk3_verify : zk_verify)(&target,&expected,proof,n) == ZK_ROOT,"path");
  } else if (!strcmp(argv[mode],"--committed")) {
    ZkCommittedClaim hidden;
    size_t n = ptz3 ? ZK3_COMMITTED_PROOF_SIZE : ZK_COMMITTED_PROOF_SIZE;
    hidden.input = expected.input;
    need(strlen(argv[mode+1]) == 192 &&
         lookup_hex((const uint8_t *)argv[mode+1],192,hidden.output.bytes,96),"result commitment");
    read_exact(argv[4],proof,n);
    need((ptz3 ? zk3_verify_committed : zk_verify_committed)(&target,&hidden,proof,n) == ZK_OK,
         "committed");
    proof[n-1] ^= 1;
    need((ptz3 ? zk3_verify_committed : zk_verify_committed)(&target,&hidden,proof,n) == ZK_ROOT,
         "committed path");
  } else if (!ptz3 && !strcmp(argv[5],"--open")) {
    ZkOutputCommitment out_id;
    ZkOutputOpening out_open;
    LookupOutput revealed;
    need(strlen(argv[6]) == 192 &&
         lookup_hex((const uint8_t *)argv[6],192,out_id.bytes,96),"result commitment");
    read_exact(argv[4],out_open.bytes,sizeof out_open.bytes);
    need(zk_open_output(&t->program,&out_id,&out_open,&revealed) == ZK_OK &&
         revealed.length == 2 && revealed.bytes[0] == 0 && revealed.bytes[1] == 255,"open");
    out_open.bytes[127] ^= 1;
    need(zk_open_output(&t->program,&out_id,&out_open,&revealed) == ZK_OPENING,"open tamper");
    zk_forget(&out_open,sizeof out_open);
    zk_forget(&revealed,sizeof revealed);
  } else {
    ZkPredicateClaim limited;
    size_t n = ptz3 ? ZK3_PREDICATE_PROOF_SIZE : ZK_PREDICATE_PROOF_SIZE;
    limited.input = expected.input;
    need(!strcmp(argv[mode],"--predicate") &&
         zk_parse_predicate(argv[mode+1],&limited.predicate) == ZK_OK,"predicate");
    read_exact(argv[4],proof,n);
    need((ptz3 ? zk3_verify_predicate : zk_verify_predicate)(&target,&limited,proof,n) == ZK_OK,
         "predicate");
    proof[n-1] ^= 1;
    need((ptz3 ? zk3_verify_predicate : zk_verify_predicate)(&target,&limited,proof,n) == ZK_ROOT,
         "predicate path");
  }
  /* The verifier link owns zk_forget. It needs no prover file. */
  memset(spent,0xa5,sizeof spent);
  zk_forget(spent,sizeof spent);
  need(!memcmp(spent,zero,sizeof spent),"forget");
  puts(ptz3 ? "separate verifier checked PTZ3 and refused a changed path" :
       argc == 5 ? "S13 separate verifier checked PTZ1 and refused a changed path" :
                   "S13 separate verifier checked PTZ2 and refused a changed path");
#else
  expected.output.length = 2;
  expected.output.bytes[1] = 255;
  read_exact(argv[4],proof.bytes,sizeof proof.bytes);
  need(forward_verify(&target,&expected,proof.bytes,sizeof proof.bytes) == FW_OK,"proof");
  proof.bytes[360+1270+2*350+1] ^= 1;
  need(forward_verify(&target,&expected,proof.bytes,sizeof proof.bytes) == FW_AIR,"RMS");
  puts("S12 separate verifier checked PTF1 and refused a changed divisor");
#endif
  return 0;
}

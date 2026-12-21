/* PTZ1 and PTZ2. The verifier only gets the checked target and public claim. */
#include "zk_internal.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static LookupTable table;
static RomWeights weights;
static RomCertificate cert;
static ForwardTarget target;
static ZkProof proof, again, stale;

/* A refused proof must leave no earlier proof bytes in the buffer. */
static int blank(const uint8_t *p, size_t n) {
  size_t i;
  for (i = 0; i < n; i++) if (p[i]) return 0;
  return 1;
}
static ZkOpening opening, other;
static ZkClaim claim;
static unsigned checks;

static void must(int ok, int line, const char *what) {
  if (!ok) {
    fprintf(stderr,"S13 test line %d, %s\n",line,what);
    exit(1);
  }
  checks++;
}
#define MUST(x) must((x),__LINE__,#x)

static void setup(void) {
  static const uint8_t wire[] =
    "PIT1/1/1|https://github.com/a/x/issues|0402"
    "01010200ff" "ffff0200ff" "020100" "01020100";
  Repository repo = {1,1,{'a'},{'x'}};
  LookupBudget limits = {1,64,64,557};
  StarkTarget *pair = &target.as.packed;
  MUST(lookup_prepare(&table,&repo,4,2,wire,sizeof wire-1,limits) == LK_OK);
  target.kind = FORWARD_PACKED;
  pair->program.table = &table;
  MUST(rom_compile(&pair->program,&weights,&cert) == ROM_OK);
  pair->weights = weights.bytes;
  pair->nw = weights.size;
  pair->certificate = cert.bytes;
  pair->nc = cert.size;
}

static ZkError check(void) {
  return zk_verify(&target,&claim,proof.bytes,sizeof proof.bytes);
}

static int contains(const uint8_t *data, size_t size, const uint8_t *needle, size_t n) {
  size_t i;
  for (i = 0; i+n <= size; i++)
    if (data[i] == needle[0] && !memcmp(data+i,needle,n)) return 1;
  return 0;
}

static void private_run(void) {
  const RomProgram *p = &target.as.packed.program;
  ZkCommitment fresh;
  StarkDigest public_input;
  memset(&opening,0x5a,sizeof opening);
  memset(&claim.input,0x5a,sizeof claim.input);
  MUST(zk_commit(NULL,257,&opening,&claim.input) == ZK_TARGET);
  MUST(blank(opening.bytes,sizeof opening.bytes) && blank(claim.input.bytes,sizeof claim.input.bytes));
  memset(&opening,0x5a,sizeof opening);
  memset(&claim.input,0x5a,sizeof claim.input);
  MUST(zk_commit(p,256,&opening,&claim.input) == ZK_INPUT);
  MUST(blank(opening.bytes,sizeof opening.bytes) && blank(claim.input.bytes,sizeof claim.input.bytes));
  MUST(zk_commit(p,257,&opening,&claim.input) == ZK_OK);
  MUST(zk_commit(p,257,&other,&fresh) == ZK_OK);
  MUST(memcmp(fresh.bytes,claim.input.bytes,STARK_DIGEST) != 0);
  MUST(stark_input(p,257,&public_input) == SP_OK);
  claim.output = table.records[0].payload;
  MUST(zk_prove(&target,&opening,&proof) == ZK_OK);
  MUST(!memcmp(proof.bytes,"PTZ\1",4));
  MUST(check() == ZK_OK);
  MUST(!contains(proof.bytes,sizeof proof.bytes,opening.bytes+2,sizeof opening.bytes-2));
  MUST(!contains(proof.bytes,sizeof proof.bytes,public_input.bytes,sizeof public_input.bytes));
  MUST(zk_prove(&target,&opening,&again) == ZK_OK);
  MUST(memcmp(again.bytes,proof.bytes,sizeof proof.bytes) != 0);
  MUST(!memcmp(again.bytes,proof.bytes,Z_ROOTS));
  MUST(memcmp(again.bytes+Z_ROOTS,proof.bytes+Z_ROOTS,STARK_DIGEST) != 0);
  MUST(memcmp(again.bytes+Z_REPLY,proof.bytes+Z_REPLY,8*Z_K) != 0);
  MUST(memcmp(again.bytes+Z_REPLY+8*Z_K,proof.bytes+Z_REPLY+8*Z_K,12*Z_K) != 0);
  MUST(zk_verify(&target,&claim,again.bytes,sizeof again.bytes) == ZK_OK);
  MUST(zk_commit(p,65535,&other,&fresh) == ZK_OK);
  MUST(zk_prove(&target,&other,&again) == ZK_OK);
  MUST(zk_verify(&target,&claim,again.bytes,sizeof again.bytes) == ZK_HEADER);
  claim.input = fresh;
  MUST(zk_verify(&target,&claim,again.bytes,sizeof again.bytes) == ZK_OK);
  proof = again;
  stale = again;
  MUST(zk_prove(&target,0,&stale) == ZK_INPUT);
  MUST(blank(stale.bytes,sizeof stale.bytes));
}

static void refuse(void) {
  static const unsigned offsets[] = {
    0,3,4,5,6,7,8,104,200,296,297,359,Z_ROOTS,Z_REPLY-1,
    Z_REPLY,Z_REPLY+8*Z_K,Z_OPEN-1,Z_OPEN,Z_OPEN+Z_SALT,Z_OPEN+Z_LEAF_SIZE
  };
  unsigned i;
  for (i = 0; i < sizeof offsets/sizeof *offsets; i++) {
    unsigned at = offsets[i];
    proof.bytes[at] ^= 1;
    MUST(check() != ZK_OK);
    proof.bytes[at] ^= 1;
  }
  i = Z_OPEN+Z_SALT+4*Z_SELECT;
  z_store(proof.bytes+i,Z_P);
  MUST(check() == ZK_FIELD);
  memcpy(proof.bytes+i,again.bytes+i,4);
  MUST(zk_verify(NULL,&claim,proof.bytes,sizeof proof.bytes) == ZK_TARGET);
  MUST(zk_verify(&target,NULL,proof.bytes,sizeof proof.bytes) == ZK_INPUT);
  MUST(zk_verify(&target,&claim,proof.bytes,sizeof proof.bytes-1) == ZK_SIZE);
  MUST(zk_verify(&target,&claim,proof.bytes,sizeof proof.bytes+1) == ZK_SIZE);
  MUST(zk_verify(&target,&claim,NULL,sizeof proof.bytes) == ZK_SIZE);
  MUST(zk_verify(&target,NULL,NULL,0) == ZK_SIZE);
  claim.output.bytes[1] ^= 1;
  MUST(check() != ZK_OK);
  claim.output.bytes[1] ^= 1;
  claim.output.length = 1;
  MUST(check() == ZK_HEADER);
  claim.output.length = 2;
  cert.bytes[cert.size-1] ^= 1;
  MUST(check() == ZK_TARGET);
  cert.bytes[cert.size-1] ^= 1;
  weights.bytes[weights.size-1] ^= 1;
  MUST(check() == ZK_TARGET);
  weights.bytes[weights.size-1] ^= 1;
  proof.bytes[sizeof proof.bytes-1] ^= 1;
  MUST(check() == ZK_ROOT);
  proof.bytes[sizeof proof.bytes-1] ^= 1;
  MUST(check() == ZK_OK);
  /* Internal PTZ1-3 helpers must refuse Z_PTZ4 and unknown suites. */
  {
    ZClaim bad;
    ZStatement s;
    StarkTarget pair;
    LookupAddress addr;
    ZkOutputOpening out_open;
    uint8_t mark[STARK_DIGEST];
    memset(&bad,0,sizeof bad);
    bad.mode = Z_PUBLIC;
    bad.suite = Z_PTZ4;
    bad.input = claim.input;
    bad.as.output = claim.output;
    MUST(z_target(&pair,&target) == ZK_OK);
    MUST(z_statement_checked(&s,&pair,&target,&bad) == ZK_HEADER);
    MUST(z_statement(&s,&target,&bad) == ZK_HEADER);
    MUST(z_claim(&s,&target,&opening,&addr,&bad,NULL) == ZK_HEADER);
    MUST(z_verify(&target,&bad,proof.bytes,sizeof proof.bytes) == ZK_HEADER);
    MUST(z_verify(&target,&bad,proof.bytes,0) == ZK_HEADER);
    MUST(z_verify(&target,NULL,proof.bytes,sizeof proof.bytes) == ZK_INPUT);
    bad.suite = (ZSuite)99;
    MUST(z_statement_checked(&s,&pair,&target,&bad) == ZK_HEADER);
    MUST(z_statement(&s,&target,&bad) == ZK_HEADER);
    MUST(z_claim(&s,&target,&opening,&addr,&bad,NULL) == ZK_HEADER);
    MUST(z_verify(&target,&bad,proof.bytes,sizeof proof.bytes) == ZK_HEADER);
    memset(&bad,0,sizeof bad);
    bad.mode = Z_COMMITTED;
    bad.suite = Z_PTZ4;
    memset(mark,0x5a,sizeof mark);
    memcpy(bad.input.bytes,mark,sizeof mark);
    memcpy(bad.as.commitment.bytes,mark,sizeof mark);
    memset(&out_open,0x5a,sizeof out_open);
    memset(&addr,0x5a,sizeof addr);
    MUST(z_claim(&s,&target,&opening,&addr,&bad,&out_open) == ZK_HEADER);
    MUST(blank(out_open.bytes,sizeof out_open.bytes));
    MUST(blank((const uint8_t *)&addr,sizeof addr));
    MUST(!memcmp(bad.input.bytes,mark,sizeof mark));
    MUST(!memcmp(bad.as.commitment.bytes,mark,sizeof mark));
  }
}

#include "zk_relations.h"
#include "zk_disclosure.h"
#include "zk3.h"

static void bounds(void) {
  char frame[LOOKUP_FRAME+1];
  Repository repo = {1,1,{'a'},{'x'}};
  LookupBudget limits = {1,64,64,557};
  StarkTarget *pair = &target.as.packed;
  unsigned i, j;
  size_t n = (size_t)snprintf(frame,sizeof frame,
                             "PIT1/1/1|https://github.com/a/x/issues|203f");
  for (i = 0; i < 32; i++) {
    unsigned token = i == 31 ? 65535 : 513+i;
    n += (size_t)snprintf(frame+n,sizeof frame-n,"%04x%02x",token,i ? 63 : 0);
    for (j = 0; i && j < 63; j++)
      n += (size_t)snprintf(frame+n,sizeof frame-n,"%02x",(j+5*i)%256);
  }
  MUST(n <= LOOKUP_FRAME);
  MUST(lookup_prepare(&table,&repo,32,63,(const uint8_t *)frame,n,limits) == LK_OK);
  MUST(rom_compile(&pair->program,&weights,&cert) == ROM_OK);
  pair->nw = weights.size;
  pair->nc = cert.size;
  for (i = 0; i < 32; i += 31) {
    claim.output = table.records[i].payload;
    MUST(claim.output.length == (i ? 63 : 0));
    MUST(zk_commit(&pair->program,table.records[i].token,&opening,&claim.input) == ZK_OK);
    MUST(zk_prove(&target,&opening,&proof) == ZK_OK);
    MUST(check() == ZK_OK);
    result_case(&pair->program,&claim.output);
    ptz3_bounds(&pair->program);
    claim.output = table.records[31-i].payload;
    MUST(check() == ZK_HEADER);
  }
}

int main(void) {
  setup();
  private_run();
  refuse();
  ptz3();
  equations();
  masking();
  disclosures();
  bounds();
  printf("PTZ1, PTZ2 and PTZ3 private execution: %u checks\n",checks);
  return 0;
}

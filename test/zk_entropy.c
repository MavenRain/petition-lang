/* Link without zk_random.c. Force failures at each kind of draw. */
#include "zk_internal.h"
#include <stdio.h>

static size_t fail_size;
static ZkProof proof;
static ZkCommittedProof hidden;
static ZkPredicateProof limited;

int z_entropy(void *data, size_t size) {
  memset(data,42,size);
  return size != fail_size;
}

static int blank(const uint8_t *p, size_t n) {
  while (n) if (p[--n]) return 0;
  return 1;
}

int main(void) {
  static const uint8_t wire[] = "PIT1/1/1|https://github.com/a/x/issues|0100010100";
  Repository repo = {1,1,{'a'},{'x'}};
  LookupBudget limits = {1,64,64,557};
  LookupTable table;
  RomWeights weights;
  RomCertificate cert;
  ForwardTarget target = {0};
  StarkTarget *pair = &target.as.packed;
  ZkOpening secret;
  ZkCommitment digest;
  ZkOutputOpening opening;
  ZkOutputCommitment result;
  ZkPredicate predicate;
  if (lookup_prepare(&table,&repo,1,0,wire,sizeof wire-1,limits) != LK_OK) return 1;
  pair->program.table = &table;
  if (rom_compile(&pair->program,&weights,&cert) != ROM_OK) return 1;
  pair->weights = weights.bytes;
  pair->nw = weights.size;
  pair->certificate = cert.bytes;
  pair->nc = cert.size;
  fail_size = 64;
  memset(&secret,0x5a,sizeof secret);
  memset(&digest,0x5a,sizeof digest);
  if (zk_commit(&pair->program,257,&secret,&digest) != ZK_RANDOM ||
      !blank(secret.bytes,sizeof secret.bytes) || !blank(digest.bytes,sizeof digest.bytes)) return 1;
  fail_size = 4096*sizeof(Zp);
  if (zk_commit(&pair->program,257,&secret,&digest) != ZK_OK) return 1;
  memset(&proof,1,sizeof proof);
  if (zk_prove(&target,&secret,&proof) != ZK_RANDOM ||
      !blank(proof.bytes,sizeof proof.bytes)) return 1;
  fail_size = Z_N*Z_SALT;
  memset(&proof,1,sizeof proof);
  if (zk_prove(&target,&secret,&proof) != ZK_RANDOM ||
      !blank(proof.bytes,sizeof proof.bytes)) return 1;
  fail_size = 64;
  cert.bytes[cert.size-1] ^= 1;
  memset(&opening,1,sizeof opening);
  memset(&result,1,sizeof result);
  memset(&hidden,1,sizeof hidden);
  if (zk_prove_committed(&target,&secret,&opening,&result,&hidden) != ZK_TARGET ||
      !blank(opening.bytes,sizeof opening.bytes) || !blank(result.bytes,sizeof result.bytes) ||
      !blank(hidden.bytes,sizeof hidden.bytes)) return 1;
  cert.bytes[cert.size-1] ^= 1;
  memset(&opening,1,sizeof opening);
  memset(&result,1,sizeof result);
  memset(&hidden,1,sizeof hidden);
  if (zk_prove_committed(&target,&secret,&opening,&result,&hidden) != ZK_RANDOM ||
      !blank(opening.bytes,sizeof opening.bytes) || !blank(result.bytes,sizeof result.bytes) ||
      !blank(hidden.bytes,sizeof hidden.bytes)) return 1;
  fail_size = 4096*sizeof(Zp);
  memset(&opening,1,sizeof opening);
  memset(&result,1,sizeof result);
  memset(&hidden,1,sizeof hidden);
  if (zk_prove_committed(&target,&secret,&opening,&result,&hidden) != ZK_RANDOM ||
      !blank(opening.bytes,sizeof opening.bytes) || !blank(result.bytes,sizeof result.bytes) ||
      !blank(hidden.bytes,sizeof hidden.bytes)) return 1;
  fail_size = Z_N*Z_SALT;
  memset(&opening,1,sizeof opening);
  memset(&result,1,sizeof result);
  memset(&hidden,1,sizeof hidden);
  if (zk_prove_committed(&target,&secret,&opening,&result,&hidden) != ZK_RANDOM ||
      !blank(opening.bytes,sizeof opening.bytes) || !blank(result.bytes,sizeof result.bytes) ||
      !blank(hidden.bytes,sizeof hidden.bytes)) return 1;
  fail_size = 4096*sizeof(Zp);
  memset(&limited,1,sizeof limited);
  if (zk_parse_predicate("empty",&predicate) != ZK_OK ||
      zk_prove_predicate(&target,&secret,&predicate,&limited) != ZK_RANDOM ||
      !blank(limited.bytes,sizeof limited.bytes)) return 1;
  fail_size = Z_N*Z_SALT;
  memset(&limited,1,sizeof limited);
  if (zk_prove_predicate(&target,&secret,&predicate,&limited) != ZK_RANDOM ||
      !blank(limited.bytes,sizeof limited.bytes)) return 1;
  puts("S13 refused entropy failures for both nonces, field masks and leaf salts");
  return 0;
}

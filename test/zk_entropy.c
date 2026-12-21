/* Link without zk_random.c. Force failures at each kind of draw. */
#define _DARWIN_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#include "zk4_internal.h"
#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <unistd.h>

static size_t fail_size;
static size_t exhaust_size;
static uint8_t exhaust_byte = 255;
static unsigned fail_on;
static unsigned exhaust_after;
static unsigned rejected_pools;
static ZkProof proof;
static ZkCommittedProof hidden;
static ZkPredicateProof limited;
static Zk3Proof plain3;
static Zk3PredicateProof limited3;
static Zk3CommittedProof joint;

int z_entropy(void *data, size_t size) {
  if (exhaust_size && size == exhaust_size) {
    memset(data,exhaust_byte,size);
    return 1;
  }
  if (!fail_size && size == 4096*sizeof(Zp)) {
    if (exhaust_after) exhaust_after--;
    else {
      memset(data,255,size);
      return ++rejected_pools <= 512;
    }
  }
  if (size == fail_size && (!fail_on || !--fail_on)) {
    memset(data,42,size/2);
    return 0;
  }
  memset(data,42,size);
  return 1;
}

static int blank(const uint8_t *p, size_t n) {
  while (n) if (p[--n]) return 0;
  return 1;
}

#include "zk4_entropy.h"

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
  static const size_t failures[] = {64,4096*sizeof(Zp),Z_N*Z3_SALT,0};
  unsigned i;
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
  fail_size = Z_N*Z3_SALT;
  if (zk_prove_committed(&target,&secret,&opening,&result,&hidden) != ZK_OK) return 1;
  /* Zero requests an exhausted tape of rejected field words. */
  fail_size = 64;
  cert.bytes[cert.size-1] ^= 1;
  memset(&opening,1,sizeof opening);
  memset(&result,1,sizeof result);
  memset(&joint,1,sizeof joint);
  if (zk3_prove_committed(&target,&secret,&opening,&result,&joint) != ZK_TARGET ||
      !blank(opening.bytes,sizeof opening.bytes) || !blank(result.bytes,sizeof result.bytes) ||
      !blank(joint.bytes,sizeof joint.bytes)) return 1;
  cert.bytes[cert.size-1] ^= 1;
  for (i = 0; i < sizeof failures/sizeof *failures; i++) {
    fail_size = failures[i];
    if (!fail_size) rejected_pools = 0;
    memset(&joint,1,sizeof joint);
    memset(&opening,1,sizeof opening);
    memset(&result,1,sizeof result);
    if (zk3_prove_committed(&target,&secret,&opening,&result,&joint) != ZK_RANDOM ||
        !blank(opening.bytes,sizeof opening.bytes) || !blank(result.bytes,sizeof result.bytes) ||
        !blank(joint.bytes,sizeof joint.bytes)) return 1;
    if (!fail_size && rejected_pools != 512) return 1;
  }
  for (i = 1; i < sizeof failures/sizeof *failures; i++) {
    fail_size = failures[i];
    if (!fail_size) rejected_pools = 0;
    memset(&plain3,1,sizeof plain3);
    if (zk3_prove(&target,&secret,&plain3) != ZK_RANDOM ||
        !blank(plain3.bytes,sizeof plain3.bytes)) return 1;
    if (!fail_size && rejected_pools != 512) return 1;
    if (!fail_size) rejected_pools = 0;
    memset(&limited3,1,sizeof limited3);
    if (zk3_prove_predicate(&target,&secret,&predicate,&limited3) != ZK_RANDOM ||
        !blank(limited3.bytes,sizeof limited3.bytes)) return 1;
    if (!fail_size && rejected_pools != 512) return 1;
  }
  puts("PTZ refused entropy failures for both nonces, field masks and leaf salts");
  if (!live_failures(&target)) return 1;
  puts("PTZ4 refused partial offers, seeds, masks and verifier challenges");
  return 0;
}

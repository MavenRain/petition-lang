/* The private verifier links without witness generation, randomness
   or either public prover. Authenticate the openings before the FFTs. */
#include "zk_internal.h"

typedef struct {
  ZDomain domain;
  ZChallenge challenge;
  unsigned index[Z_Q];
  ZPoint point[Z_Q];
  Zp values[Z_N], folded[2*Z_K];
} ZVerifier;

static ZkError authenticate(ZVerifier *v, const uint8_t *proof, const ZLayout *shape) {
  unsigned i;
  for (i = 0; i < Z_Q; i++) {
    const uint8_t *leaf = proof+shape->open+i*shape->path;
    const uint8_t *path = leaf+shape->leaf;
    unsigned j = v->index[i], pos;
    StarkDigest h;
    if (!z_read(v->point[i].v,leaf+Z_SALT,shape->cols)) return ZK_FIELD;
    z_leaf(&h,j,leaf,shape);
    for (pos = Z_BLOCK+j%Z_BLOCK; pos > 1; pos >>= 1) {
      StarkDigest sibling, parent;
      memcpy(sibling.bytes,path,STARK_DIGEST);
      path += STARK_DIGEST;
      if (pos&1) z_node(&parent,&sibling,&h);
      else z_node(&parent,&h,&sibling);
      h = parent;
    }
    if (memcmp(h.bytes,proof+shape->roots+i*STARK_DIGEST,STARK_DIGEST)) return ZK_ROOT;
  }
  return ZK_OK;
}

static ZkError verify_lane(ZVerifier *v, const uint8_t *reply, const StarkDigest *seed,
                           unsigned lane) {
  ZCoins coins;
  Zp beta[Z_LOG], *f = v->values;
  unsigned i;
  z_coins(&coins,seed,Z_FRI,lane);
  if (!z_sample(&coins,beta,Z_LOG)) return ZK_BUDGET;
  if (!z_read(f,reply,2*Z_K)) return ZK_FIELD;
  memcpy(v->folded,f,sizeof v->folded);
  if (!z_fold(&v->domain,v->folded,beta)) return ZK_FOLD;
  z_interpolate(&v->domain,f,2*Z_K);
  memset(f+2*Z_K,0,(Z_N-2*Z_K)*sizeof *f);
  z_evaluate(&v->domain,f,Z_N);
  for (i = 0; i < Z_Q; i++)
    if (z_blend(&v->challenge,v->point+i,lane) != f[v->index[i]]) return ZK_FOLD;

  if (!z_read(f,reply+8*Z_K,3*Z_K)) return ZK_FIELD;
  if (zp_add(zp_add(f[0],f[Z_K]),f[2*Z_K])) return ZK_SUM;
  memset(f+3*Z_K,0,(Z_N-3*Z_K)*sizeof *f);
  z_evaluate(&v->domain,f,Z_N);
  for (i = 0; i < Z_Q; i++) {
    unsigned j = v->index[i];
    if (z_residual(&v->challenge,v->point+i,j,lane) != f[j]) return ZK_AIR;
  }
  return ZK_OK;
}

ZkError z_verify(const ForwardTarget *target, const ZClaim *expected,
                 const uint8_t *proof, size_t size) {
  ZStatement s;
  ZVerifier *v;
  StarkDigest seed, response;
  unsigned lane;
  ZkError e;
  if (!proof || size != z_layout(expected->mode).size) return ZK_SIZE;
  e = z_statement(&s,target,expected);
  if (e != ZK_OK) return e;
  if (memcmp(proof,s.header,s.layout.roots)) return ZK_HEADER;
  v = malloc(sizeof *v);
  if (!v) return ZK_MEMORY;
  z_seed(&seed,proof,&s.layout);
  z_response(&response,&seed,proof,&s.layout);
  z_queries(v->index,&response);
  e = authenticate(v,proof,&s.layout);
  if (e == ZK_OK && !z_domain(&v->domain)) e = ZK_BUDGET;
  for (lane = 0; lane < Z_LANES && e == ZK_OK; lane++) {
    if (!z_challenge(&v->challenge,&v->domain,&s,&seed,lane)) e = ZK_BUDGET;
    else e = verify_lane(v,proof+s.layout.reply+lane*Z_STRIDE,&response,lane);
  }
  free(v);
  if (e != ZK_OK) zk_forget(&s,sizeof s);
  return e;
}

ZkError zk_verify(const ForwardTarget *target, const ZkClaim *expected,
                  const uint8_t *proof, size_t size) {
  ZClaim c;
  if (!proof || size != ZK_PROOF_SIZE) return ZK_SIZE;
  if (!expected) return ZK_INPUT;
  c.mode = Z_PUBLIC;
  c.input = expected->input;
  c.as.output = expected->output;
  return z_verify(target,&c,proof,size);
}

ZkError zk_verify_committed(const ForwardTarget *target, const ZkCommittedClaim *expected,
                            const uint8_t *proof, size_t size) {
  ZClaim c;
  if (!proof || size != ZK_COMMITTED_PROOF_SIZE) return ZK_SIZE;
  if (!expected) return ZK_INPUT;
  c.mode = Z_COMMITTED;
  c.input = expected->input;
  c.as.commitment = expected->output;
  return z_verify(target,&c,proof,size);
}

ZkError zk_verify_predicate(const ForwardTarget *target, const ZkPredicateClaim *expected,
                            const uint8_t *proof, size_t size) {
  ZClaim c;
  if (!proof || size != ZK_PREDICATE_PROOF_SIZE) return ZK_SIZE;
  if (!expected) return ZK_INPUT;
  c.mode = Z_PREDICATE;
  c.input = expected->input;
  c.as.predicate = expected->predicate;
  return z_verify(target,&c,proof,size);
}

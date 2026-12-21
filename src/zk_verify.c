/* The private verifier links without witness generation, randomness
   or either public prover. Authenticate the openings before the FFTs. */
#include "zk_work.h"
#include "zk4_internal.h"

static ZkError authenticate(ZVerifier *v, const uint8_t *proof, const ZLayout *shape) {
  unsigned i;
  for (i = 0; i < shape->queries; i++) {
    const uint8_t *leaf = proof+shape->open+i*shape->path;
    const uint8_t *path = leaf+shape->leaf;
    unsigned j = v->index[i], pos, tree = i/shape->picks;
    ZDigest h;
    if (!z_read(v->point[i].v,leaf+shape->salt,shape->cols)) return ZK_FIELD;
    z_leaf(&h,j,leaf,shape);
    for (pos = shape->block+j%shape->block; pos > 1; pos >>= 1) {
      ZDigest sibling, parent;
      memcpy(sibling.bytes,path,shape->digest);
      path += shape->digest;
      if (pos&1) z_node(&parent,&sibling,&h,shape);
      else z_node(&parent,&h,&sibling,shape);
      memcpy(h.bytes,parent.bytes,shape->digest);
    }
    if (memcmp(h.bytes,proof+shape->roots+tree*shape->digest,shape->digest)) return ZK_ROOT;
  }
  return ZK_OK;
}

static ZkError verify_lane(ZVerifier *v, const uint8_t *reply, const ZLayout *shape,
                           unsigned lane) {
  ZCoins coins;
  Zp beta[Z_LOG], *f = v->values;
  unsigned i;
  if (shape->suite == Z_PTZ4)
    z_stream(&coins,v->response.bytes+Z4_Q+lane*Z4_BETA,Z4_BETA);
  else if (shape->suite == Z_PTZ3)
    z_stream(&coins,v->response.bytes+Z3_INDICES+lane*Z3_BETA,Z3_BETA);
  else z_coins(&coins,&v->response.seed,Z_FRI,lane);
  if (!z_sample(&coins,beta,Z_LOG)) return ZK_BUDGET;
  if (!z_read(f,reply,2*Z_K)) return ZK_FIELD;
  memcpy(v->folded,f,sizeof v->folded);
  if (!z_fold(&v->domain,v->folded,beta)) return ZK_FOLD;
  z_interpolate(&v->domain,f,2*Z_K);
  /* The two later versions check the degree independently of FRI. */
  if (shape->suite != Z_LEGACY && !z_low_degree(f)) return ZK_FOLD;
  memset(f+2*Z_K,0,(Z_N-2*Z_K)*sizeof *f);
  z_evaluate(&v->domain,f,Z_N);
  for (i = 0; i < shape->queries; i++)
    if (z_blend(&v->challenge,v->point+i,lane) != f[v->index[i]]) return ZK_FOLD;

  if (!z_read(f,reply+8*Z_K,3*Z_K)) return ZK_FIELD;
  if (zp_add(zp_add(f[0],f[Z_K]),f[2*Z_K])) return ZK_SUM;
  memset(f+3*Z_K,0,(Z_N-3*Z_K)*sizeof *f);
  z_evaluate(&v->domain,f,Z_N);
  for (i = 0; i < shape->queries; i++) {
    unsigned j = v->index[i];
    if (z_residual(&v->challenge,v->point+i,j,lane) != f[j]) return ZK_AIR;
  }
  return ZK_OK;
}

ZkError z_check_replies(ZVerifier *v, const ZStatement *s, const uint8_t *replies) {
  unsigned lane;
  for (lane = 0; lane < s->layout.lanes; lane++) {
    ZkError e;
    if (!z_challenge(&v->challenge,&v->domain,s,&v->seed,lane)) return ZK_BUDGET;
    e = verify_lane(v,replies+lane*Z_STRIDE,&s->layout,lane);
    if (e != ZK_OK) return e;
  }
  return ZK_OK;
}

ZkError z_verify(const ForwardTarget *target, const ZClaim *expected,
                 const uint8_t *proof, size_t size) {
  ZStatement s;
  ZVerifier *v;
  ZkError e;
  if (!proof) return ZK_SIZE;
  if (!expected) return ZK_INPUT;
  if (expected->suite != Z_LEGACY && expected->suite != Z_PTZ3) return ZK_HEADER;
  if (size != z_layout(expected->mode,expected->suite).size) return ZK_SIZE;
  e = z_statement(&s,target,expected);
  if (e != ZK_OK) {
    zk_forget(&s,sizeof s);
    return e;
  }
  if (memcmp(proof,s.header,s.layout.roots)) {
    zk_forget(&s,sizeof s);
    return ZK_HEADER;
  }
  v = malloc(sizeof *v);
  if (!v) {
    zk_forget(&s,sizeof s);
    return ZK_MEMORY;
  }
  z_seed(&v->seed,proof,&s);
  z_response(&v->response,&v->seed,proof,&s.layout);
  e = z_queries(v->index,&v->response,&s.layout) ? authenticate(v,proof,&s.layout) : ZK_BUDGET;
  if (e == ZK_OK && !z_domain(&v->domain)) e = ZK_BUDGET;
  if (e == ZK_OK) e = z_check_replies(v,&s,proof+s.layout.reply);
  if (e != ZK_OK) {
    zk_forget(v,sizeof *v);
    zk_forget(&s,sizeof s);
  }
  free(v);
  return e;
}

static ZkError check_public(const ForwardTarget *target, const ZkClaim *expected,
                            const uint8_t *proof, size_t size, ZSuite suite) {
  ZClaim c;
  if (!proof || size != z_layout(Z_PUBLIC,suite).size) return ZK_SIZE;
  if (!expected) return ZK_INPUT;
  c.mode = Z_PUBLIC;
  c.suite = suite;
  c.input = expected->input;
  c.as.output = expected->output;
  return z_verify(target,&c,proof,size);
}

static ZkError check_committed(const ForwardTarget *target, const ZkCommittedClaim *expected,
                               const uint8_t *proof, size_t size, ZSuite suite) {
  ZClaim c;
  if (!proof || size != z_layout(Z_COMMITTED,suite).size) return ZK_SIZE;
  if (!expected) return ZK_INPUT;
  c.mode = Z_COMMITTED;
  c.suite = suite;
  c.input = expected->input;
  c.as.commitment = expected->output;
  return z_verify(target,&c,proof,size);
}

static ZkError check_predicate(const ForwardTarget *target, const ZkPredicateClaim *expected,
                               const uint8_t *proof, size_t size, ZSuite suite) {
  ZClaim c;
  if (!proof || size != z_layout(Z_PREDICATE,suite).size) return ZK_SIZE;
  if (!expected) return ZK_INPUT;
  c.mode = Z_PREDICATE;
  c.suite = suite;
  c.input = expected->input;
  c.as.predicate = expected->predicate;
  return z_verify(target,&c,proof,size);
}

ZkError zk_verify(const ForwardTarget *t, const ZkClaim *claim, const uint8_t *p, size_t n) {
  return check_public(t,claim,p,n,Z_LEGACY);
}

ZkError zk3_verify(const ForwardTarget *t, const ZkClaim *claim, const uint8_t *p, size_t n) {
  return check_public(t,claim,p,n,Z_PTZ3);
}

ZkError zk_verify_committed(const ForwardTarget *t, const ZkCommittedClaim *claim,
                            const uint8_t *p, size_t n) {
  return check_committed(t,claim,p,n,Z_LEGACY);
}

ZkError zk3_verify_committed(const ForwardTarget *t, const ZkCommittedClaim *claim,
                             const uint8_t *p, size_t n) {
  return check_committed(t,claim,p,n,Z_PTZ3);
}

ZkError zk_verify_predicate(const ForwardTarget *t, const ZkPredicateClaim *claim,
                            const uint8_t *p, size_t n) {
  return check_predicate(t,claim,p,n,Z_LEGACY);
}

ZkError zk3_verify_predicate(const ForwardTarget *t, const ZkPredicateClaim *claim,
                             const uint8_t *p, size_t n) {
  return check_predicate(t,claim,p,n,Z_PTZ3);
}

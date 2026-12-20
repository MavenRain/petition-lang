/* No plain row, nonce or unblinded polynomial is serialized. */
#include "zk_internal.h"

typedef struct {
  ZLayout shape;
  ZDomain domain;
  ZPoint point[Z_N];
  ZChallenge challenge;
  Zp v[Z_N], pool[4096];
  unsigned used, fills;
  uint8_t salt[Z_N*Z3_SALT];
  ZDigest tree[2*Z_N];
  unsigned index[Z3_Q];
  ZFirst seed;
  ZFinal response;
} ZProver;

static int random_fields(ZProver *p, Zp *v, unsigned n) {
  unsigned i = 0;
  while (i < n) {
    Zp x;
    if (p->used == 4096) {
      if (++p->fills > 512 || !z_entropy(p->pool,sizeof p->pool)) return 0;
      p->used = 0;
    }
    x = p->pool[p->used++]>>1;
    if (x < Z_P) v[i++] = x;
  }
  return 1;
}

static void column(ZProver *p, unsigned col) {
  unsigned j;
  for (j = 0; j < Z_N; j++) p->point[j].v[col] = p->v[j];
}

static int encode(ZProver *p) {
  unsigned col, b, t;
  p->used = 4096;
  p->fills = 0;
  for (col = 0; col < p->shape.width; col++) {
    for (b = 0; b < 64; b++) {
      for (t = 0; t < 24; t++) p->v[64*b+t] = p->point[64*b+t].v[col];
      if (!random_fields(p,p->v+64*b+24,40)) return 0;
    }
    z_extend(&p->domain,p->v);
    column(p,col);
  }
  for (col = 0; col < p->shape.lanes; col++) {
    /* Fresh degree < K mask for FRI, independent of the trace. */
    if (!random_fields(p,p->v,Z_K)) return 0;
    memset(p->v+Z_K,0,(Z_N-Z_K)*sizeof *p->v);
    z_evaluate(&p->domain,p->v,Z_N);
    column(p,p->shape.width+col);

    /* Uniform degree < 3K mask with sum zero on H. Commit only its
       evaluations. Opening the three coefficient pieces would leak. */
    if (!random_fields(p,p->v+1,3*Z_K-1)) return 0;
    p->v[0] = zp_sub(0,zp_add(p->v[Z_K],p->v[2*Z_K]));
    memset(p->v+3*Z_K,0,(Z_N-3*Z_K)*sizeof *p->v);
    z_evaluate(&p->domain,p->v,Z_N);
    column(p,p->shape.width+p->shape.lanes+col);
  }
  return z_entropy(p->salt,Z_N*p->shape.salt);
}

static void leaf_bytes(uint8_t *out, const ZProver *p, unsigned j) {
  memcpy(out,p->salt+j*p->shape.salt,p->shape.salt);
  z_write(out+p->shape.salt,p->point[j].v,p->shape.cols);
}

static void commit(ZProver *p, uint8_t *proof) {
  uint8_t leaf[Z3_MAX_LEAF];
  const ZLayout *s = &p->shape;
  unsigned i, j;
  for (i = 0; i < s->trees; i++) {
    ZDigest *tree = p->tree+2*i*s->block;
    for (j = 0; j < s->block; j++) {
      unsigned at = i*s->block+j;
      leaf_bytes(leaf,p,at);
      z_leaf(tree+s->block+j,at,leaf,s);
    }
    for (j = s->block-1; j; j--) z_node(tree+j,tree+2*j,tree+2*j+1,s);
    memcpy(proof+s->roots+i*s->digest,tree[1].bytes,s->digest);
  }
  zk_forget(leaf,sizeof leaf);
}

static ZkError open_points(ZProver *p, uint8_t *proof) {
  const ZLayout *s = &p->shape;
  unsigned i;
  if (!z_queries(p->index,&p->response,s)) return ZK_BUDGET;
  for (i = 0; i < s->queries; i++) {
    unsigned j = p->index[i], pos;
    const ZDigest *tree = p->tree+2*(i/s->picks)*s->block;
    uint8_t *out = proof+s->open+i*s->path;
    leaf_bytes(out,p,j);
    out += s->leaf;
    for (pos = s->block+j%s->block; pos > 1; pos >>= 1) {
      memcpy(out,tree[pos^1].bytes,s->digest);
      out += s->digest;
    }
  }
  return ZK_OK;
}

static ZkError respond(ZProver *p, const ZStatement *s, uint8_t *proof) {
  unsigned lane, i;
  z_seed(&p->seed,proof,s);
  for (lane = 0; lane < p->shape.lanes; lane++) {
    uint8_t *reply = proof+p->shape.reply+lane*Z_STRIDE;
    if (!z_challenge(&p->challenge,&p->domain,s,&p->seed,lane)) return ZK_BUDGET;
    for (i = 0; i < 2*Z_K; i++)
      p->v[i] = z_blend(&p->challenge,p->point+4*i,lane);
    z_write(reply,p->v,2*Z_K);
    for (i = 0; i < 4*Z_K; i++)
      p->v[i] = z_residual(&p->challenge,p->point+2*i,2*i,lane);
    z_interpolate(&p->domain,p->v,4*Z_K);
    for (i = 3*Z_K; i < 4*Z_K; i++) if (p->v[i]) return ZK_AIR;
    if (zp_add(zp_add(p->v[0],p->v[Z_K]),p->v[2*Z_K])) return ZK_SUM;
    z_write(reply+8*Z_K,p->v,3*Z_K);
  }
  z_response(&p->response,&p->seed,proof,&p->shape);
  return open_points(p,proof);
}

/* All modes share one transcript. Verify the generated proof against
   the independently constructed claim before releasing any artifact. */
static ZkError prove(const ForwardTarget *target, const ZkOpening *secret,
                     ZClaim *claim, ZkOutputOpening *result, uint8_t *proof, size_t size) {
  LookupAddress address;
  ZStatement s;
  ZProver *p = NULL;
  ZkError e;
  e = z_claim(&s,target,secret,&address,claim,result);
  if (e == ZK_OK && size != s.layout.size) e = ZK_SIZE;
  if (e == ZK_OK) {
    p = malloc(sizeof *p);
    if (!p) e = ZK_MEMORY;
  }
  if (p) {
    p->shape = s.layout;
    if (!z_domain(&p->domain)) e = ZK_BUDGET;
    else if (!z_witness(p->point,&s,secret,address,result)) e = ZK_AIR;
    else if (!encode(p)) e = ZK_RANDOM;
    else {
      memcpy(proof,s.header,p->shape.roots);
      commit(p,proof);
      e = respond(p,&s,proof);
    }
    zk_forget(p,sizeof *p);
    free(p);
  }
  zk_forget(&address,sizeof address);
  zk_forget(&s,sizeof s);
  if (e == ZK_OK) e = z_verify(target,claim,proof,size);
  if (e != ZK_OK) zk_forget(proof,size);
  return e;
}

static ZkError public_proof(const ForwardTarget *target, const ZkOpening *secret,
                            ZSuite suite, uint8_t *proof, size_t size) {
  ZClaim claim;
  ZkError e;
  if (!proof) return ZK_SIZE;
  memset(&claim,0,sizeof claim);
  claim.mode = Z_PUBLIC;
  claim.suite = suite;
  e = prove(target,secret,&claim,NULL,proof,size);
  zk_forget(&claim,sizeof claim);
  return e;
}

static ZkError committed_proof(const ForwardTarget *target, const ZkOpening *secret,
                               ZkOutputOpening *opening, ZkOutputCommitment *output,
                               ZSuite suite, uint8_t *proof, size_t size) {
  ZClaim claim;
  ZkError e;
  if (opening) zk_forget(opening,sizeof *opening);
  if (output) memset(output,0,sizeof *output);
  if (!proof) return ZK_SIZE;
  if (!opening || !output) {
    zk_forget(proof,size);
    return ZK_OPENING;
  }
  memset(&claim,0,sizeof claim);
  claim.mode = Z_COMMITTED;
  claim.suite = suite;
  e = prove(target,secret,&claim,opening,proof,size);
  if (e == ZK_OK) *output = claim.as.commitment;
  else zk_forget(opening,sizeof *opening);
  zk_forget(&claim,sizeof claim);
  return e;
}

static ZkError predicate_proof(const ForwardTarget *target, const ZkOpening *secret,
                               const ZkPredicate *predicate, ZSuite suite,
                               uint8_t *proof, size_t size) {
  ZClaim claim;
  ZkError e;
  if (!proof) return ZK_SIZE;
  if (!predicate) {
    zk_forget(proof,size);
    return ZK_PREDICATE;
  }
  memset(&claim,0,sizeof claim);
  claim.mode = Z_PREDICATE;
  claim.suite = suite;
  claim.as.predicate = *predicate;
  e = prove(target,secret,&claim,NULL,proof,size);
  zk_forget(&claim,sizeof claim);
  return e;
}

ZkError zk_prove(const ForwardTarget *t, const ZkOpening *s, ZkProof *p) {
  return public_proof(t,s,Z_LEGACY,p ? p->bytes : NULL,sizeof *p);
}

ZkError zk3_prove(const ForwardTarget *t, const ZkOpening *s, Zk3Proof *p) {
  return public_proof(t,s,Z_PTZ3,p ? p->bytes : NULL,sizeof *p);
}

ZkError zk_prove_committed(const ForwardTarget *t, const ZkOpening *s,
                           ZkOutputOpening *o, ZkOutputCommitment *id, ZkCommittedProof *p) {
  return committed_proof(t,s,o,id,Z_LEGACY,p ? p->bytes : NULL,sizeof *p);
}

ZkError zk3_prove_committed(const ForwardTarget *t, const ZkOpening *s,
                            ZkOutputOpening *o, ZkOutputCommitment *id, Zk3CommittedProof *p) {
  return committed_proof(t,s,o,id,Z_PTZ3,p ? p->bytes : NULL,sizeof *p);
}

ZkError zk_prove_predicate(const ForwardTarget *t, const ZkOpening *s,
                           const ZkPredicate *condition, ZkPredicateProof *p) {
  return predicate_proof(t,s,condition,Z_LEGACY,p ? p->bytes : NULL,sizeof *p);
}

ZkError zk3_prove_predicate(const ForwardTarget *t, const ZkOpening *s,
                            const ZkPredicate *condition, Zk3PredicateProof *p) {
  return predicate_proof(t,s,condition,Z_PTZ3,p ? p->bytes : NULL,sizeof *p);
}

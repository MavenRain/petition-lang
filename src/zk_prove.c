/* PTZ1 prover. No plain row, nonce or unblinded polynomial is serialized. */
#include "zk_internal.h"

typedef struct {
  ZDomain domain;
  ZPoint point[Z_N];
  ZChallenge challenge;
  Zp v[Z_N], pool[4096];
  unsigned used, fills;
  uint8_t salt[Z_N][Z_SALT];
  StarkDigest tree[Z_Q][2*Z_BLOCK];
  unsigned index[Z_Q];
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
  for (col = 0; col < Z_WIDTH; col++) {
    for (b = 0; b < 64; b++) {
      for (t = 0; t < 24; t++) p->v[64*b+t] = p->point[64*b+t].v[col];
      if (!random_fields(p,p->v+64*b+24,40)) return 0;
    }
    z_extend(&p->domain,p->v);
    column(p,col);
  }
  for (col = 0; col < Z_LANES; col++) {
    /* Fresh degree < K mask for FRI, independent of the trace. */
    if (!random_fields(p,p->v,Z_K)) return 0;
    memset(p->v+Z_K,0,(Z_N-Z_K)*sizeof *p->v);
    z_evaluate(&p->domain,p->v,Z_N);
    column(p,Z_BLEND+col);

    /* Uniform degree < 3K mask with sum zero on H. Commit only its
       evaluations. Opening the three coefficient pieces would leak. */
    if (!random_fields(p,p->v+1,3*Z_K-1)) return 0;
    p->v[0] = zp_sub(0,zp_add(p->v[Z_K],p->v[2*Z_K]));
    memset(p->v+3*Z_K,0,(Z_N-3*Z_K)*sizeof *p->v);
    z_evaluate(&p->domain,p->v,Z_N);
    column(p,Z_MASK+col);
  }
  return z_entropy(p->salt,sizeof p->salt);
}

static void leaf_bytes(uint8_t *out, const ZProver *p, unsigned j) {
  memcpy(out,p->salt[j],Z_SALT);
  z_write(out+Z_SALT,p->point[j].v,Z_COLS);
}

static void commit(ZProver *p, uint8_t *proof) {
  uint8_t leaf[Z_LEAF_SIZE];
  unsigned i, j;
  for (i = 0; i < Z_Q; i++) {
    StarkDigest *tree = p->tree[i];
    for (j = 0; j < Z_BLOCK; j++) {
      unsigned at = i*Z_BLOCK+j;
      leaf_bytes(leaf,p,at);
      z_leaf(tree+Z_BLOCK+j,at,leaf);
    }
    for (j = Z_BLOCK-1; j; j--) z_node(tree+j,tree+2*j,tree+2*j+1);
    memcpy(proof+Z_ROOTS+i*STARK_DIGEST,tree[1].bytes,STARK_DIGEST);
  }
  zk_forget(leaf,sizeof leaf);
}

static void open_points(ZProver *p, uint8_t *proof, const StarkDigest *response) {
  unsigned i;
  z_queries(p->index,response);
  for (i = 0; i < Z_Q; i++) {
    unsigned j = p->index[i], pos;
    uint8_t *out = proof+Z_OPEN+i*Z_PATH;
    leaf_bytes(out,p,j);
    out += Z_LEAF_SIZE;
    for (pos = Z_BLOCK+j%Z_BLOCK; pos > 1; pos >>= 1) {
      memcpy(out,p->tree[i][pos^1].bytes,STARK_DIGEST);
      out += STARK_DIGEST;
    }
  }
}

static ZkError respond(ZProver *p, const ZStatement *s, uint8_t *proof) {
  StarkDigest seed, response;
  unsigned lane, i;
  z_seed(&seed,proof);
  for (lane = 0; lane < Z_LANES; lane++) {
    uint8_t *reply = proof+Z_REPLY+lane*Z_STRIDE;
    if (!z_challenge(&p->challenge,&p->domain,s,&seed,lane)) return ZK_BUDGET;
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
  z_response(&response,&seed,proof);
  open_points(p,proof,&response);
  return ZK_OK;
}

/* Every refusal clears the caller's buffer, so no earlier proof stays there. */
static ZkError z_fail(ZkProof *proof, ZkError e) {
  zk_forget(proof,sizeof *proof);
  return e;
}

ZkError zk_prove(const ForwardTarget *target, const ZkOpening *secret, ZkProof *proof) {
  LookupAddress address;
  ZStatement s;
  ZProver *p;
  ZkError e;
  if (!proof) return ZK_SIZE;
  e = z_claim(&s,target,secret,&address);
  if (e != ZK_OK) {
    zk_forget(&address,sizeof address);
    return z_fail(proof,e);
  }
  p = malloc(sizeof *p);
  if (!p) {
    zk_forget(&address,sizeof address);
    return z_fail(proof,ZK_MEMORY);
  }
  if (!z_domain(&p->domain)) e = ZK_BUDGET;
  else if (!z_witness(p->point,&s,secret,address)) e = ZK_AIR;
  else if (!encode(p)) e = ZK_RANDOM;
  else {
    memcpy(proof->bytes,s.header,sizeof s.header);
    commit(p,proof->bytes);
    e = respond(p,&s,proof->bytes);
  }
  zk_forget(&address,sizeof address);
  zk_forget(p,sizeof *p);
  free(p);
  if (e == ZK_OK) {
    ZkClaim claim;
    memcpy(claim.input.bytes,s.header+200,STARK_DIGEST);
    claim.output.length = s.header[296];
    memcpy(claim.output.bytes,s.header+297,LOOKUP_BOUND);
    e = zk_verify(target,&claim,proof->bytes,sizeof proof->bytes);
  }
  return e == ZK_OK ? e : z_fail(proof,e);
}

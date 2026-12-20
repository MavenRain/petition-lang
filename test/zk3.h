#include "zk3_oracle.h"

static Zk3Proof plain;
static Zk3CommittedProof joint;

/* Rows 0 and 1 share 00ff. Rows 2 and 3 contain empty and 00.
   Only the public words can separate two different byte strings. */
static void result_prefixes(void) {
  ZStatement s = {0};
  unsigned w;
  s.prefixes[2][0] = 2;
  MUST(!z_result_prefixes_ok(&s,&table));
  for (w = 0; w < 25; w++) {
    s.prefixes[3][w] = 1;
    MUST(z_result_prefixes_ok(&s,&table) == (w < 2 || w >= 10));
    s.prefixes[3][w] = 0;
  }
  s.prefixes[3][0] = 2;
  MUST(!z_result_prefixes_ok(&s,&table));
}

static void ptz3_bounds(const RomProgram *program) {
  ZkCommittedClaim both;
  ZkOutputOpening result;
  LookupOutput opened;
  MUST(zk3_prove(&target,&opening,&plain) == ZK_OK);
  MUST(plain.bytes[304] == claim.output.length);
  MUST(!memcmp(plain.bytes+305,claim.output.bytes,claim.output.length));
  MUST(blank(plain.bytes+305+claim.output.length,95-claim.output.length));
  MUST(zk3_verify(&target,&claim,plain.bytes,sizeof plain.bytes) == ZK_OK);
  both.input = claim.input;
  MUST(zk3_prove_committed(&target,&opening,&result,&both.output,&joint) == ZK_OK);
  MUST(zk3_verify_committed(&target,&both,joint.bytes,sizeof joint.bytes) == ZK_OK);
  MUST(zk_open_output(program,&both.output,&result,&opened) == ZK_OK);
  MUST(opened.length == claim.output.length &&
       !memcmp(opened.bytes,claim.output.bytes,claim.output.length));
}

typedef struct {
  ZPoint point[Z_N];
  uint8_t salt[Z_N*Z3_SALT];
  ZDigest tree[2*Z_N];
  Zp v[Z_N];
  ZFirst seed;
  ZFinal response;
  unsigned index[Z3_Q];
} LaneWork;

static void reopen_ptz3(LaneWork *w, const ZLayout *s, uint8_t *wire) {
  unsigned i;
  z_response(&w->response,&w->seed,wire,s);
  MUST(z_queries(w->index,&w->response,s));
  for (i = 0; i < s->queries; i++) {
    unsigned j = w->index[i], pos;
    const ZDigest *tree = w->tree+2*(i/s->picks)*s->block;
    uint8_t *out = wire+s->open+i*s->path;
    memcpy(out,w->salt+j*s->salt,s->salt);
    z_write(out+s->salt,w->point[j].v,s->cols);
    out += s->leaf;
    for (pos = s->block+j%s->block; pos > 1; pos >>= 1) {
      memcpy(out,tree[pos^1].bytes,s->digest);
      out += s->digest;
    }
  }
}

/* Recompute tag-51 queries and authentic Merkle openings after tampering lane 31
   replies so authenticate() passes and verify_lane() rejects every fault class. */
static void ptz3_verify_lane(const ZkOpening *secret, const ZkClaim *expected) {
  LaneWork *w = calloc(1,sizeof *w);
  ZStatement s;
  ZClaim c = {0};
  LookupAddress address;
  uint8_t saved[Z_STRIDE], leaf[Z3_MAX_LEAF], *reply;
  unsigned col, b, t, i, j, lane;
  MUST(w != NULL);
  c.mode = Z_PUBLIC;
  c.suite = Z_PTZ3;
  MUST(z_claim(&s,&target,secret,&address,&c,NULL) == ZK_OK);
  MUST(z_witness(w->point,&s,secret,address,NULL));
  for (col = 0; col < s.layout.width; col++) {
    for (b = 0; b < 64; b++) {
      for (t = 0; t < 24; t++) w->v[64*b+t] = w->point[64*b+t].v[col];
      for (t = 24; t < 64; t++) w->v[64*b+t] = (Zp)((col*31+b*17+t)%Z_P);
    }
    z_extend(&domain,w->v);
    for (j = 0; j < Z_N; j++) w->point[j].v[col] = w->v[j];
  }
  for (lane = 0; lane < s.layout.lanes; lane++) {
    for (i = 0; i < Z_K; i++) w->v[i] = (Zp)((1+lane*13+i)%Z_P);
    memset(w->v+Z_K,0,(Z_N-Z_K)*sizeof *w->v);
    z_evaluate(&domain,w->v,Z_N);
    for (j = 0; j < Z_N; j++) w->point[j].v[s.layout.width+lane] = w->v[j];
    for (i = 1; i < 3*Z_K; i++) w->v[i] = (Zp)((2+lane*19+i)%Z_P);
    w->v[0] = zp_sub(0,zp_add(w->v[Z_K],w->v[2*Z_K]));
    memset(w->v+3*Z_K,0,(Z_N-3*Z_K)*sizeof *w->v);
    z_evaluate(&domain,w->v,Z_N);
    for (j = 0; j < Z_N; j++) w->point[j].v[s.layout.width+s.layout.lanes+lane] = w->v[j];
  }
  memset(w->salt,7,sizeof w->salt);
  memcpy(plain.bytes,s.header,s.layout.roots);
  for (i = 0; i < s.layout.trees; i++) {
    ZDigest *tree = w->tree+2*i*s.layout.block;
    for (j = 0; j < s.layout.block; j++) {
      unsigned at = i*s.layout.block+j;
      memcpy(leaf,w->salt+at*s.layout.salt,s.layout.salt);
      z_write(leaf+s.layout.salt,w->point[at].v,s.layout.cols);
      z_leaf(tree+s.layout.block+j,at,leaf,&s.layout);
    }
    for (j = s.layout.block-1; j; j--) z_node(tree+j,tree+2*j,tree+2*j+1,&s.layout);
    memcpy(plain.bytes+s.layout.roots+i*s.layout.digest,tree[1].bytes,s.layout.digest);
  }
  z_seed(&w->seed,plain.bytes,&s);
  for (lane = 0; lane < s.layout.lanes; lane++) {
    uint8_t *slot = plain.bytes+s.layout.reply+lane*Z_STRIDE;
    MUST(z_challenge(&challenge,&domain,&s,&w->seed,lane));
    for (i = 0; i < 2*Z_K; i++) w->v[i] = z_blend(&challenge,w->point+4*i,lane);
    z_write(slot,w->v,2*Z_K);
    for (i = 0; i < 4*Z_K; i++) w->v[i] = z_residual(&challenge,w->point+2*i,2*i,lane);
    z_interpolate(&domain,w->v,4*Z_K);
    z_write(slot+8*Z_K,w->v,3*Z_K);
  }
  reopen_ptz3(w,&s.layout,plain.bytes);
  MUST(zk3_verify(&target,expected,plain.bytes,sizeof plain.bytes) == ZK_OK);

  reply = plain.bytes+s.layout.reply+31*Z_STRIDE;
  memcpy(saved,reply,sizeof saved);

  z_store(reply+8*Z_K-4,Z_P);
  reopen_ptz3(w,&s.layout,plain.bytes);
  MUST(zk3_verify(&target,expected,plain.bytes,sizeof plain.bytes) == ZK_FIELD);
  memcpy(reply,saved,sizeof saved);

  MUST(z_read(w->v,reply,2*Z_K));
  z_interpolate(&domain,w->v,2*Z_K);
  w->v[Z_K] = 1;
  z_evaluate(&domain,w->v,2*Z_K);
  z_write(reply,w->v,2*Z_K);
  reopen_ptz3(w,&s.layout,plain.bytes);
  MUST(zk3_verify(&target,expected,plain.bytes,sizeof plain.bytes) == ZK_FOLD);
  memcpy(reply,saved,sizeof saved);

  MUST(z_read(w->v,reply,2*Z_K));
  for (i = 0; i < 2*Z_K; i++) w->v[i] = zp_add(w->v[i],1);
  z_write(reply,w->v,2*Z_K);
  reopen_ptz3(w,&s.layout,plain.bytes);
  MUST(zk3_verify(&target,expected,plain.bytes,sizeof plain.bytes) == ZK_FOLD);
  memcpy(reply,saved,sizeof saved);

  z_store(reply+8*Z_K+12*Z_K-4,Z_P);
  reopen_ptz3(w,&s.layout,plain.bytes);
  MUST(zk3_verify(&target,expected,plain.bytes,sizeof plain.bytes) == ZK_FIELD);
  memcpy(reply,saved,sizeof saved);

  MUST(z_read(w->v,reply+8*Z_K,3*Z_K));
  w->v[0] = zp_add(w->v[0],1);
  z_write(reply+8*Z_K,w->v,3*Z_K);
  reopen_ptz3(w,&s.layout,plain.bytes);
  MUST(zk3_verify(&target,expected,plain.bytes,sizeof plain.bytes) == ZK_SUM);
  memcpy(reply,saved,sizeof saved);

  MUST(z_read(w->v,reply+8*Z_K,3*Z_K));
  w->v[1] = zp_add(w->v[1],1);
  z_write(reply+8*Z_K,w->v,3*Z_K);
  reopen_ptz3(w,&s.layout,plain.bytes);
  MUST(zk3_verify(&target,expected,plain.bytes,sizeof plain.bytes) == ZK_AIR);
  memcpy(reply,saved,sizeof saved);

  free(w);
}

/* Exercise PTZ3 with the same checked pair as the older formats. */
static void ptz3(void) {
  static Zk3PredicateProof restricted;
  static const unsigned changed[] = {
    0,3,4,7,8,104,200,296,297,304,305,399,400,511,57743,
    57744,57744+8*4096,2679183,2679184,2679184+112,2679184+992,
    2679184+1664,6939023
  };
  uint8_t first_head[512];
  ZkOpening secret;
  ZkClaim expected;
  ZClaim c = {0};
  ZkOutputOpening result;
  ZkCommittedClaim both;
  ZkPredicateClaim limited_claim;
  LookupOutput opened;
  const RomProgram *program = &target.as.packed.program;
  unsigned i;
  fixed_streams();
  result_prefixes();
  MUST(z_domain(&domain));
  MUST(sizeof plain.bytes == 6939024 && sizeof restricted.bytes == 6939024);
  MUST(sizeof joint.bytes == 8526224);
  expected.output = table.records[0].payload;
  MUST(zk_commit(program,257,&secret,&expected.input) == ZK_OK);
  MUST(zk3_prove(&target,&secret,&plain) == ZK_OK);
  MUST(!memcmp(plain.bytes,"PTZ\3",4) && plain.bytes[296] == 0);
  MUST(!memcmp(plain.bytes+200,expected.input.bytes,96));
  MUST(plain.bytes[304] == 2 && !memcmp(plain.bytes+305,"\0\377",2));
  MUST(!contains(plain.bytes,sizeof plain.bytes,secret.bytes+2,64));
  MUST(zk3_verify(&target,&expected,plain.bytes,sizeof plain.bytes) == ZK_OK);
  memcpy(first_head,plain.bytes,sizeof first_head);
  MUST(zk3_prove(&target,&secret,&plain) == ZK_OK);
  MUST(!memcmp(first_head,plain.bytes,400));
  MUST(memcmp(first_head+400,plain.bytes+400,112) != 0);
  MUST(zk3_verify(&target,&expected,plain.bytes,sizeof plain.bytes) == ZK_OK);
  c.mode = Z_PUBLIC;
  c.suite = Z_PTZ3;
  c.input = expected.input;
  c.as.output = expected.output;
  ref_transcript(plain.bytes,&c);
  MUST(zk_verify(&target,&expected,plain.bytes,sizeof plain.bytes) == ZK_SIZE);
  MUST(zk3_verify(&target,&expected,proof.bytes,sizeof proof.bytes) == ZK_SIZE);
  MUST(zk3_verify(&target,&expected,plain.bytes,sizeof plain.bytes-1) == ZK_SIZE);
  MUST(zk3_verify(&target,&expected,plain.bytes,sizeof plain.bytes+1) == ZK_SIZE);
  MUST(zk3_verify(&target,&expected,NULL,sizeof plain.bytes) == ZK_SIZE);
  MUST(zk3_verify(&target,NULL,plain.bytes,sizeof plain.bytes) == ZK_INPUT);
  MUST(zk3_verify(NULL,&expected,plain.bytes,sizeof plain.bytes) == ZK_TARGET);
  expected.output.length = 1;
  MUST(zk3_verify(&target,&expected,plain.bytes,sizeof plain.bytes) == ZK_HEADER);
  expected.output.length = 2;
  expected.output.bytes[1] ^= 1;
  MUST(zk3_verify(&target,&expected,plain.bytes,sizeof plain.bytes) == ZK_OUTPUT);
  expected.output.bytes[1] ^= 1;
  expected.input.bytes[0] ^= 1;
  MUST(zk3_verify(&target,&expected,plain.bytes,sizeof plain.bytes) == ZK_HEADER);
  expected.input.bytes[0] ^= 1;
  cert.bytes[cert.size-1] ^= 1;
  MUST(zk3_verify(&target,&expected,plain.bytes,sizeof plain.bytes) == ZK_TARGET);
  cert.bytes[cert.size-1] ^= 1;
  for (i = 0; i < sizeof changed/sizeof *changed; i++) {
    ZkError e;
    plain.bytes[changed[i]] ^= 1;
    e = zk3_verify(&target,&expected,plain.bytes,sizeof plain.bytes);
    if (changed[i] < 400) MUST(e == ZK_HEADER);
    else if (changed[i] == 2679184+112) MUST(e == ZK_ROOT || e == ZK_FIELD);
    else MUST(e == ZK_ROOT);
    plain.bytes[changed[i]] ^= 1;
  }
  /* Include the very last S mask in the canonical field check. */
  z_store(plain.bytes+2679184+992-4,Z_P);
  MUST(zk3_verify(&target,&expected,plain.bytes,sizeof plain.bytes) == ZK_FIELD);
  MUST(zk3_prove(&target,&secret,NULL) == ZK_SIZE);
  MUST(zk3_prove(&target,NULL,&plain) == ZK_INPUT && blank(plain.bytes,sizeof plain.bytes));

  both.input = expected.input;
  MUST(zk3_prove_committed(&target,&secret,&result,&both.output,&joint) == ZK_OK);
  MUST(!memcmp(joint.bytes,"PTZ\3",4) && joint.bytes[296] == 1);
  MUST(!contains(joint.bytes,sizeof joint.bytes,secret.bytes+2,64));
  MUST(!contains(joint.bytes,sizeof joint.bytes,result.bytes+64,64));
  MUST(zk3_verify_committed(&target,&both,joint.bytes,sizeof joint.bytes) == ZK_OK);
  c.mode = Z_COMMITTED;
  c.as.commitment = both.output;
  ref_transcript(joint.bytes,&c);
  {
    size_t wide_at = z_layout(Z_COMMITTED,Z_PTZ3).open+Z3_SALT+4*(Z3_MAX_COLS-1);
    uint8_t saved[4];
    memcpy(saved,joint.bytes+wide_at,4);
    z_store(joint.bytes+wide_at,Z_P);
    MUST(zk3_verify_committed(&target,&both,joint.bytes,sizeof joint.bytes) == ZK_FIELD);
    memcpy(joint.bytes+wide_at,saved,4);
  }
  MUST(zk_open_output(program,&both.output,&result,&opened) == ZK_OK);
  MUST(opened.length == 2 && !memcmp(opened.bytes,expected.output.bytes,2));
  MUST(zk_verify_committed(&target,&both,joint.bytes,sizeof joint.bytes) == ZK_SIZE);
  MUST(zk3_verify_committed(&target,&both,hidden.bytes,sizeof hidden.bytes) == ZK_SIZE);
  MUST(zk3_verify(&target,&expected,joint.bytes,sizeof joint.bytes) == ZK_SIZE);
  MUST(zk3_verify_committed(&target,&both,joint.bytes,sizeof joint.bytes-1) == ZK_SIZE);
  MUST(zk3_verify_committed(&target,&both,joint.bytes,sizeof joint.bytes+1) == ZK_SIZE);
  MUST(zk3_verify_committed(&target,&both,NULL,sizeof joint.bytes) == ZK_SIZE);
  MUST(zk3_verify_committed(&target,NULL,joint.bytes,sizeof joint.bytes) == ZK_INPUT);
  MUST(zk3_verify_committed(NULL,&both,joint.bytes,sizeof joint.bytes) == ZK_TARGET);
  both.output.bytes[0] ^= 1;
  MUST(zk3_verify_committed(&target,&both,joint.bytes,sizeof joint.bytes) == ZK_HEADER);
  MUST(zk3_prove_committed(&target,&secret,&result,&both.output,NULL) == ZK_SIZE);
  MUST(zk3_prove_committed(&target,&secret,&result,NULL,&joint) == ZK_OPENING);
  MUST(blank(joint.bytes,sizeof joint.bytes) && blank(result.bytes,sizeof result.bytes));

  limited_claim.input = expected.input;
  MUST(zk_parse_predicate("prefix=00",&limited_claim.predicate) == ZK_OK);
  MUST(zk3_prove_predicate(&target,&secret,&limited_claim.predicate,&restricted) == ZK_OK);
  MUST(!memcmp(restricted.bytes,"PTZ\3",4) && restricted.bytes[296] == 2);
  MUST(!contains(restricted.bytes,sizeof restricted.bytes,secret.bytes+2,64));
  MUST(zk3_verify_predicate(&target,&limited_claim,restricted.bytes,sizeof restricted.bytes) == ZK_OK);
  c.mode = Z_PREDICATE;
  c.as.predicate = limited_claim.predicate;
  ref_transcript(restricted.bytes,&c);
  MUST(zk_verify_predicate(&target,&limited_claim,restricted.bytes,sizeof restricted.bytes) == ZK_SIZE);
  MUST(zk3_verify_predicate(&target,&limited_claim,limited.bytes,sizeof limited.bytes) == ZK_SIZE);
  MUST(zk3_verify_predicate(&target,&limited_claim,joint.bytes,sizeof joint.bytes) == ZK_SIZE);
  MUST(zk3_verify_predicate(&target,&limited_claim,restricted.bytes,sizeof restricted.bytes-1) == ZK_SIZE);
  MUST(zk3_verify_predicate(&target,&limited_claim,restricted.bytes,sizeof restricted.bytes+1) == ZK_SIZE);
  MUST(zk3_verify_predicate(&target,&limited_claim,NULL,sizeof restricted.bytes) == ZK_SIZE);
  MUST(zk3_verify_predicate(&target,NULL,restricted.bytes,sizeof restricted.bytes) == ZK_INPUT);
  MUST(zk3_verify_predicate(NULL,&limited_claim,restricted.bytes,sizeof restricted.bytes) == ZK_TARGET);
  MUST(zk3_verify(&target,&expected,restricted.bytes,sizeof restricted.bytes) == ZK_HEADER);
  MUST(zk_parse_predicate("nonempty",&limited_claim.predicate) == ZK_OK);
  MUST(zk3_verify_predicate(&target,&limited_claim,restricted.bytes,sizeof restricted.bytes) == ZK_HEADER);
  MUST(zk3_prove_predicate(&target,&secret,&limited_claim.predicate,&restricted) == ZK_OK);
  MUST(zk3_verify_predicate(&target,&limited_claim,restricted.bytes,sizeof restricted.bytes) == ZK_OK);
  MUST(zk_parse_predicate("length=1..63",&limited_claim.predicate) == ZK_OK);
  MUST(zk3_verify_predicate(&target,&limited_claim,restricted.bytes,sizeof restricted.bytes) == ZK_HEADER);
  {
    const uint8_t kind = 3, range[2] = {1,63};
    reference_hash(restricted.bytes+304,43,&kind,1,range,2);
    MUST(zk3_verify_predicate(&target,&limited_claim,restricted.bytes,sizeof restricted.bytes) == ZK_ROOT);
  }
  MUST(zk3_prove_predicate(&target,&secret,&limited_claim.predicate,NULL) == ZK_SIZE);
  MUST(zk3_prove_predicate(&target,&secret,NULL,&restricted) == ZK_PREDICATE);
  MUST(blank(restricted.bytes,sizeof restricted.bytes));
  MUST(zk_parse_predicate("empty",&limited_claim.predicate) == ZK_OK);
  MUST(zk3_prove_predicate(&target,&secret,&limited_claim.predicate,&restricted) == ZK_PREDICATE);
  MUST(blank(restricted.bytes,sizeof restricted.bytes));

  ptz3_verify_lane(&secret,&expected);
}

#ifndef PETITION_ZK_INTERNAL_H
#define PETITION_ZK_INTERNAL_H

#include "zk.h"
#include "forward_internal.h"
#include <stdlib.h>
#include <string.h>

/* Column order for a bit of Keccak-f[1600]. On H, index 64*b+t
   represents bit b in round t. Rounds 24 through 63 are random. */
enum {
  Z_A, Z_C=Z_A+25, Z_ROT=Z_C+20, Z_D=Z_ROT+5, Z_T=Z_D+5,
  Z_V=Z_T+25, Z_U=Z_V+25, Z_O=Z_U+25, Z_SELECT=Z_O+25, Z_WIDTH,
  Z_LANES=24, Z_COLS=Z_WIDTH+2*Z_LANES,
  /* The two permutations share one selector column. */
  Z_WIDE=Z_WIDTH+Z_SELECT, Z_MAX_COLS=Z_WIDE+2*Z_LANES
};
enum {
  Z_LOG=12, Z_K=1<<Z_LOG, Z_N=8*Z_K, Z_Q=2048, Z_BLOCK=Z_N/Z_Q,
  Z_SALT=64, Z_LEAF_SIZE=Z_SALT+4*Z_COLS, Z_PATH=Z_LEAF_SIZE+4*STARK_DIGEST,
  Z_ROOTS=SP_ROWS_AT, Z_REPLY=Z_ROOTS+Z_Q*STARK_DIGEST,
  Z_STRIDE=4*(2*Z_K+3*Z_K), Z_OPEN=Z_REPLY+Z_LANES*Z_STRIDE,
  Z_HEADER2=400, Z_EXTRA=Z_HEADER2-Z_ROOTS, Z_MAX_LEAF=Z_SALT+4*Z_MAX_COLS
};
typedef char ZkSizeCheck[(Z_OPEN+Z_Q*Z_PATH == ZK_PROOF_SIZE && Z_BLOCK == 16) ? 1 : -1];
typedef char ZkPredicateSizeCheck[(ZK_PROOF_SIZE+Z_EXTRA == ZK_PREDICATE_PROOF_SIZE) ? 1 : -1];
typedef char ZkCommittedSizeCheck[(ZK_PREDICATE_PROOF_SIZE+Z_Q*4*Z_SELECT ==
                                  ZK_COMMITTED_PROOF_SIZE) ? 1 : -1];

/* Five distinct openings per tree use exactly the free slots per column.
   The two long random-oracle answers have fixed, disjoint byte ranges. */
enum {
  Z3_LANES=32, Z3_HEIGHT=6, Z3_BLOCK=1<<Z3_HEIGHT, Z3_TREES=Z_N/Z3_BLOCK,
  Z3_PICKS=5, Z3_Q=Z3_TREES*Z3_PICKS, Z3_SALT=112, Z3_DIGEST=112,
  Z3_MAX_COLS=Z_WIDE+2*Z3_LANES, Z3_MAX_LEAF=Z3_SALT+4*Z3_MAX_COLS,
  Z3_REPLY=Z_HEADER2+Z3_TREES*Z3_DIGEST, Z3_OPEN=Z3_REPLY+Z3_LANES*Z_STRIDE,
  Z3_PATH=Z3_SALT+4*(Z_WIDTH+2*Z3_LANES)+Z3_HEIGHT*Z3_DIGEST,
  Z3_DRAW=128, Z3_COINS=12288, Z3_BETA=384, Z3_INDICES=Z3_TREES*Z3_DRAW,
  Z3_FIRST_BYTES=Z3_DIGEST+2*Z3_LANES*Z3_COINS,
  Z3_FINAL_BYTES=Z3_INDICES+Z3_LANES*Z3_BETA
};
typedef char Z3SizeCheck[(Z3_Q == Z_K-64*24 &&
                           Z3_OPEN+Z3_Q*Z3_PATH == ZK3_PROOF_SIZE &&
                           ZK3_PROOF_SIZE == ZK3_PREDICATE_PROOF_SIZE &&
                           ZK3_PROOF_SIZE+Z3_Q*4*Z_SELECT == ZK3_COMMITTED_PROOF_SIZE) ? 1 : -1];

enum {
  Z_TOKEN=32, Z_LEAF, Z_NODE, Z_STATEMENT, Z_CHALLENGE, Z_RESPONSE, Z_FRI, Z_QUERY,
  Z_VALUE, Z_BLIND, Z_SECOND, Z_POLICY,
  Z3_LEAF=48, Z3_NODE, Z3_FIRST, Z3_FINAL, Z4_OFFER=64
};
typedef enum { Z_LEGACY, Z_PTZ3, Z_PTZ4 } ZSuite;
typedef enum { Z_PUBLIC, Z_COMMITTED, Z_PREDICATE } ZMode;
typedef struct {
  ZMode mode;
  ZSuite suite;
  ZkCommitment input;
  union {
    LookupOutput output;
    ZkOutputCommitment commitment;
    ZkPredicate predicate;
  } as;
} ZClaim;
/* Select the shape from the caller's claim, never from an untrusted header. */
typedef struct {
  ZSuite suite;
  unsigned lanes, trees, block, picks, queries, digest, salt;
  unsigned roots, reply, open, width, cols, leaf, path, size;
} ZLayout;
ZLayout z_layout(ZMode mode, ZSuite suite);

typedef uint32_t Zp;
#define Z_P UINT32_C(2013265921)
static inline Zp zp_add(Zp x, Zp y) {
  Zp s = x+y;
  return s >= Z_P ? s-Z_P : s;
}
static inline Zp zp_sub(Zp x, Zp y) {
  return x >= y ? x-y : x+Z_P-y;
}
static inline Zp zp_mul(Zp x, Zp y) {
  return (Zp)((uint64_t)x*y % Z_P);
}

typedef struct { Zp root[2*Z_N]; } ZDomain;
typedef struct { Zp v[Z3_MAX_COLS]; } ZPoint;
typedef struct {
  ZLayout layout;
  const struct Z4Boundary *live;
  uint8_t header[Z_HEADER2];
  uint64_t start[25], stop[12];
  uint64_t prefixes[LOOKUP_ROWS][25], result[12];
  uint16_t token[LOOKUP_ROWS];
  uint8_t allowed[LOOKUP_ROWS];
} ZStatement;
typedef struct { uint8_t bytes[Z3_DIGEST]; } ZDigest;
typedef union { StarkDigest seed; uint8_t bytes[Z3_FIRST_BYTES]; } ZFirst;
typedef union { StarkDigest seed; uint8_t bytes[Z3_FINAL_BYTES]; } ZFinal;
typedef struct {
  StarkDigest seed, block;
  const uint8_t *stream;
  unsigned length;
  unsigned fixed, tag, lane, next, used;
} ZCoins;

/* Each constraint has its own multiplier. Public weights for rotated
   wires use shifted evaluations, never extra witness openings. */
typedef struct {
  Zp row[Z_N], first[Z_N], last[Z_N], iota[Z_N], select[Z_N];
  Zp gate[Z_WIDTH], binary[25], initial[25], final[12], count, valid;
  Zp mix[Z_WIDTH], scale, constant;
  /* The live circuit checks two full output blocks in one trace. */
  Zp middle[Z_N], block[2][14];
  int live;
} ZCircuit;
typedef struct {
  ZCircuit input, output;
  unsigned width, lanes;
} ZChallenge;

extern const uint8_t z_rotation[25];
extern const uint64_t z_round[24];
static inline unsigned z_pi(unsigned i) {
  return i/5 + 5*((2*(i%5)+3*(i/5))%5);
}
static inline unsigned z_bit(uint64_t word, unsigned bit) {
  return (unsigned)(word >> bit)&1;
}
void z_store(uint8_t *p, uint32_t x);
uint32_t z_load(const uint8_t *p);
int z_read(Zp *v, const uint8_t *p, unsigned n);
void z_write(uint8_t *p, const Zp *v, unsigned n);
int z_domain(ZDomain *d);
void z_extend(const ZDomain *d, Zp *v);
void z_evaluate(const ZDomain *d, Zp *v, unsigned n);
void z_interpolate(const ZDomain *d, Zp *v, unsigned n);
int z_low_degree(const Zp coefficients[2*Z_K]);
int z_fold(const ZDomain *d, Zp *v, const Zp *coin);

ZkError z_target(StarkTarget *pair, const ForwardTarget *target);
int z_result_prefixes_ok(const ZStatement *s, const LookupTable *t);
ZkError z_statement_checked(ZStatement *s, const StarkTarget *pair,
                            const ForwardTarget *target, const ZClaim *claim);
ZkError z_statement(ZStatement *s, const ForwardTarget *target, const ZClaim *claim);
int z_policy(StarkDigest *out, const ZkPredicate *predicate);
int z_matches(const ZkPredicate *predicate, const LookupOutput *row);
void z_value(StarkDigest *out, const StarkDigest *id, const LookupOutput *output);
void z_blind(ZkOutputCommitment *out, const StarkDigest *value, const uint8_t *nonce);
ZkError z_verify(const ForwardTarget *target, const ZClaim *claim,
                 const uint8_t *proof, size_t size);
void z_leaf(ZDigest *out, unsigned index, const uint8_t *leaf, const ZLayout *shape);
void z_node(ZDigest *out, const ZDigest *left, const ZDigest *right, const ZLayout *shape);
void z_seed(ZFirst *out, const uint8_t *proof, const ZStatement *s);
void z_response(ZFinal *out, const ZFirst *seed,
                const uint8_t *proof, const ZLayout *shape);
void z_coins(ZCoins *c, const StarkDigest *seed, unsigned tag, unsigned lane);
void z_stream(ZCoins *c, const uint8_t *stream, unsigned length);
int z_sample(ZCoins *c, Zp *out, unsigned n);
int z_queries(unsigned *index, const ZFinal *seed, const ZLayout *shape);

int z_challenge(ZChallenge *a, const ZDomain *d, const ZStatement *s,
                const ZFirst *seed, unsigned lane);
Zp z_residual(const ZChallenge *a, const ZPoint *point, unsigned index, unsigned lane);
Zp z_blend(const ZChallenge *a, const ZPoint *point, unsigned lane);

/* Prover only. */
int z_entropy(void *data, size_t size);
ZkError z_claim(ZStatement *s, const ForwardTarget *target, const ZkOpening *secret,
                LookupAddress *address, ZClaim *claim, ZkOutputOpening *result);
int z_witness(ZPoint *trace, const ZStatement *s, const ZkOpening *secret,
              LookupAddress address, const ZkOutputOpening *result);

#endif

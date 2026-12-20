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
  Z_LANES=24, Z_BLEND=Z_WIDTH, Z_MASK=Z_BLEND+Z_LANES, Z_COLS=Z_MASK+Z_LANES
};
enum {
  Z_LOG=12, Z_K=1<<Z_LOG, Z_N=8*Z_K, Z_Q=2048, Z_BLOCK=Z_N/Z_Q,
  Z_SALT=64, Z_LEAF_SIZE=Z_SALT+4*Z_COLS, Z_PATH=Z_LEAF_SIZE+4*STARK_DIGEST,
  Z_ROOTS=SP_ROWS_AT, Z_REPLY=Z_ROOTS+Z_Q*STARK_DIGEST,
  Z_STRIDE=4*(2*Z_K+3*Z_K), Z_OPEN=Z_REPLY+Z_LANES*Z_STRIDE
};
typedef char ZkSizeCheck[(Z_OPEN+Z_Q*Z_PATH == ZK_PROOF_SIZE && Z_BLOCK == 16) ? 1 : -1];

enum {
  Z_TOKEN=32, Z_LEAF, Z_NODE, Z_STATEMENT, Z_CHALLENGE, Z_RESPONSE, Z_FRI, Z_QUERY
};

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
typedef struct { Zp v[Z_COLS]; } ZPoint;
typedef struct {
  uint8_t header[SP_ROWS_AT];
  uint64_t start[25], stop[12];
  uint16_t token[LOOKUP_ROWS];
  uint8_t allowed[LOOKUP_ROWS];
} ZStatement;
typedef struct {
  StarkDigest seed, block;
  unsigned tag, lane, next, used;
} ZCoins;

/* Each constraint has its own multiplier. Public weights for rotated
   wires use shifted evaluations, never extra witness openings. */
typedef struct {
  Zp row[Z_N], first[Z_N], last[Z_N], iota[Z_N], select[Z_N];
  Zp gate[Z_WIDTH], binary[25], initial[25], final[12], count, valid;
  Zp mix[Z_WIDTH], scale, constant;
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
int z_fold(const ZDomain *d, Zp *v, const Zp *coin);

ZkError z_statement(ZStatement *s, const ForwardTarget *target, const ZkClaim *claim);
void z_leaf(StarkDigest *out, unsigned index, const uint8_t *leaf);
void z_node(StarkDigest *out, const StarkDigest *left, const StarkDigest *right);
void z_seed(StarkDigest *out, const uint8_t *proof);
void z_response(StarkDigest *out, const StarkDigest *seed, const uint8_t *proof);
void z_coins(ZCoins *c, const StarkDigest *seed, unsigned tag, unsigned lane);
int z_sample(ZCoins *c, Zp *out, unsigned n);
void z_queries(unsigned *index, const StarkDigest *seed);

int z_challenge(ZChallenge *a, const ZDomain *d, const ZStatement *s,
                const StarkDigest *seed, unsigned lane);
Zp z_residual(const ZChallenge *a, const ZPoint *point, unsigned index, unsigned lane);
Zp z_blend(const ZChallenge *a, const ZPoint *point, unsigned lane);

/* Prover only. */
int z_entropy(void *data, size_t size);
ZkError z_claim(ZStatement *s, const ForwardTarget *target, const ZkOpening *secret,
                LookupAddress *address);
int z_witness(ZPoint *trace, const ZStatement *s, const ZkOpening *secret, LookupAddress address);

#endif

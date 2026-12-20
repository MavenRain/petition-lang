#ifndef PETITION_STARK_INTERNAL_H
#define PETITION_STARK_INTERNAL_H

#include "stark.h"

/* Protocol 1. All cuts are compile-time constants. */
enum {
  SP_N = 64, SP_DOMAIN = 2*SP_N, SP_COLS = 5, SP_ROUNDS = 6,
  SP_ROOTS = 3+SP_ROUNDS,
  SP_ROWS_AT = 8+3*STARK_DIGEST+1+LOOKUP_BOUND,
  SP_ODD_AT = SP_ROWS_AT+SP_N*TRACE_STRIDE,
  SP_Q_AT = SP_ODD_AT+SP_N*SP_COLS*32,
  SP_ROOT_AT = SP_Q_AT+SP_DOMAIN*64,
  SP_FOLD_AT = SP_ROOT_AT+SP_ROOTS*STARK_DIGEST
};
typedef char SpSizeCheck[(SP_FOLD_AT+(SP_DOMAIN-2)*64 == STARK_SIZE) ? 1 : -1];

enum { SP_PROGRAM=1, SP_CERTIFICATE, SP_TOKEN, SP_LEAF, SP_NODE, SP_COIN };

typedef struct { uint32_t limb[8]; } Fp;
typedef struct { Fp a, b; } Fq; /* a + b u with u^2 = 3 */
typedef struct { Fp w[SP_DOMAIN]; } SpDomain;
typedef struct { Fp col[SP_COLS][SP_DOMAIN]; } SpTrace;
typedef struct {
  uint8_t header[SP_ROWS_AT];
  LookupAddress address;
  LookupOutput output;
} SpStatement;
typedef struct {
  SpDomain domain;
  SpTrace trace;
  Fq q[SP_DOMAIN], layer[SP_DOMAIN];
  StarkDigest roots[SP_ROOTS];
} SpWork;

Fp fp_uint(uint32_t n);
Fp fp_half(void);
Fp fp_add(Fp x, Fp y);
Fp fp_sub(Fp x, Fp y);
Fp fp_mul(Fp x, Fp y);
int fp_equal(Fp x, Fp y);
int fp_read(Fp *x, const uint8_t *p);
void fp_write(uint8_t *p, Fp x);
Fq fq_add(Fq x, Fq y);
Fq fq_sub(Fq x, Fq y);
Fq fq_mul(Fq x, Fq y);
Fq fq_scale(Fq x, Fp y);
int fq_equal(Fq x, Fq y);
int fq_read(Fq *x, const uint8_t *p);
void fq_write(uint8_t *p, Fq x);

int sp_domain(SpDomain *d);
void sp_extend(Fp *v, const SpDomain *d, unsigned known);
int sp_degree(const Fp *v, const SpDomain *d, unsigned limit);
void sp_permute(uint64_t *a);
void sp_xof(uint8_t *out, size_t length, unsigned purpose, const void *a, size_t na,
            const void *b, size_t nb);
void sp_hash(StarkDigest *out, unsigned purpose, const void *a, size_t na,
             const void *b, size_t nb);
void sp_leaf(StarkDigest *out, unsigned id, unsigned i, const uint8_t *p, size_t n);
void sp_reduce_tree(StarkDigest *out, unsigned id, StarkDigest *v, unsigned n);
void sp_trace_root(StarkDigest *out, const SpTrace *trace);
void sp_pair_root(StarkDigest *out, unsigned id, const Fq *v, unsigned n);
int sp_challenge(Fq *out, const SpStatement *s, const StarkDigest *roots, unsigned used);

int sp_prepared(const RomProgram *p);
void sp_identify(StarkDigest *id, const RomProgram *p);
StarkError sp_statement(SpStatement *s, const StarkTarget *target, const StarkClaim *expected);
void sp_rows(SpTrace *t, const uint8_t *rows);
int sp_air(const SpTrace *t, const SpStatement *s);
void sp_composition(Fq *out, const SpWork *w, const SpStatement *s, Fq alpha);
void sp_batch(SpWork *w, Fq beta);
Fq sp_fold(Fq a, Fq b, Fq challenge, Fp reciprocal);

#endif

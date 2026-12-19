/* PTS1 verification has no calls to the prover. All sizes, shifts,
   counts and offsets come from the checked profile. */
#include "stark_internal.h"
#include <stdlib.h>
#include <string.h>

static int root_matches(const SpWork *w, unsigned id, const uint8_t *proof) {
  return !memcmp(w->roots[id].bytes,proof+SP_ROOT_AT+id*STARK_DIGEST,STARK_DIGEST);
}

static StarkError read_trace(SpWork *w, const SpStatement *s, const uint8_t *proof) {
  const uint8_t *p = proof+SP_ODD_AT;
  unsigned i, j;
  sp_rows(&w->trace,proof+SP_ROWS_AT);
  if (!sp_air(&w->trace,s)) return SP_AIR;
  for (i = 1; i < SP_DOMAIN; i += 2)
    for (j = 0; j < SP_COLS; j++, p += 32)
      if (!fp_read(&w->trace.col[j][i],p)) return SP_FIELD;
  sp_trace_root(&w->roots[0],&w->trace);
  if (!root_matches(w,0,proof)) return SP_ROOT;
  for (j = 0; j < SP_COLS; j++)
    if (!sp_degree(w->trace.col[j],&w->domain,SP_N)) return SP_DEGREE;
  return SP_OK;
}

static StarkError read_quotient(SpWork *w, const SpStatement *s, const uint8_t *proof) {
  Fp a[SP_DOMAIN], b[SP_DOMAIN];
  Fq composition[SP_N], alpha;
  Fp z = fp_sub(fp_uint(0),fp_uint(2));
  unsigned i;
  if (!sp_challenge(&alpha,s,w->roots,1)) return SP_BUDGET;
  for (i = 0; i < SP_DOMAIN; i++) {
    if (!fq_read(&w->q[i],proof+SP_Q_AT+64*i)) return SP_FIELD;
    a[i] = w->q[i].a;
    b[i] = w->q[i].b;
  }
  sp_pair_root(&w->roots[1],1,w->q,SP_DOMAIN);
  if (!root_matches(w,1,proof)) return SP_ROOT;
  if (!sp_degree(a,&w->domain,SP_N-1) || !sp_degree(b,&w->domain,SP_N-1)) return SP_DEGREE;
  sp_composition(composition,w,s,alpha);
  for (i = 0; i < SP_N; i++)
    if (!fq_equal(composition[i],fq_scale(w->q[2*i+1],z))) return SP_QUOTIENT;
  return SP_OK;
}

static StarkError read_fri(SpWork *w, const SpStatement *s, const uint8_t *proof) {
  const uint8_t *p = proof+SP_FOLD_AT;
  Fq beta, next[SP_N];
  unsigned i, round, n = SP_DOMAIN;
  if (!sp_challenge(&beta,s,w->roots,2)) return SP_BUDGET;
  sp_batch(w,beta);
  sp_pair_root(&w->roots[2],2,w->layer,n);
  if (!root_matches(w,2,proof)) return SP_ROOT;
  for (round = 0; round < SP_ROUNDS; round++) {
    unsigned id = 3+round, half = n/2;
    Fq challenge;
    if (!sp_challenge(&challenge,s,w->roots,id)) return SP_BUDGET;
    for (i = 0; i < half; i++, p += 64)
      if (!fq_read(&next[i],p)) return SP_FIELD;
    sp_pair_root(&w->roots[id],id,next,half);
    if (!root_matches(w,id,proof)) return SP_ROOT;
    if (half == 2 && !fq_equal(next[0],next[1])) return SP_FINAL;
    for (i = 0; i < half; i++) {
      unsigned exponent = i<<round;
      Fp reciprocal = w->domain.w[exponent ? SP_DOMAIN-exponent : 0];
      Fq value = sp_fold(w->layer[i],w->layer[half+i],challenge,reciprocal);
      if (!fq_equal(value,next[i])) return SP_FOLD;
    }
    memcpy(w->layer,next,half*sizeof *next);
    n = half;
  }
  return SP_OK;
}

StarkError stark_verify(const StarkTarget *target, const StarkClaim *expected,
                        const uint8_t *proof, size_t size) {
  SpWork *w;
  SpStatement s;
  StarkError e;
  if (!proof || size != STARK_SIZE) return SP_SIZE;
  e = sp_statement(&s,target,expected);
  if (e != SP_OK) return e;
  if (memcmp(proof,s.header,sizeof s.header)) return SP_HEADER;
  w = malloc(sizeof *w);
  if (!w) return SP_MEMORY;
  if (!sp_domain(&w->domain)) e = SP_BUDGET;
  if (e == SP_OK) e = read_trace(w,&s,proof);
  if (e == SP_OK) e = read_quotient(w,&s,proof);
  if (e == SP_OK) e = read_fri(w,&s,proof);
  free(w);
  return e;
}

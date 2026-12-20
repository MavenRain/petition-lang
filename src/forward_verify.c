/* Check the complete PTF1 openings. This translation unit needs
   neither a witness generator nor either proof writer. */
#include "forward_internal.h"
#include <stdlib.h>

static int matches(const FwWork *w, const uint8_t *p, unsigned k) {
  return !memcmp(w->roots[k].bytes,p+FW_ROOT_AT+k*STARK_DIGEST,STARK_DIGEST);
}

static ForwardError trace(FwWork *w, const FwStatement *s, const uint8_t *p) {
  unsigned i, j;
  const uint8_t *odd = p+FW_ODD_AT;
  if (!fw_rows(w,s,p+FW_ROWS_AT)) return FW_AIR;
  for (i = 1; i < SP_DOMAIN; i += 2)
    for (j = 0; j < FW_COLS; j++, odd += 32)
      if (!fp_read(&w->col[j][i],odd)) return FW_FIELD;
  fw_root(w);
  if (!matches(w,p,0)) return FW_ROOT;
  for (j = 0; j < FW_COLS; j++)
    if (!sp_degree(w->col[j],&w->domain,SP_N)) return FW_DEGREE;
  return FW_OK;
}

static ForwardError quotient(FwWork *w, const FwStatement *s, const uint8_t *p) {
  Fp re[SP_DOMAIN], im[SP_DOMAIN], z = fp_sub(fp_uint(0),fp_uint(2));
  Fq alpha, comp[SP_N];
  unsigned i;
  if (!sp_challenge(&alpha,&s->public,w->roots,1)) return FW_BUDGET;
  for (i = 0; i < SP_DOMAIN; i++) {
    if (!fq_read(w->quotient+i,p+FW_Q_AT+64*i)) return FW_FIELD;
    re[i] = w->quotient[i].a;
    im[i] = w->quotient[i].b;
  }
  sp_pair_root(w->roots+1,FW_TREE+1,w->quotient,SP_DOMAIN);
  if (!matches(w,p,1)) return FW_ROOT;
  if (!sp_degree(re,&w->domain,SP_N-1) || !sp_degree(im,&w->domain,SP_N-1)) return FW_DEGREE;
  fw_composition(w,s,alpha,comp);
  for (i = 0; i < SP_N; i++)
    if (!fq_equal(comp[i],fq_scale(w->quotient[2*i+1],z))) return FW_QUOTIENT;
  return FW_OK;
}

static ForwardError fri(FwWork *w, const FwStatement *s, const uint8_t *p) {
  const uint8_t *cut = p+FW_FOLD_AT;
  unsigned i, k, n = SP_DOMAIN;
  Fq next[SP_N], coin;
  if (!sp_challenge(&coin,&s->public,w->roots,2)) return FW_BUDGET;
  fw_batch(w,coin);
  sp_pair_root(w->roots+2,FW_TREE+2,w->word,n);
  if (!matches(w,p,2)) return FW_ROOT;
  for (k = 3; k < SP_ROOTS; k++) {
    unsigned half = n/2, step = SP_DOMAIN/n;
    if (!sp_challenge(&coin,&s->public,w->roots,k)) return FW_BUDGET;
    for (i = 0; i < half; i++, cut += 64)
      if (!fq_read(next+i,cut)) return FW_FIELD;
    sp_pair_root(w->roots+k,FW_TREE+k,next,half);
    if (!matches(w,p,k)) return FW_ROOT;
    if (half == 2 && !fq_equal(next[0],next[1])) return FW_FINAL;
    for (i = 0; i < half; i++) {
      Fp inv = w->domain.w[i ? SP_DOMAIN-step*i : 0];
      Fq expected = sp_fold(w->word[i],w->word[i+half],coin,inv);
      if (!fq_equal(next[i],expected)) return FW_FOLD;
    }
    n = half;
    memcpy(w->word,next,n*sizeof *next);
  }
  return FW_OK;
}

ForwardError forward_verify(const ForwardTarget *target, const StarkClaim *expected,
                            const uint8_t *proof, size_t size) {
  FwStatement s;
  FwWork *w;
  ForwardError e;
  if (!proof || size != FORWARD_SIZE) return FW_SIZE;
  e = fw_statement(&s,target,expected);
  if (e != FW_OK) return e;
  if (memcmp(s.public.header,proof,FW_ROWS_AT)) return FW_HEADER;
  w = malloc(sizeof *w);
  if (!w) return FW_MEMORY;
  if (!sp_domain(&w->domain)) e = FW_BUDGET;
  if (e == FW_OK) e = trace(w,&s,proof);
  if (e == FW_OK) e = quotient(w,&s,proof);
  if (e == FW_OK) e = fri(w,&s,proof);
  free(w);
  return e;
}

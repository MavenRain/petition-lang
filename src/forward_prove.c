/* PTF1 uses all predictions of the selected block. Only the public
   statement is available to the verifier outside the openings. */
#include "forward_internal.h"
#include <stdlib.h>

static void low_degree(FwWork *w, uint8_t *p) {
  unsigned j, i;
  for (j = 0; j < FW_COLS; j++) sp_extend(w->col[j],&w->domain,0);
  for (i = 1; i < SP_DOMAIN; i += 2)
    for (j = 0; j < FW_COLS; j++, p += 32) fp_write(p,w->col[j][i]);
  fw_root(w);
}

static void divide(FwWork *w, const FwStatement *s, Fq alpha, uint8_t *p) {
  Fq composition[SP_N];
  Fp a[SP_DOMAIN], b[SP_DOMAIN], inv = fp_sub(fp_uint(0),fp_half());
  unsigned i;
  fw_composition(w,s,alpha,composition);
  for (i = 0; i < SP_N; i++) {
    a[2*i+1] = fp_mul(composition[i].a,inv);
    b[2*i+1] = fp_mul(composition[i].b,inv);
  }
  sp_extend(a,&w->domain,1);
  sp_extend(b,&w->domain,1);
  for (i = 0; i < SP_DOMAIN; i++, p += 64) {
    w->quotient[i].a = a[i];
    w->quotient[i].b = b[i];
    fq_write(p,w->quotient[i]);
  }
  sp_pair_root(w->roots+1,FW_TREE+1,w->quotient,SP_DOMAIN);
}

static ForwardError commit(FwWork *w, const FwStatement *s, uint8_t *p) {
  Fq challenge;
  unsigned i, k, n = SP_DOMAIN;
  uint8_t *fold = p+FW_FOLD_AT;
  if (!sp_domain(&w->domain)) return FW_BUDGET;
  if (!fw_rows(w,s,p+FW_ROWS_AT)) return FW_AIR;
  low_degree(w,p+FW_ODD_AT);
  if (!sp_challenge(&challenge,&s->public,w->roots,1)) return FW_BUDGET;
  divide(w,s,challenge,p+FW_Q_AT);
  if (!sp_challenge(&challenge,&s->public,w->roots,2)) return FW_BUDGET;
  fw_batch(w,challenge);
  sp_pair_root(w->roots+2,FW_TREE+2,w->word,n);
  for (k = 3; k < SP_ROOTS; k++) {
    unsigned stride = SP_DOMAIN/n;
    if (!sp_challenge(&challenge,&s->public,w->roots,k)) return FW_BUDGET;
    n /= 2;
    for (i = 0; i < n; i++, fold += 64) {
      Fp inv = w->domain.w[(SP_DOMAIN-stride*i)%SP_DOMAIN];
      w->word[i] = sp_fold(w->word[i],w->word[i+n],challenge,inv);
      fq_write(fold,w->word[i]);
    }
    sp_pair_root(w->roots+k,FW_TREE+k,w->word,n);
  }
  if (!fq_equal(w->word[0],w->word[1])) return FW_FINAL;
  for (k = 0; k < SP_ROOTS; k++)
    memcpy(p+FW_ROOT_AT+k*STARK_DIGEST,w->roots[k].bytes,STARK_DIGEST);
  return FW_OK;
}

ForwardError forward_prove(const ForwardTarget *target, unsigned token, ForwardProof *proof) {
  FwStatement s;
  FwWork *w;
  StarkTarget pair;
  StarkClaim claim;
  LookupState initial;
  ForwardError e;
  if (!proof) return FW_SIZE;
  e = fw_select(&pair,target);
  if (e != FW_OK) return e;
  if (stark_input(&pair.program,token,&claim.input) != SP_OK ||
      lookup_select(pair.program.table,&token,1,&initial) != LK_OK) return FW_INPUT;
  claim.output = pair.program.table->records[initial.address.row].payload;
  e = fw_statement(&s,target,&claim);
  if (e != FW_OK) return e;
  memcpy(proof->bytes,s.public.header,FW_ROWS_AT);
  e = fw_witness(&s.block,token,proof->bytes+FW_ROWS_AT);
  if (e != FW_OK) return e;
  w = malloc(sizeof *w);
  if (!w) return FW_MEMORY;
  e = commit(w,&s,proof->bytes);
  free(w);
  if (e != FW_OK) return e;
  return forward_verify(target,&claim,proof->bytes,sizeof proof->bytes);
}

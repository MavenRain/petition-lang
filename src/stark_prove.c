/* Issue a PTS1 proof from the physical S6 trace. Each oracle is
   committed before the transcript supplies its next challenge. */
#include "stark_internal.h"
#include <stdlib.h>
#include <string.h>

static void write_trace(SpWork *w, uint8_t *proof, const LookupTrace *trace, unsigned bound) {
  unsigned i, j;
  uint8_t *p = proof+SP_ODD_AT;
  memset(proof+SP_ROWS_AT,255,SP_N*TRACE_STRIDE);
  memcpy(proof+SP_ROWS_AT,trace->bytes+TRACE_START+bound,(bound+1)*TRACE_STRIDE);
  sp_rows(&w->trace,proof+SP_ROWS_AT);
  for (j = 0; j < SP_COLS; j++) sp_extend(w->trace.col[j],&w->domain,0);
  for (i = 1; i < SP_DOMAIN; i += 2)
    for (j = 0; j < SP_COLS; j++, p += 32) fp_write(p,w->trace.col[j][i]);
  sp_trace_root(&w->roots[0],&w->trace);
}

static void write_quotient(SpWork *w, const SpStatement *s, uint8_t *proof, Fq alpha) {
  Fq composition[SP_N];
  Fp a[SP_DOMAIN], b[SP_DOMAIN], inverse = fp_sub(fp_uint(0),fp_half());
  unsigned i;
  sp_composition(composition,w,s,alpha);
  for (i = 0; i < SP_N; i++) {
    a[2*i+1] = fp_mul(composition[i].a,inverse);
    b[2*i+1] = fp_mul(composition[i].b,inverse);
  }
  sp_extend(a,&w->domain,1);
  sp_extend(b,&w->domain,1);
  for (i = 0; i < SP_DOMAIN; i++) {
    w->q[i].a = a[i];
    w->q[i].b = b[i];
    fq_write(proof+SP_Q_AT+64*i,w->q[i]);
  }
  sp_pair_root(&w->roots[1],1,w->q,SP_DOMAIN);
}

static StarkError write_fri(SpWork *w, const SpStatement *s, uint8_t *proof) {
  Fq coin;
  uint8_t *p = proof+SP_FOLD_AT;
  unsigned i, id = 2, n = SP_DOMAIN;
  if (!sp_challenge(&coin,s,w->roots,id)) return SP_BUDGET;
  sp_batch(w,coin);
  sp_pair_root(&w->roots[id],id,w->layer,n);
  for (id = 3; id < SP_ROOTS; id++) {
    unsigned step = SP_DOMAIN/n;
    if (!sp_challenge(&coin,s,w->roots,id)) return SP_BUDGET;
    n /= 2;
    for (i = 0; i < n; i++) {
      Fp inverse = w->domain.w[(SP_DOMAIN-i*step)%SP_DOMAIN];
      w->layer[i] = sp_fold(w->layer[i],w->layer[i+n],coin,inverse);
      fq_write(p,w->layer[i]);
      p += 64;
    }
    sp_pair_root(&w->roots[id],id,w->layer,n);
  }
  if (!fq_equal(w->layer[0],w->layer[1])) return SP_FINAL;
  for (i = 0; i < SP_ROOTS; i++)
    memcpy(proof+SP_ROOT_AT+i*STARK_DIGEST,w->roots[i].bytes,STARK_DIGEST);
  return SP_OK;
}

static StarkError issue(SpWork *w, const SpStatement *s, const LookupTable *table, uint8_t *proof) {
  LookupTrace trace;
  Fq alpha;
  if (!sp_domain(&w->domain)) return SP_BUDGET;
  if (lookup_run(table,s->address,&trace) != LK_OK ||
      lookup_check(table,s->address,trace.bytes,trace.size) != LK_OK) return SP_AIR;
  memcpy(proof,s->header,sizeof s->header);
  write_trace(w,proof,&trace,table->bound);
  if (!sp_air(&w->trace,s)) return SP_AIR;
  if (!sp_challenge(&alpha,s,w->roots,1)) return SP_BUDGET;
  write_quotient(w,s,proof,alpha);
  return write_fri(w,s,proof);
}

StarkError stark_prove(const StarkTarget *target, unsigned token, StarkProof *proof) {
  SpStatement s;
  StarkClaim claim;
  LookupState initial;
  StarkError error;
  SpWork *w;
  if (!proof) return SP_SIZE;
  if (!target) return SP_TARGET;
  error = stark_input(&target->program,token,&claim.input);
  if (error != SP_OK) return error;
  if (lookup_select(target->program.table,&token,1,&initial) != LK_OK) return SP_INPUT;
  claim.output = target->program.table->records[initial.address.row].payload;
  error = sp_statement(&s,target,&claim);
  if (error != SP_OK) return error;
  w = malloc(sizeof *w);
  if (!w) return SP_MEMORY;
  error = issue(w,&s,target->program.table,proof->bytes);
  free(w);
  if (error != SP_OK) return error;
  return stark_verify(target,&claim,proof->bytes,sizeof proof->bytes);
}

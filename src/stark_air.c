/* Algebraic intermediate representation of the S6 prediction rows.
   Trace columns are ordinal, position, current input, emitted symbol
   and halt after the prediction. The remaining columns are public. */
#include "stark_internal.h"

enum { ORDINAL, POSITION, CURRENT, SYMBOL, HALT };
enum { ROW_VALUE, POSITION_VALUE, SYMBOL_VALUE, HALT_VALUE, FIRST, MORE, LIVE, FIXED };
enum { CONSTRAINTS = 8 };

void sp_rows(SpTrace *t, const uint8_t *p) {
  unsigned i;
  for (i = 0; i < SP_DOMAIN; i += 2, p += TRACE_STRIDE) {
    t->col[ORDINAL][i] = fp_uint(p[0]);
    t->col[POSITION][i] = fp_uint(p[1]);
    t->col[CURRENT][i] = fp_uint(p[2]*256u+p[3]);
    t->col[SYMBOL][i] = fp_uint(p[4]*256u+p[5]);
    t->col[HALT][i] = fp_uint(p[6]);
  }
}

static void public_row(Fp *v, const SpStatement *s, unsigned i) {
  unsigned n = s->output.length;
  unsigned symbol = i < n ? s->output.bytes[i] : i == n ? LOOKUP_STOP : 65535;
  v[ROW_VALUE] = fp_uint(i <= n ? s->address.row : 255);
  v[POSITION_VALUE] = fp_uint(i <= n ? i : 255);
  v[SYMBOL_VALUE] = fp_uint(symbol);
  v[HALT_VALUE] = fp_uint(i < n ? 0 : i == n ? 1 : 255);
  v[FIRST] = fp_uint(i == 0);
  v[MORE] = fp_uint(i < n);
  v[LIVE] = fp_uint(i <= n);
}

/* Multiplication by w^2 advances one trace row. MORE vanishes
   on the last slot, the only possible wrap to the first row. */
static void residuals(Fp *c, const SpTrace *t, unsigned i, const Fp *v, Fp token) {
  unsigned next = (i+2)%SP_DOMAIN;
  Fp one = fp_uint(1), p = t->col[POSITION][i], input = t->col[CURRENT][i];
  c[0] = fp_sub(t->col[ORDINAL][i],v[ROW_VALUE]);
  c[1] = fp_sub(p,v[POSITION_VALUE]);
  c[2] = fp_mul(v[FIRST],fp_sub(input,token));
  c[3] = fp_mul(v[MORE],fp_sub(t->col[CURRENT][next],t->col[SYMBOL][i]));
  c[4] = fp_mul(fp_sub(one,v[LIVE]),fp_sub(input,fp_uint(65535)));
  c[5] = fp_sub(t->col[SYMBOL][i],v[SYMBOL_VALUE]);
  c[6] = fp_sub(t->col[HALT][i],v[HALT_VALUE]);
  c[7] = fp_mul(v[MORE],fp_sub(fp_sub(t->col[POSITION][next],p),one));
}

/* A bad row cannot disappear in the random linear combination. */
int sp_air(const SpTrace *t, const SpStatement *s) {
  Fp v[FIXED], c[CONSTRAINTS], zero = fp_uint(0), token = fp_uint(s->address.token);
  unsigned i, j;
  for (i = 0; i < SP_N; i++) {
    public_row(v,s,i);
    residuals(c,t,2*i,v,token);
    for (j = 0; j < CONSTRAINTS; j++) if (!fp_equal(c[j],zero)) return 0;
  }
  return 1;
}

/* Return C(x) on the 64 points where Z(x) = x^64 - 1 = -2.
   Use public interpolants even on padding slots. */
void sp_composition(Fq *out, const SpWork *w, const SpStatement *s, Fq alpha) {
  Fp fixed[FIXED][SP_DOMAIN], v[FIXED], c[CONSTRAINTS];
  Fp token = fp_uint(s->address.token);
  unsigned i, j;
  for (i = 0; i < SP_N; i++) {
    public_row(v,s,i);
    for (j = 0; j < FIXED; j++) fixed[j][2*i] = v[j];
  }
  for (j = 0; j < FIXED; j++) sp_extend(fixed[j],&w->domain,0);
  for (i = 0; i < SP_N; i++) {
    Fq sum = {0};
    for (j = 0; j < FIXED; j++) v[j] = fixed[j][2*i+1];
    residuals(c,&w->trace,2*i+1,v,token);
    for (j = CONSTRAINTS; j > 0; j--) {
      sum = fq_mul(sum,alpha);
      sum.a = fp_add(sum.a,c[j-1]);
    }
    out[i] = sum;
  }
}

/* The two domains use one ordered list of field equations. At a trace
   point require each equality separately. At an odd point evaluate
   the composition on interpolants, including the public selectors. */
#include "forward_internal.h"

typedef struct {
  Fq alpha, value;
  int individual, ok;
} Equations;

static const Fp zero = {{0}};

static Fp integer(int32_t v) {
  if (!v) return zero;
  return v < 0 ? fp_sub(zero,fp_uint((uint32_t)-v)) : fp_uint((uint32_t)v);
}

static Fp times(Fp x, int32_t n) {
  if (!n) return zero;
  if (n == 1) return x;
  if (n == -1) return fp_sub(zero,x);
  return fp_mul(x,integer(n));
}

static Fp squares(const Fp *x, unsigned count) {
  Fp sum = zero;
  unsigned i;
  for (i = 0; i < count; i++) sum = fp_add(sum,fp_mul(x[i],x[i]));
  return sum;
}

static void require_equal(Equations *e, Fp a, Fp b) {
  if (e->individual) {
    if (!fp_equal(a,b)) e->ok = 0;
  } else {
    e->value = fq_mul(e->value,e->alpha);
    e->value.a = fp_add(e->value.a,fp_sub(a,b));
  }
}

/* Index only by the external statement. Feedback is constrained both
   by its signed embedding bits and by the preceding winner. */
static void fixed_row(FwWork *w, const FwStatement *s, unsigned p) {
  const RomBlock *b = &s->block;
  const LookupOutput *out = &s->public.output;
  const uint8_t *token = b->matrix[TOKEN];
  unsigned j = s->public.address.row, i, at = 2*p;
  Fp one = fp_uint(1);
  for (i = 0; i < FW_FIXED; i++) w->fixed[i][at] = zero;
  if (p > out->length) return;
  w->fixed[FW_LIVE][at] = one;
  w->fixed[FW_PULSE+p][at] = one;
  if (p == out->length) w->fixed[FW_LAST][at] = one;
  w->fixed[FW_POSITION][at] = fp_uint(p);
  w->fixed[FW_EXPECTED][at] = fp_uint(p == out->length ? LOOKUP_STOP : out->bytes[p]);
  if (!p) {
    w->fixed[FW_FIRST][at] = one;
    w->fixed[FW_EMBED][at] = integer(coefficient(token[2304+2*j]));
    w->fixed[FW_EMBED+7][at] = integer(coefficient(token[2305+2*j]));
  } else {
    for (i = 0; i < 9; i++)
      w->fixed[FW_EMBED+7+i][at] = integer(coefficient(token[9*out->bytes[p-1]+i]));
  }
  for (i = 0; i < 6; i++)
    w->fixed[FW_EMBED+1+i][at] = integer(coefficient(b->matrix[POSITION][6*p+i]));
}

static void linear(Equations *e, const FwStatement *s, const Fp *a, const Fp *f) {
  const RomBlock *b = &s->block;
  const uint8_t *const *m = b->matrix;
  unsigned j = s->public.address.row, start = j*b->slots, h = b->n*b->slots;
  Fp first = f[FW_FIRST], live = f[FW_LIVE], input, symbol = zero;
  unsigned i, q, k;

  require_equal(e,a[FW_J],times(live,(int32_t)j));
  require_equal(e,a[FW_POS],f[FW_POSITION]);
  input = fp_add(times(first,2*s->public.address.token),times(fp_sub(live,first),255));
  for (i = 0; i < 8; i++) input = fp_add(input,times(a[FW_X+8+i],1<<i));
  require_equal(e,times(a[FW_INPUT_WORD],2),input);
  require_equal(e,a[FW_SYMBOL],f[FW_EXPECTED]);
  require_equal(e,a[FW_HALT],f[FW_LAST]);
  require_equal(e,a[FW_CONTEXT],fp_add(a[FW_POS],live));
  for (i = 0; i < 16; i++) require_equal(e,a[FW_X+i],f[FW_EMBED+i]);

  /* The first two sums are at most 16. Their divisors are one. */
  require_equal(e,a[FW_D1],live);
  for (i = 0; i < 16; i++)
    require_equal(e,a[FW_N1+i],times(a[FW_X+i],coefficient(m[ATTN_NORM][i ? i+31 : j])));
  require_equal(e,a[FW_Q],times(a[FW_N1+7],coefficient(m[QUERY][0])));
  require_equal(e,a[FW_K],times(a[FW_N1],coefficient(m[KEY][j])));
  require_equal(e,a[FW_V],times(a[FW_N1],coefficient(m[VALUE][j])));
  require_equal(e,a[FW_HIGH],live);
  require_equal(e,a[FW_BEST],zero);
  require_equal(e,a[FW_PROJECT],times(a[FW_FIRST_V],coefficient(m[ATTN_OUTPUT][j])));
  for (i = 0; i < 16; i++)
    require_equal(e,a[FW_RESIDUAL+i],i ? a[FW_X+i] : fp_add(a[FW_X],a[FW_PROJECT]));
  require_equal(e,a[FW_D2],live);
  for (i = 0; i < 16; i++)
    require_equal(e,a[FW_N2+i],times(a[FW_RESIDUAL+i],coefficient(m[FFN_NORM][i ? i+31 : j])));

  /* All checked up coefficients are 1. Each gate depends on q alone.
     Its value is 3 minus 6 times the number of unequal position bits. */
  require_equal(e,a[FW_UP],times(a[FW_N2],coefficient(m[UP][start])));
  for (q = 0; q < SP_N; q++) {
    Fp gate = zero;
    if (q < b->slots)
      for (i = 0; i < 7; i++)
        gate = fp_add(gate,times(a[FW_N2+1+i],coefficient(m[GATE][7*q+i])));
    require_equal(e,a[FW_GATE+q],gate);
    require_equal(e,a[FW_CLAMP+q],times(f[FW_PULSE+q],6));
  }
  for (k = 0; k < 9; k++) {
    Fp sum = zero;
    for (q = 0; q < b->slots; q++)
      sum = fp_add(sum,times(a[FW_HIDDEN+q],coefficient(m[DOWN][k*h+start+q])));
    require_equal(e,a[FW_DOWN+k],sum);
  }

  /* Unit gains are enforced on all 64 lanes by rom_read_body.
     2/3 rounds to 1. Both signs of 1/2 round to zero. */
  require_equal(e,a[FW_D3],fp_add(times(live,2),first));
  require_equal(e,a[FW_N3],first);
  for (i = 1; i < 16; i++) require_equal(e,a[FW_N3+i],zero);
  for (i = 0; i <= LOOKUP_STOP; i++) {
    Fp logit = zero;
    for (k = 0; k < 9; k++)
      logit = fp_add(logit,times(a[FW_N3+16+k],coefficient(m[OUTPUT][9*i+k])));
    require_equal(e,a[FW_LOGITS+i],logit);
  }
  require_equal(e,a[FW_TOP],times(live,18));
  require_equal(e,a[FW_SECOND],times(live,14));
  for (k = 0; k < 9; k++)
    symbol = fp_add(symbol,times(fp_add(a[FW_N3+16+k],times(live,2)),1<<k));
  require_equal(e,times(a[FW_SYMBOL],4),symbol);
}

static void quadratic(Equations *e, const FwWork *w, unsigned at,
                      const Fp *a, const Fp *f) {
  const unsigned next = (at+2)%SP_DOMAIN;
  Fp one = fp_uint(1), more = fp_sub(f[FW_LIVE],f[FW_LAST]);
  Fp pad = fp_sub(one,f[FW_LIVE]), sum;
  unsigned i;
  require_equal(e,fp_mul(more,fp_sub(w->col[FW_INPUT_WORD][next],a[FW_SYMBOL])),zero);
  require_equal(e,fp_mul(more,fp_sub(fp_sub(w->col[FW_POS][next],a[FW_POS]),one)),zero);
  for (i = 0; i < 2; i++)
    require_equal(e,fp_mul(f[FW_FIRST],fp_sub(a[FW_FIRST_K+i],a[FW_K+i])),zero);
  for (i = 0; i < 2; i++)
    require_equal(e,fp_mul(more,fp_sub(w->col[FW_FIRST_K+i][next],a[FW_FIRST_K+i])),zero);
  for (i = 0; i < 2; i++) require_equal(e,fp_mul(pad,a[FW_FIRST_K+i]),zero);

  require_equal(e,a[FW_SUM1],squares(a+FW_X,16));
  require_equal(e,times(a[FW_SELF],8),fp_mul(a[FW_Q],a[FW_K]));
  require_equal(e,times(a[FW_HIGH],8),fp_mul(a[FW_Q],a[FW_FIRST_K]));
  sum = squares(a+FW_RESIDUAL,16);
  require_equal(e,a[FW_SUM2],sum);
  for (i = 0; i < SP_N; i++) {
    require_equal(e,times(a[FW_SILU+i],6),fp_mul(a[FW_GATE+i],a[FW_CLAMP+i]));
    require_equal(e,a[FW_HIDDEN+i],fp_mul(a[FW_UP],a[FW_SILU+i]));
  }
  require_equal(e,a[FW_SUM3],fp_add(sum,squares(a+FW_DOWN,9)));
  /* For d=3 the numerator is +/-6. For d=2 it is +/-3.
     Both magnitudes round to 2. This identity includes padding. */
  for (i = 0; i < 9; i++)
    require_equal(e,times(a[FW_N3+16+i],3),
                  fp_mul(fp_sub(fp_uint(4),a[FW_D3]),a[FW_DOWN+i]));
}

static int evaluate(const FwWork *w, const FwStatement *s, unsigned at, Fq alpha, Fq *out) {
  Fp a[FW_COLS], f[FW_FIXED];
  Equations e = {0};
  unsigned i;
  for (i = 0; i < FW_COLS; i++) a[i] = w->col[i][at];
  for (i = 0; i < FW_FIXED; i++) f[i] = w->fixed[i][at];
  e.individual = out == NULL;
  e.ok = 1;
  e.alpha = alpha;
  linear(&e,s,a,f);
  quadratic(&e,w,at,a,f);
  if (out) *out = e.value;
  return e.ok;
}

/* These comparisons use the complete even openings. The algebraic
   equations constrain the same integers before any acceptance. */
static int ordered(const int32_t *r, unsigned p) {
  const unsigned sums[] = {FW_SUM1, FW_SUM2, FW_SUM3};
  int32_t top = -19, second = -19, winner = -1;
  unsigned i;
  for (i = 0; i < 3; i++) {
    int32_t sum = r[sums[i]], d = r[sums[i]+1];
    if (sum < 1 || sum > 335 || d < 1 || d > 3 ||
        64*(d-1)*(d-1) >= sum || sum > 64*d*d) return 0;
  }
  if (r[FW_BEST] || r[FW_HIGH] != 1 || r[FW_SELF] != (p ? 0 : 1)) return 0;
  for (i = 0; i <= LOOKUP_STOP; i++) {
    int32_t x = r[FW_LOGITS+i];
    if (x < -18 || x > 18) return 0;
    if (x > top) { second = top; top = x; winner = (int32_t)i; }
    else if (x > second) second = x;
  }
  return top > second && r[FW_TOP] == top && r[FW_SECOND] == second &&
         r[FW_SYMBOL] == winner;
}

int fw_rows(FwWork *w, const FwStatement *s, const uint8_t *rows) {
  Fq unused = {0};
  unsigned p, j;
  for (p = 0; p < SP_N; p++) {
    int32_t r[FW_COLS];
    fixed_row(w,s,p);
    for (j = 0; j < FW_COLS; j++, rows += 2) {
      int32_t word = (int32_t)rom_word(rows);
      if (j != FW_INPUT_WORD && word >= 32768) word -= 65536;
      if (p > s->public.output.length && word) return 0;
      r[j] = word;
      w->col[j][2*p] = integer(word);
    }
    if (p <= s->public.output.length && !ordered(r,p)) return 0;
  }
  for (p = 0; p < SP_N; p++)
    if (!evaluate(w,s,2*p,unused,NULL)) return 0;
  return 1;
}

void fw_composition(FwWork *w, const FwStatement *s, Fq alpha, Fq *composition) {
  unsigned j;
  for (j = 0; j < FW_FIXED; j++) sp_extend(w->fixed[j],&w->domain,0);
  for (j = 0; j < SP_N; j++) evaluate(w,s,2*j+1,alpha,composition+j);
}

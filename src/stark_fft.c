/* Evaluation points are w^i. The trace uses the even i.
   Every size and every power index below is fixed by the profile. */
#include "stark_internal.h"
#include <string.h>

int sp_domain(SpDomain *d) {
  Fp one = fp_uint(1), w = fp_uint(3), odd = one;
  unsigned i;
  /* (p-1)/128 = (2^59+17) * 2^185. */
  for (i = 0; i <= 59; i++) {
    if (!i || i == 4 || i == 59) odd = fp_mul(odd,w);
    w = fp_mul(w,w);
  }
  w = odd;
  for (i = 0; i < 185; i++) w = fp_mul(w,w);
  d->w[0] = one;
  for (i = 1; i < SP_DOMAIN; i++) d->w[i] = fp_mul(d->w[i-1],w);
  return fp_equal(d->w[SP_N],fp_sub(fp_uint(0),one)) &&
         fp_equal(fp_mul(d->w[SP_DOMAIN-1],w),one);
}

static void transform(Fp *v, unsigned n, const SpDomain *d, int inverse) {
  unsigned i, j = 0, width;
  Fp scale = d->w[0];
  for (i = 1; i < n; i++) {
    unsigned bit = n/2;
    while (j & bit) {
      j ^= bit;
      bit /= 2;
    }
    j ^= bit;
    if (i < j) {
      Fp a = v[j];
      v[j] = v[i];
      v[i] = a;
    }
  }
  for (width = 2; width <= n; width *= 2) {
    unsigned half = width/2, step = SP_DOMAIN/width;
    if (inverse) scale = fp_mul(scale,fp_half());
    for (i = 0; i < n; i += width) {
      for (j = 0; j < half; j++) {
        unsigned k = j*step;
        Fp a = v[i+j], b;
        if (inverse && k) k = SP_DOMAIN-k;
        b = fp_mul(v[i+j+half],d->w[k]);
        v[i+j] = fp_add(a,b);
        v[i+j+half] = fp_sub(a,b);
      }
    }
  }
  if (inverse) for (i = 0; i < n; i++) v[i] = fp_mul(v[i],scale);
}

/* Interpolate one coset. Change variable by w or 1/w and evaluate
   the other coset. The input can start on either half of the domain. */
void sp_extend(Fp *v, const SpDomain *d, unsigned known) {
  Fp a[SP_N];
  unsigned i;
  for (i = 0; i < SP_N; i++) a[i] = v[2*i+known];
  transform(a,SP_N,d,1);
  for (i = 1; i < SP_N; i++) a[i] = fp_mul(a[i],d->w[known ? SP_DOMAIN-i : i]);
  transform(a,SP_N,d,0);
  for (i = 0; i < SP_N; i++) v[2*i+1-known] = a[i];
}

/* All openings are available. Check the exact bound before batching. */
int sp_degree(const Fp *v, const SpDomain *d, unsigned limit) {
  Fp a[SP_DOMAIN], zero = fp_uint(0);
  unsigned i;
  memcpy(a,v,sizeof a);
  transform(a,SP_DOMAIN,d,1);
  for (i = limit; i < SP_DOMAIN; i++) if (!fp_equal(a[i],zero)) return 0;
  return 1;
}

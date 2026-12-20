/* p = 15*2^27+1. H is the order-4096 group. D is an odd coset of
   order 32768, disjoint from H. Index all powers by a 65536th root. */
#include "zk_internal.h"

static Zp power(Zp x, unsigned e) {
  Zp y = 1;
  while (e) {
    if (e&1) y = zp_mul(y,x);
    x = zp_mul(x,x);
    e >>= 1;
  }
  return y;
}

int z_domain(ZDomain *d) {
  unsigned i;
  Zp g = power(31,(Z_P-1)/(2*Z_N));
  d->root[0] = 1;
  for (i = 1; i < 2*Z_N; i++) d->root[i] = zp_mul(d->root[i-1],g);
  return d->root[Z_N] == Z_P-1 && zp_mul(d->root[2*Z_N-1],g) == 1;
}

static void fft(const ZDomain *d, Zp *v, unsigned n, int inverse) {
  unsigned i, j, half;
  for (i = 1, j = 0; i < n; i++) {
    unsigned bit = n/2;
    while (j&bit) { j ^= bit; bit >>= 1; }
    j ^= bit;
    if (i < j) { Zp t = v[i]; v[i] = v[j]; v[j] = t; }
  }
  for (half = 1; half < n; half *= 2) {
    unsigned step = Z_N/half;
    if (inverse) step = 2*Z_N-step;
    for (i = 0; i < n; i += 2*half) {
      for (j = 0; j < half; j++) {
        Zp u = v[i+j], w = zp_mul(v[i+j+half],d->root[j*step%(2*Z_N)]);
        v[i+j] = zp_add(u,w);
        v[i+j+half] = zp_sub(u,w);
      }
    }
  }
  if (inverse) {
    Zp scale = power(n,Z_P-2);
    for (i = 0; i < n; i++) v[i] = zp_mul(v[i],scale);
  }
}

/* The shift stays fixed when taking every second or fourth point. */
void z_evaluate(const ZDomain *d, Zp *v, unsigned n) {
  unsigned i;
  for (i = 0; i < n; i++) v[i] = zp_mul(v[i],d->root[i]);
  fft(d,v,n,0);
}

void z_interpolate(const ZDomain *d, Zp *v, unsigned n) {
  unsigned i;
  fft(d,v,n,1);
  for (i = 1; i < n; i++) v[i] = zp_mul(v[i],d->root[2*Z_N-i]);
}

void z_extend(const ZDomain *d, Zp *v) {
  fft(d,v,Z_K,1);
  memset(v+Z_K,0,(Z_N-Z_K)*sizeof *v);
  z_evaluate(d,v,Z_N);
}

int z_low_degree(const Zp coefficients[2*Z_K]) {
  unsigned i;
  for (i = Z_K; i < 2*Z_K; i++) if (coefficients[i]) return 0;
  return 1;
}

/* All pairs of the blinded batch are available. Fold f(x), f(-x)
   to even(x^2) + coin * odd(x^2), then require a constant. */
int z_fold(const ZDomain *d, Zp *v, const Zp *coin) {
  const Zp half = (Z_P+1)/2;
  unsigned r, i;
  for (r = 0; r < Z_LOG; r++) {
    unsigned m = Z_K>>r;
    for (i = 0; i < m; i++) {
      unsigned power_index = (1+i*(Z_N/Z_K))<<r;
      Zp inv = d->root[2*Z_N-power_index];
      Zp a = v[i], b = v[m+i];
      Zp odd = zp_mul(zp_sub(a,b),inv);
      v[i] = zp_mul(half,zp_add(zp_add(a,b),zp_mul(coin[r],odd)));
    }
  }
  return v[0] == v[1];
}

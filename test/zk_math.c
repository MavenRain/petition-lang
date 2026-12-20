#include "zk_internal.h"
#include <stdio.h>

static unsigned checks;
#define MUST(expr) do { if (!(expr)) { \
  fprintf(stderr,"S13 arithmetic line %d, %s\n",__LINE__,#expr); exit(1); \
} checks++; } while (0)

static ZDomain d;
static Zp a[Z_N], b[Z_N];

static Zp horner(const Zp *v, unsigned n, Zp x) {
  uint64_t y = 0;
  while (n) y = (y*x+v[--n])%Z_P;
  return (Zp)y;
}

static void domains(void) {
  unsigned i, n;
  MUST(z_domain(&d));
  MUST(zp_mul(Z_P-1,Z_P-1) == 1);
  MUST(zp_add(Z_P-1,Z_P-1) == Z_P-2);
  MUST(zp_sub(1,Z_P-1) == 2);
  for (n = 2*Z_K; n <= Z_N; n *= 2) {
    for (i = 0; i < n; i++) a[i] = b[i] = Z_P-1-i*i;
    z_evaluate(&d,b,n);
    for (i = 0; i < n; i += 367)
      MUST(b[i] == horner(a,n,d.root[1+2*i*(Z_N/n)]));
    z_interpolate(&d,b,n);
    MUST(!memcmp(a,b,n*sizeof *a));
  }
  for (i = 0; i < Z_K; i++)
    b[i] = horner(a,71,d.root[2*i*(Z_N/Z_K)]);
  z_extend(&d,b);
  for (i = 0; i < Z_N; i++)
    MUST(b[i] == horner(a,71,d.root[1+2*i]));
}

static void folds(void) {
  Zp coins[Z_LOG], expected;
  unsigned i, m, round;
  for (i = 0; i < Z_LOG; i++) coins[i] = 3+5*i;
  for (i = 0; i < Z_K; i++) a[i] = b[i] = i+7;
  for (i = Z_K; i < 2*Z_K; i++) a[i] = 0;
  for (m = Z_K, round = 0; m > 1; m /= 2, round++) {
    for (i = 0; i < m/2; i++)
      b[i] = (Zp)((b[2*i]+(uint64_t)coins[round]*b[2*i+1])%Z_P);
  }
  expected = b[0];
  z_evaluate(&d,a,2*Z_K);
  MUST(z_fold(&d,a,coins) && a[0] == expected);
  memset(a,0,sizeof a);
  a[Z_K] = 1;
  z_evaluate(&d,a,2*Z_K);
  MUST(!z_fold(&d,a,coins));
}

static void degree(void) {
  /* PTZ3 checks all high coefficients of the interpolant. */
  unsigned i;
  memset(a,0,sizeof a);
  a[Z_K-1] = 1;
  MUST(z_low_degree(a));
  for (i = Z_K; i < 2*Z_K; i++) {
    a[i] = Z_P-1;
    MUST(!z_low_degree(a));
    a[i] = 0;
  }
  z_evaluate(&d,a,2*Z_K);
  z_interpolate(&d,a,2*Z_K);
  MUST(z_low_degree(a));
  /* A degree K+1 polynomial can cancel under one fold coin; z_low_degree catches it. */
  {
    Zp coins[Z_LOG];
    for (i = 0; i < Z_LOG; i++) coins[i] = 3+5*i;
    memset(a,0,sizeof a);
    a[Z_K] = zp_sub(0,coins[0]);
    a[Z_K+1] = 1;
    memcpy(b,a,2*Z_K*sizeof *b);
    z_evaluate(&d,b,2*Z_K);
    MUST(z_fold(&d,b,coins));
    z_evaluate(&d,a,2*Z_K);
    z_interpolate(&d,a,2*Z_K);
    MUST(!z_low_degree(a));
  }
}

int main(void) {
  domains();
  folds();
  degree();
  printf("PTZ field, degree and FRI: %u checks\n",checks);
  return 0;
}

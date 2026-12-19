/* The STARK prime p = 2^251 + 17*2^192 + 1. Store x R mod p,
   with R = 2^256 and eight little-endian limbs. Use uint64_t for
   products so the same code works on TinyCC and Clang. */
#include "stark_internal.h"

static const Fp modulus = {{1,0,0,0,0,0,17,0x08000000}};

/* With B=2^64, B^4 = -544 B^3 - 32 modulo p. Reduce its square
   and add p. Borrow once at each negative 64-bit coefficient. */
#define D UINT64_C(544)
#define WORD(x) (uint32_t)(x), (uint32_t)((x)>>32)
static const Fp r2 = {{
  WORD(1025-32*D*D*D*D), WORD(32*D*D*D-1), WORD(UINT64_C(0)-32*D*D),
  WORD((UINT64_C(1)<<59)+16+64*D-D*D*D*D*D)
}};
#undef WORD
#undef D

static int less(Fp a, Fp b) {
  int i;
  for (i = 7; i >= 0; i--)
    if (a.limb[i] != b.limb[i]) return a.limb[i] < b.limb[i];
  return 0;
}

int fp_equal(Fp x, Fp y) {
  unsigned i;
  for (i = 0; i < 8; i++) if (x.limb[i] != y.limb[i]) return 0;
  return 1;
}

/* Both arguments are below 2p and selected so the result fits. */
static Fp add_words(Fp x, Fp y) {
  uint64_t carry = 0;
  unsigned i;
  for (i = 0; i < 8; i++) {
    carry += (uint64_t)x.limb[i]+y.limb[i];
    x.limb[i] = (uint32_t)carry;
    carry >>= 32;
  }
  return x;
}

static Fp subtract_words(Fp x, Fp y) {
  uint64_t borrow = 0;
  unsigned i;
  for (i = 0; i < 8; i++) {
    uint64_t b = (uint64_t)y.limb[i]+borrow;
    borrow = x.limb[i] < b;
    x.limb[i] = (uint32_t)((uint64_t)x.limb[i]-b);
  }
  return x;
}

Fp fp_add(Fp x, Fp y) {
  Fp sum = add_words(x,y);
  if (!less(sum,modulus)) sum = subtract_words(sum,modulus);
  return sum;
}

Fp fp_sub(Fp x, Fp y) {
  if (less(x,y)) x = add_words(x,modulus);
  return subtract_words(x,y);
}

/* One word times eight words plus an accumulator. Each inner sum
   is at most (2^32-1)^2 + 2*(2^32-1) = 2^64-1. For both calls the
   total is below p^2 + R p < R^2, so carry ends within t[15]. */
static void accumulate(uint32_t *t, uint32_t m, const Fp *a) {
  uint64_t carry = 0;
  unsigned i;
  for (i = 0; i < 8; i++) {
    carry += (uint64_t)m*a->limb[i]+t[i];
    t[i] = (uint32_t)carry;
    carry >>= 32;
  }
  while (carry) {
    carry += t[i];
    t[i++] = (uint32_t)carry;
    carry >>= 32;
  }
}

Fp fp_mul(Fp x, Fp y) {
  uint32_t t[16] = {0};
  unsigned i;
  for (i = 0; i < 8; i++) accumulate(t+i,x.limb[i],&y);
  /* p has low word 1. Add the multiple which cancels each low
     word in turn. Division by R then leaves a value below 2p. */
  for (i = 0; i < 8; i++) accumulate(t+i,0u-t[i],&modulus);
  for (i = 0; i < 8; i++) x.limb[i] = t[i+8];
  if (!less(x,modulus)) x = subtract_words(x,modulus);
  return x;
}

Fp fp_uint(uint32_t n) {
  Fp x = {{0}};
  x.limb[0] = n;
  return fp_mul(x,r2);
}

Fp fp_half(void) {
  /* R/2 - 15p. */
  static const Fp half = {{0xfffffff1,0xffffffff,0xffffffff,0xffffffff,
                            0xffffffff,0xffffffff,0xffffff00,0x07ffffff}};
  return half;
}

int fp_read(Fp *x, const uint8_t *p) {
  Fp a;
  unsigned i;
  for (i = 0; i < 8; i++, p += 4)
    a.limb[7-i] = ((uint32_t)p[0]<<24) | ((uint32_t)p[1]<<16) | ((uint32_t)p[2]<<8) | p[3];
  if (!less(a,modulus)) return 0;
  *x = fp_mul(a,r2);
  return 1;
}

void fp_write(uint8_t *p, Fp x) {
  static const Fp raw_one = {{1,0,0,0,0,0,0,0}};
  unsigned i;
  x = fp_mul(x,raw_one);
  for (i = 0; i < 32; i++) p[i] = (uint8_t)(x.limb[7-i/4]>>(24-8*(i%4)));
}

Fq fq_add(Fq x, Fq y) {
  x.a = fp_add(x.a,y.a);
  x.b = fp_add(x.b,y.b);
  return x;
}

Fq fq_sub(Fq x, Fq y) {
  x.a = fp_sub(x.a,y.a);
  x.b = fp_sub(x.b,y.b);
  return x;
}

Fq fq_mul(Fq x, Fq y) {
  Fp ac = fp_mul(x.a,y.a), bd = fp_mul(x.b,y.b);
  Fp both = fp_mul(fp_add(x.a,x.b),fp_add(y.a,y.b));
  x.a = fp_add(ac,fp_add(bd,fp_add(bd,bd)));
  x.b = fp_sub(both,fp_add(ac,bd));
  return x;
}

Fq fq_scale(Fq x, Fp y) {
  x.a = fp_mul(x.a,y);
  x.b = fp_mul(x.b,y);
  return x;
}

int fq_equal(Fq x, Fq y) {
  return fp_equal(x.a,y.a) && fp_equal(x.b,y.b);
}

int fq_read(Fq *x, const uint8_t *p) {
  return fp_read(&x->a,p) && fp_read(&x->b,p+32);
}

void fq_write(uint8_t *p, Fq x) {
  fp_write(p,x.a);
  fp_write(p+32,x.b);
}

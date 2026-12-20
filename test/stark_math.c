/* Independent checks on canonical big-endian integers and the permutation.
   The integer oracle uses byte arithmetic. It has no Montgomery constants. */
#include "stark_internal.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static unsigned checks;
#define TEST(x) do { checks++; if (!(x)) { \
  fprintf(stderr,"field test line %d: %s\n",__LINE__,#x); exit(1); \
} } while (0)

typedef struct { uint8_t b[32]; } Number;
static const Number prime = {{8,0,0,0,0,0,0,17,0,0,0,0,0,0,0,0,
                              0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1}};

static Number subtract(Number x, Number y) {
  int i, borrow = 0;
  for (i = 31; i >= 0; i--) {
    int z = x.b[i] - y.b[i] - borrow;
    x.b[i] = (uint8_t)z;
    borrow = z < 0;
  }
  TEST(!borrow);
  return x;
}

static Number plus(Number x, Number y) {
  int i;
  unsigned carry = 0;
  for (i = 31; i >= 0; i--) {
    unsigned z = x.b[i] + (unsigned)y.b[i] + carry;
    x.b[i] = (uint8_t)z;
    carry = z >> 8;
  }
  TEST(!carry);
  return memcmp(x.b,prime.b,32) < 0 ? x : subtract(x,prime);
}

static Number product(Number x, Number y) {
  Number result = {{0}};
  unsigned i, bit;
  for (i = 0; i < 32; i++) {
    for (bit = 128; bit; bit >>= 1) {
      result = plus(result,result);
      if (y.b[i] & bit) result = plus(result,x);
    }
  }
  return result;
}

static void equals(Fp x, Number n) {
  uint8_t raw[32];
  fp_write(raw,x);
  TEST(!memcmp(raw,n.b,32));
}

static void arithmetic(void) {
  Number a = {{0}}, b = {{0}}, one = {{0}}, t;
  uint32_t state = 371;
  Fp x, y;
  Fq z, w;
  unsigned i, j;
  one.b[31] = 1;
  TEST(!fp_read(&x,prime.b));
  t = prime;
  t.b[31]++;
  TEST(!fp_read(&x,t.b));
  memset(t.b,255,32);
  TEST(!fp_read(&x,t.b));
  equals(fp_uint(0),a);
  equals(fp_uint(1),one);
  t = subtract(prime,one);
  TEST(fp_read(&x,t.b));
  equals(fp_mul(x,x),one);
  equals(fp_sub(fp_uint(0),fp_uint(1)),t);
  equals(fp_add(x,fp_uint(1)),a);
  equals(fp_mul(fp_half(),fp_uint(2)),one);
  z.a = fp_uint(0);
  z.b = fp_uint(1);
  z = fq_mul(z,z);
  TEST(fp_equal(z.a,fp_uint(3)) && fp_equal(z.b,fp_uint(0)));
  for (i = 0; i < 256; i++) {
    for (j = 0; j < 32; j++) {
      state = state * 1664525u + 1013904223u;
      a.b[j] = (uint8_t)(state >> 16);
      b.b[j] = (uint8_t)(state >> 24);
    }
    a.b[0] &= 7;
    b.b[0] &= 7;
    if (i < 32) {
      memset(a.b,255,32);
      memset(b.b,0,32);
      memset(a.b,0,i+1);
      b.b[i] = 1;
    }
    TEST(fp_read(&x,a.b) && fp_read(&y,b.b));
    equals(x,a);
    equals(y,b);
    equals(fp_add(x,y),plus(a,b));
    equals(fp_sub(x,y),plus(a,subtract(prime,b)));
    equals(fp_mul(x,y),product(a,b));
    z.a = x;
    z.b = y;
    z = fq_mul(z,z);
    t = product(b,b);
    equals(z.a,plus(product(a,a),plus(t,plus(t,t))));
    equals(z.b,product(a,plus(b,b)));
    /* Distinct operands: (x + y u)(y + x u) = 4xy + (x^2 + y^2) u. */
    z.a = x;
    z.b = y;
    w.a = y;
    w.b = x;
    z = fq_mul(z,w);
    t = product(a,b);
    equals(z.a,plus(plus(t,t),plus(t,t)));
    equals(z.b,plus(product(a,a),product(b,b)));
  }
}

#include "stark_hash_oracle.h"

static void reference_xof(uint8_t *out, size_t n, unsigned tag,
                          const uint8_t *a, size_t na, const uint8_t *b, size_t nb) {
  uint64_t state[25] = {0};
  uint8_t message[384] = {0};
  size_t end = 13+na+nb, size = end+96-end%96, i;
  TEST(size <= sizeof message);
  memcpy(message,"PTS\1",4);
  message[4] = (uint8_t)tag;
  ref_size(message+5,na);
  if (na) memcpy(message+9,a,na);
  ref_size(message+9+na,nb);
  if (nb) memcpy(message+13+na,b,nb);
  message[end] = 1;
  message[size-1] |= 128;
  for (i = 0; i < size; i++) {
    state[(i%96)/8] ^= (uint64_t)message[i]<<(8*(i%8));
    if (i%96 == 95) reference_permute(state);
  }
  for (i = 0; i < n; i++) {
    if (i && !(i%96)) reference_permute(state);
    out[i] = (uint8_t)(state[(i%96)/8]>>(8*(i%8)));
  }
}

static void hashing(void) {
  static const unsigned sizes[] = {0,1,8,81,82,83,84,94,95,96,97,178,179,180,300};
  static const unsigned xof_in[] = {0,82,83,84,178,179,180};
  static const unsigned xof_out[] = {0,1,95,96,97,112,192,193};
  uint8_t input[300], expected[96], xof_exp[194], xof_act[194];
  uint64_t lanes[25] = {0};
  StarkDigest actual, alternate;
  unsigned i, j;
  reference_permute(lanes);
  TEST(lanes[0] == UINT64_C(0xf1258f7940e1dde7));
  TEST(lanes[1] == UINT64_C(0x84d5ccf933c0478a));
  for (j = 0; j < sizeof input; j++) input[j] = (uint8_t)(23*j);
  for (i = 0; i < sizeof sizes/sizeof sizes[0]; i++) {
    for (j = 1; j <= 6; j++) {
      unsigned n = sizes[i], k = n/3;
      reference_hash(expected,j,input,k,input+k,n-k);
      sp_hash(&actual,j,input,k,input+k,n-k);
      TEST(!memcmp(actual.bytes,expected,96));
      sp_hash(&alternate,j+1,input,k,input+k,n-k);
      TEST(memcmp(actual.bytes,alternate.bytes,96));
      if (n) {
        sp_hash(&alternate,j,input,n,NULL,0);
        TEST(memcmp(actual.bytes,alternate.bytes,96));
      }
    }
  }
  for (i = 0; i < sizeof xof_in/sizeof xof_in[0]; i++) {
    unsigned n = xof_in[i], k = n/2;
    for (j = 0; j < sizeof xof_out/sizeof xof_out[0]; j++) {
      unsigned m = xof_out[j];
      memset(xof_act,0xa5,sizeof xof_act);
      reference_xof(xof_exp,m,48,input,k,input+k,n-k);
      sp_xof(xof_act,m,48,input,k,input+k,n-k);
      TEST((!m || !memcmp(xof_act,xof_exp,m)) && xof_act[m] == 0xa5);
      memset(xof_act,0xa5,sizeof xof_act);
      reference_xof(xof_exp,m,49,input,n,NULL,0);
      sp_xof(xof_act,m,49,input,n,NULL,0);
      TEST((!m || !memcmp(xof_act,xof_exp,m)) && xof_act[m] == 0xa5);
      memset(xof_act,0xa5,sizeof xof_act);
      reference_xof(xof_exp,m,50,NULL,0,input,n);
      sp_xof(xof_act,m,50,NULL,0,input,n);
      TEST((!m || !memcmp(xof_act,xof_exp,m)) && xof_act[m] == 0xa5);
    }
  }
  memset(xof_act,0xa5,sizeof xof_act);
  reference_xof(xof_exp,112,51,NULL,0,NULL,0);
  sp_xof(xof_act,112,51,NULL,0,NULL,0);
  TEST(!memcmp(xof_act,xof_exp,112) && xof_act[112] == 0xa5);
}

int main(void) {
  arithmetic();
  hashing();
  printf("S9 arithmetic and hash checks=%u field_pairs=256 hash_cases=90\n",checks);
  return 0;
}

/* FIPS 202 algorithms 1 through 7, checked on the production substeps.
   The composition argument and its assumptions are in docs/LIVE.md. */
#include "stark_internal.h"
#include "keccak_round.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void require(int ok, int line) {
  if (!ok) {
    fprintf(stderr,"Keccak implementation mismatch on line %d\n",line);
    exit(1);
  }
}
#define CHECK(x) require((x),__LINE__)

/* Derive the coordinates and rotations by walking the FIPS recurrence.
   Apply theta to a basis vector by listing its affected bits, then
   scatter those bits individually. No production map or rotate helper. */
static void linear(void) {
  unsigned rot[25] = {0}, x = 1, y = 0, i, j, k;
  for (i = 0; i < 24; i++) {
    unsigned next = (2*x+3*y)%5;
    rot[5*y+x] = ((i+1)*(i+2)/2)%64;
    x = y;
    y = next;
  }
  for (k = 0; k < 1600; k++) {
    uint64_t expected[25] = {0}, actual[25] = {0};
    KeccakWork w;
    unsigned lane = k/64, bit = k%64;
    actual[lane] = UINT64_C(1)<<bit;
    keccak_linear(actual,&w);
    for (j = 0; j < 25; j++) {
      unsigned dest = j/5+5*((2*(j%5)+3*(j/5))%5);
      if (lane == j || lane%5 == (j+4)%5)
        expected[dest] ^= UINT64_C(1)<<((bit+rot[j])%64);
      if (lane%5 == (j+1)%5)
        expected[dest] ^= UINT64_C(1)<<((bit+1+rot[j])%64);
    }
    CHECK(!memcmp(actual,expected,sizeof actual));
  }
}

/* Give each bit position and row all 32 possible inputs. Adjacent rows
   and bit positions have different values. Chi acts on five bits. */
static void nonlinear(void) {
  unsigned pattern, b, j, x;
  for (pattern = 0; pattern < 32; pattern++) {
    uint64_t initial[25] = {0}, expected[25] = {0};
    KeccakWork w;
    for (j = 0; j < 5; j++)
      for (b = 0; b < 64; b++) {
        unsigned u = (pattern+9*j+13*b)%32;
        for (x = 0; x < 5; x++) {
          unsigned a = (u>>x)&1, next = (u>>((x+1)%5))&1, last = (u>>((x+2)%5))&1;
          initial[5*j+x] |= (uint64_t)a<<b;
          expected[5*j+x] |= (uint64_t)(a != (!next && last))<<b;
        }
      }
    keccak_chi(initial,&w);
    CHECK(!memcmp(initial,expected,sizeof expected));
  }
}

static void constants(void) {
  unsigned i, j, state = 1;
  for (i = 0; i < 24; i++) {
    uint64_t word = 0;
    for (j = 0; j < 7; j++) {
      if (state&1) word |= UINT64_C(1)<<((1u<<j)-1);
      state = ((state<<1) ^ (state&128 ? 0x71u : 0u))&255;
    }
    CHECK(keccak_iota(i) == word);
  }
}

/* NIST SHA3-512_Msg0, page 37, after permutation. This tests the
   permutation with the SHA3-512 rate and suffix for this vector only. */
static void example(void) {
  static const uint64_t expected[25] = {
    UINT64_C(0xc59a3aa2cc739fa6),UINT64_C(0x6e755a18dc67b5c8),UINT64_C(0x5958e24f1682c997),
    UINT64_C(0xa6805c47c1dcd1e0),UINT64_C(0x4cf9f5f13a12b215),UINT64_C(0x58c53a2c40e9e311),
    UINT64_C(0xe3d3b6959d1900f5),UINT64_C(0x26cd1d2886857501),UINT64_C(0xb8538fe7b8c54b36),
    UINT64_C(0x00ad9fdef4a7dd23),UINT64_C(0x0cea9f9f2fb77de6),UINT64_C(0xc5ad765af1fec9e3),
    UINT64_C(0x65fb8711fd2eeb85),UINT64_C(0xe367513173a2c9f9),UINT64_C(0x07d422a3b668fa14),
    UINT64_C(0x888ceccd2a505d01),UINT64_C(0x0946d0ce84774f5c),UINT64_C(0x564b48964a1535bb),
    UINT64_C(0xcd7a60887c41d325),UINT64_C(0x9edf5eae9bc9c2e4),UINT64_C(0x1826a255fbd02aea),
    UINT64_C(0x2b3e436049d2119e),UINT64_C(0x76970973a445e00e),UINT64_C(0x19a89bdb39e75ddd),
    UINT64_C(0xeed7a5a703b94cd5)
  };
  uint64_t a[25] = {6};
  a[8] = UINT64_C(1)<<63;
  sp_permute(a);
  CHECK(!memcmp(a,expected,sizeof expected));
}

int main(void) {
  linear();
  nonlinear();
  constants();
  example();
  puts("Keccak-f[1600] 1600 basis vectors, 32 chi rows, 24 constants, NIST example OK");
  return 0;
}

/* FIPS 202 step mappings used by sp_permute and the direct step checks.
   Keep the working words together so the caller can erase them once. */
#ifndef PETITION_KECCAK_ROUND_H
#define PETITION_KECCAK_ROUND_H
#include <stdint.h>

typedef struct { uint64_t c[5], v, old; } KeccakWork;

static inline uint64_t keccak_rotate(uint64_t x, unsigned k) {
  return (x<<k) | (x>>(64-k));
}

static inline void keccak_linear(uint64_t a[25], KeccakWork *w) {
  static const unsigned to[] = {10,7,11,17,18,3,5,16,8,21,24,4,15,23,19,13,12,2,20,14,22,9,6,1};
  static const unsigned rho[] = {1,3,6,10,15,21,28,36,45,55,2,14,27,41,56,8,25,43,62,18,39,61,20,44};
  unsigned i, j;
  for (i = 0; i < 5; i++) w->c[i] = a[i]^a[i+5]^a[i+10]^a[i+15]^a[i+20];
  for (i = 0; i < 5; i++) {
    w->v = w->c[(i+4)%5] ^ keccak_rotate(w->c[(i+1)%5],1);
    for (j = i; j < 25; j += 5) a[j] ^= w->v;
  }
  w->v = a[1];
  for (i = 0; i < 24; i++) {
    w->old = a[to[i]];
    a[to[i]] = keccak_rotate(w->v,rho[i]);
    w->v = w->old;
  }
}

static inline void keccak_chi(uint64_t a[25], KeccakWork *w) {
  unsigned i, j;
  for (j = 0; j < 25; j += 5) {
    for (i = 0; i < 5; i++) w->c[i] = a[j+i];
    for (i = 0; i < 5; i++) a[j+i] = w->c[i] ^ (~w->c[(i+1)%5] & w->c[(i+2)%5]);
  }
}

static inline uint64_t keccak_iota(unsigned round) {
  static const uint64_t rc[24] = {
    UINT64_C(0x0000000000000001), UINT64_C(0x0000000000008082),
    UINT64_C(0x800000000000808a), UINT64_C(0x8000000080008000),
    UINT64_C(0x000000000000808b), UINT64_C(0x0000000080000001),
    UINT64_C(0x8000000080008081), UINT64_C(0x8000000000008009),
    UINT64_C(0x000000000000008a), UINT64_C(0x0000000000000088),
    UINT64_C(0x0000000080008009), UINT64_C(0x000000008000000a),
    UINT64_C(0x000000008000808b), UINT64_C(0x800000000000008b),
    UINT64_C(0x8000000000008089), UINT64_C(0x8000000000008003),
    UINT64_C(0x8000000000008002), UINT64_C(0x8000000000000080),
    UINT64_C(0x000000000000800a), UINT64_C(0x800000008000000a),
    UINT64_C(0x8000000080008081), UINT64_C(0x8000000000008080),
    UINT64_C(0x0000000080000001), UINT64_C(0x8000000080008008)
  };
  return rc[round];
}
#endif

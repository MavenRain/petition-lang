/* A second Keccak-f[1600] calculation for the test programs only.
   Generate iota and rho in place of the tables in the host. */
#ifndef PETITION_HASH_ORACLE_H
#define PETITION_HASH_ORACLE_H
#include <stdint.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

static uint64_t turn64(uint64_t x, unsigned n) {
  return n ? (x >> (64-n)) | (x << n) : x;
}

static void reference_permute(uint64_t a[25]) {
  unsigned round, x, y, j, lfsr = 1;
  for (round = 0; round < 24; round++) {
    uint64_t b[25], column[5] = {0};
    for (j = 0; j < 25; j++) column[j%5] ^= a[j];
    for (j = 0; j < 25; j++)
      a[j] ^= column[(j+4)%5] ^ turn64(column[(j+1)%5],1);
    b[0] = a[0];
    x = 1;
    y = 0;
    for (j = 0; j < 24; j++) {
      unsigned next = (2*x + 3*y)%5;
      b[y+5*next] = turn64(a[x+5*y],((j+1)*(j+2)/2)%64);
      x = y;
      y = next;
    }
    for (y = 0; y < 25; y += 5)
      for (x = 0; x < 5; x++)
        a[y+x] = b[y+x] ^ (~b[y+(x+1)%5] & b[y+(x+2)%5]);
    for (j = 0; j < 7; j++) {
      if (lfsr & 1) a[0] ^= UINT64_C(1) << ((1u<<j)-1);
      lfsr = ((lfsr<<1) ^ ((lfsr & 128) ? 0x71u : 0u)) & 255u;
    }
  }
}

static void ref_size(uint8_t *p, size_t n) {
  unsigned i;
  for (i = 0; i < 4; i++) p[i] = (uint8_t)(n>>(24-8*i));
}

static void reference_hash(uint8_t *out, unsigned tag, const void *a, size_t n,
                           const void *b, size_t m) {
  uint8_t message[66000] = {'P','T','S',1};
  uint64_t lanes[25] = {0};
  size_t i, j, size = 13+n+m, padded = (size/96+1)*96;
  if (padded > sizeof message) abort();
  message[4] = (uint8_t)tag;
  ref_size(message+5,n);
  if (n) memcpy(message+9,a,n);
  ref_size(message+9+n,m);
  if (m) memcpy(message+13+n,b,m);
  message[size] = 1;
  message[padded-1] |= 128;
  for (i = 0; i < padded; i += 96) {
    for (j = 0; j < 96; j++)
      lanes[j/8] ^= (uint64_t)message[i+j] << (8*(j%8));
    reference_permute(lanes);
  }
  for (j = 0; j < 96; j++) out[j] = (uint8_t)(lanes[j/8] >> (8*(j%8)));
}
#endif

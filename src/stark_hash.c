/* KECCAK[832](N,d). Byte strings use pad10*1 without a SHA-3 suffix.
   sp_hash still returns exactly the first 96-byte rate block. */
#include "stark_internal.h"

typedef struct {
  uint64_t lane[25];
  unsigned used;
} Sponge;

static uint64_t rotate(uint64_t x, unsigned k) {
  return (x<<k) | (x>>(64-k));
}

/* The math build links no ZK file, so this file clears its own
   state. The volatile pointer keeps each store. */
static void wipe(void *data, size_t size) {
  volatile uint8_t *p = data;
  while (size--) *p++ = 0;
}

void sp_permute(uint64_t *a) {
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
  static const unsigned to[] = {10,7,11,17,18,3,5,16,8,21,24,4,15,23,19,13,12,2,20,14,22,9,6,1};
  static const unsigned rho[] = {1,3,6,10,15,21,28,36,45,55,2,14,27,41,56,8,25,43,62,18,39,61,20,44};
  uint64_t c[5], v, old;
  unsigned r, i, j;
  for (r = 0; r < 24; r++) {
    for (i = 0; i < 5; i++) c[i] = a[i]^a[i+5]^a[i+10]^a[i+15]^a[i+20];
    for (i = 0; i < 5; i++) {
      v = c[(i+4)%5] ^ rotate(c[(i+1)%5],1);
      for (j = i; j < 25; j += 5) a[j] ^= v;
    }
    v = a[1];
    for (i = 0; i < 24; i++) {
      old = a[to[i]];
      a[to[i]] = rotate(v,rho[i]);
      v = old;
    }
    for (j = 0; j < 25; j += 5) {
      for (i = 0; i < 5; i++) c[i] = a[j+i];
      for (i = 0; i < 5; i++) a[j+i] = c[i] ^ (~c[(i+1)%5] & c[(i+2)%5]);
    }
    a[0] ^= rc[r];
  }
  /* No lane from the last round stays on the stack. */
  wipe(c,sizeof c);
  wipe(&v,sizeof v);
  wipe(&old,sizeof old);
}

static void absorb(Sponge *s, const uint8_t *p, size_t n) {
  size_t i;
  for (i = 0; i < n; i++) {
    s->lane[s->used/8] ^= (uint64_t)p[i] << (8*(s->used%8));
    if (++s->used == 96) {
      sp_permute(s->lane);
      s->used = 0;
    }
  }
}

/* Only checked, bounded inputs reach this internal function.
   PTS1 parts fit ROM_WEIGHT_LIMIT. PTF1 also binds GGUF images
   up to GGUF_FILE_LIMIT. Each length fits the four-byte frame. */
static void part(Sponge *s, const void *p, size_t n) {
  uint8_t size[4];
  unsigned i;
  for (i = 0; i < 4; i++) size[i] = (uint8_t)(n>>(24-8*i));
  absorb(s,size,4);
  absorb(s,p,n);
}

void sp_xof(uint8_t *out, size_t length, unsigned purpose, const void *a, size_t na,
            const void *b, size_t nb) {
  Sponge s = {{0},0};
  uint8_t prefix[5] = {'P','T','S',1,0};
  unsigned i;
  prefix[4] = (uint8_t)purpose;
  absorb(&s,prefix,sizeof prefix);
  part(&s,a,na);
  part(&s,b,nb);
  s.lane[s.used/8] ^= UINT64_C(1) << (8*(s.used%8));
  s.lane[11] ^= UINT64_C(1) << 63;
  while (length) {
    size_t n = length < 96 ? length : 96;
    sp_permute(s.lane);
    for (i = 0; i < n; i++) out[i] = (uint8_t)(s.lane[i/8]>>(8*(i%8)));
    out += n;
    length -= n;
  }
  wipe(&s,sizeof s);
}

void sp_hash(StarkDigest *out, unsigned purpose, const void *a, size_t na,
             const void *b, size_t nb) {
  sp_xof(out->bytes,STARK_DIGEST,purpose,a,na,b,nb);
}

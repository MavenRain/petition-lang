/* KECCAK[832](N,d). Byte strings use pad10*1 without a SHA-3 suffix.
   sp_hash still returns exactly the first 96-byte rate block. */
#include "stark_internal.h"
#include "keccak_round.h"

typedef struct {
  uint64_t lane[25];
  unsigned used;
} Sponge;

/* The math build links no ZK file, so this file clears its own
   state. The volatile pointer keeps each store. */
static void wipe(void *data, size_t size) {
  volatile uint8_t *p = data;
  while (size--) *p++ = 0;
}

void sp_permute(uint64_t *a) {
  KeccakWork work;
  unsigned round;
  for (round = 0; round < 24; round++) {
    keccak_linear(a,&work);
    keccak_chi(a,&work);
    a[0] ^= keccak_iota(round);
  }
  wipe(&work,sizeof work);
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

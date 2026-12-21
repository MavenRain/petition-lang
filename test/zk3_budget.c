/* Upper bounds for the PTZ3 proof in docs/POST-QUANTUM.md. Every division
   rounds up. Keep enough fractional bits for the Merkle term as well. */
#include "zk_internal.h"
#include <stdio.h>
#include <stdlib.h>

enum { PRECISION=1024, WORDS=PRECISION/32+1, TARGET=192 };
typedef struct { uint32_t v[WORDS]; } Bound;

static void require(int ok, int line) {
  if (!ok) {
    fprintf(stderr,"PTZ bound failed on line %d\n",line);
    exit(1);
  }
}
#define CHECK(x) require((x),__LINE__)

static Bound inverse_power(unsigned bits) {
  Bound x = {{0}};
  unsigned i;
  CHECK(bits <= PRECISION);
  i = PRECISION-bits;
  x.v[i/32] = UINT32_C(1) << (i%32);
  return x;
}

static void add(Bound *x, Bound y) {
  uint64_t carry = 0;
  unsigned i;
  for (i = 0; i < WORDS; i++) {
    carry += (uint64_t)x->v[i]+y.v[i];
    x->v[i] = (uint32_t)carry;
    carry >>= 32;
  }
  CHECK(!carry);
}

static void scale(Bound *x, uint32_t n, uint32_t d) {
  uint64_t carry = 0;
  unsigned i;
  CHECK(d != 0);
  for (i = 0; i < WORDS; i++) {
    carry += (uint64_t)x->v[i]*n;
    x->v[i] = (uint32_t)carry;
    carry >>= 32;
  }
  CHECK(!carry);
  while (i) {
    carry = (carry<<32) | x->v[--i];
    x->v[i] = (uint32_t)(carry/d);
    carry %= d;
  }
  if (carry) add(x,inverse_power(PRECISION));
}

static int below(Bound x, unsigned bits) {
  Bound limit = inverse_power(bits);
  unsigned i = WORDS;
  while (i) {
    i--;
    if (x.v[i] != limit.v[i]) return x.v[i] < limit.v[i];
  }
  return 0;
}

static Bound miss(unsigned e) {
  Bound x = inverse_power(0);
  unsigned i, r;
  for (r = 0; r < Z3_PICKS; r++) {
    unsigned n = Z_N-r*Z3_TREES;
    CHECK(e < n);
    for (i = 0; i < Z3_TREES; i++) scale(&x,n-e,n);
  }
  return x;
}

static unsigned exhaustion(unsigned words, unsigned need) {
  CHECK(words >= need && 4*(words-need+1) > words);
  return 4*(words-need+1)-words;
}

static void sampling(void) {
  const unsigned masks = Z_WIDE*Z3_Q+Z3_LANES*(4*Z_K-1);
  const unsigned weights = 2*Z_WIDTH+25+25+12+3+64*24;
  Bound total;
  CHECK((UINT32_C(1)<<31)-Z_P+1 == (UINT32_C(1)<<27));
  CHECK(16*(Z3_PICKS-1) == Z3_BLOCK);
  CHECK(masks == 1320416 && weights == 1913);
  CHECK(exhaustion(512*4096,masks) == 1009796);
  CHECK(exhaustion(Z3_COINS/4,weights) == 1568);
  CHECK(exhaustion(Z3_DRAW,Z3_PICKS) == 368);
  CHECK(exhaustion(Z3_BETA/4,Z_LOG) == 244);
  /* Round both terms below the precision of Bound up to one unit. */
  total = inverse_power(PRECISION-1);
  add(&total,inverse_power(368-9));
  add(&total,inverse_power(244-5));
  CHECK(below(total,238));
}

static void privacy(void) {
  const unsigned salt = 8*Z3_SALT, requests = 32;
  Bound change, omit;
  unsigned i;
  CHECK(salt == 896 && (salt-TARGET)%2 == 0);
  /* Per replacement, sqrt(q / 2^salt) + q / (2 * 2^salt). */
  change = inverse_power((salt-TARGET)/2);
  add(&change,inverse_power(salt+1-TARGET));
  scale(&change,Z_N,1);
  for (i = 0; i < requests; i++) scale(&change,2,1);
  CHECK(below(change,304));
  /* At most 2 m q / 2^(salt/2) for all omitted writes. */
  omit = inverse_power(salt/2-1-requests-TARGET);
  add(&change,omit);
  CHECK(below(change,222) && below(change,TARGET));
  puts("PTZ3 file simulation bound < 2^-222 for <= 2^32 requests and <= 2^192 queries");
}

/* Check the arithmetic conditional on the commitment assumption. The
   random permutation calculation does not test Keccak itself. */
static void honest_ids(Bound total) {
  const unsigned nonce = 8*(sizeof(ZkOpening)-2), prefix = 8*STARK_DIGEST;
  const unsigned fixed = 1600-nonce, sample = 512, spread = 248;
  unsigned all_pairs, per_draw;
  Bound overlap;
  CHECK(nonce == 512 && 8*(sizeof(ZkOutputOpening)-64) == nonce);
  CHECK(prefix == 768 && LOOKUP_ROWS == 32);
  /* At most 2^(-255) per draw, versus at least 2^(-249) under
     excess overlap. Account for all ordered pairs of fixed parts. */
  CHECK(nonce > spread+10 && sample <= 1024);
  per_draw = prefix-nonce-1;
  CHECK(per_draw == 255 && per_draw > spread+1);
  all_pairs = sample*(per_draw-spread-1)-2*fixed;
  CHECK(all_pairs == 896);
  /* At most 2^32 fresh IDs of each kind, up to 31 other values. */
  overlap = inverse_power(spread-33);
  scale(&overlap,LOOKUP_ROWS-1,1);
  CHECK(below(overlap,210));
  add(&total,overlap);
  CHECK(below(total,207));
  puts("PTZ3 honest ID bound < 2^-207 under the additional permutation condition");
}

#include "zk4_budget.h"

int main(void) {
  const unsigned e = 4752, hash = 8*Z3_DIGEST;
  Bound far = inverse_power(0), near = far, sample, bad, total, edge;
  unsigned i;
  CHECK(Z_P == UINT32_C(2013265921) && Z_K == 4096 && Z_N == 32768);
  CHECK(Z_N-Z_K+1 > 6*e && Z_N-3*Z_K+1 > 4*e);
  CHECK(Z3_TREES*Z3_BLOCK == Z_N && Z3_BLOCK == 64);
  CHECK(Z3_Q == Z3_TREES*Z3_PICKS && Z3_Q <= Z_K-64*24);
  CHECK(Z3_LANES == 32 && Z3_PICKS == 5 && Z3_HEIGHT == 6);
  CHECK(Z3_TREES == 512 && Z3_Q*(1+Z3_HEIGHT)+2 == 17922);
  CHECK(Z3_DRAW == 128 && Z3_COINS == 12288 && Z3_BETA == 384);
  CHECK(Z_LOG == 12 && Z3_FIRST_BYTES == 786544 && Z3_FINAL_BYTES == 77824);
  CHECK(hash == 896);
  CHECK(2*Z_N-Z3_TREES+2+17922 == 82948);
  sampling();
  for (i = 0; i < Z3_LANES; i++) {
    scale(&far,e+1,Z_P);
    scale(&near,2,Z_P-1);
  }
  sample = miss(e);
  CHECK(below(far,598) && !below(far,599));
  CHECK(below(near,956));
  CHECK(below(sample,599) && !below(sample,600));
  edge = inverse_power(hash-TARGET);
  scale(&edge,Z3_TREES+4,1);
  bad = edge;
  add(&bad,far);
  add(&bad,near);
  add(&bad,sample);
  CHECK(below(bad,597));
  /* 20 Q^2 bad + 2 Q / 2^hash, including all final reads in Q. */
  total = bad;
  scale(&total,20,1);
  for (i = 0; i < 2*TARGET; i++) scale(&total,2,1);
  add(&total,inverse_power(hash-TARGET-1));
  CHECK(below(total,208) && below(total,TARGET));
  puts("PTZ3 QROM soundness bound < 2^-208 for <= 2^192 total queries");
  honest_ids(total);
  privacy();
  live_bounds();
  return 0;
}

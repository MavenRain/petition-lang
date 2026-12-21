/* Statistical soundness includes the receiver's offer and both passes.
   The hiding calculation is conditional on a separate generator bound. */
#include "zk4_internal.h"

static void live_bounds(void) {
  const unsigned e = 4778, seed = 8*ZK4_SEED, labels = 2*LOOKUP_ROWS;
  const unsigned cols = Z_WIDE+2*Z4_LANES, pad = cols+Z4_CHECKS;
  const unsigned fields = 2*Z_WIDTH+25+25+2*Z4_WORDS+3+64*Z4_ROUNDS;
  Bound far = inverse_power(0), near = far, miss_all = far, vectors = far;
  Bound offer, total, hide;
  unsigned i;
  CHECK(Z_N == 32768 && Z_K == 4096 && Z_P == UINT32_C(2013265921));
  CHECK(Z_N-Z_K+1 > 6*e && Z_N-3*Z_K+1 > 4*e);
  CHECK(Z4_Q*Z4_GROUP == Z_N && Z4_GROUP == 32 && Z4_Q == 1024);
  CHECK(Z4_ROUNDS == 48 && Z4_Q == Z_K-64*Z4_ROUNDS);
  CHECK(Z4_PASSES == 2 && Z4_LANES == 16 && Z4_CHECKS == 56);
  CHECK(seed == 640 && labels == 64 && ZK4_ID == 224 && Z4_WORDS == 14);
  CHECK(Z4_COINS == 24576 && Z4_BETA == 384 && Z_LOG == 12);
  CHECK(pad == 399 && fields == 3465);
  CHECK(exhaustion(Z4_KEY_BYTES/4,pad-1) > 1024);
  CHECK(exhaustion(Z4_COINS/4,fields) > 1024);
  CHECK(exhaustion(Z4_PAD/4,pad) == 424);
  CHECK(exhaustion(Z4_BETA/4,Z_LOG) == 244);
  CHECK(exhaustion(512*4096,Z_WIDE*Z4_Q+Z4_LANES*(4*Z_K-1)) > 1024);
  for (i = 0; i < Z4_LANES; i++) {
    scale(&far,e+1,Z_P);
    scale(&near,2,Z_P-1);
  }
  for (i = 0; i < Z4_Q; i++) scale(&miss_all,Z_N-e,Z_N);
  add(&miss_all,far);
  add(&miss_all,near);
  CHECK(below(miss_all,232));
  /* 2^(2*seed) / p^checks without underflow at 1024 fractional bits. */
  for (i = 0; i < Z4_CHECKS; i++) scale(&vectors,1u<<22,Z_P);
  CHECK(2*seed >= 22*Z4_CHECKS);
  for (i = 22*Z4_CHECKS; i < 2*seed; i++) scale(&vectors,2,1);
  CHECK(below(vectors,450));
  offer = inverse_power(8*ZK4_ID-2*seed);
  scale(&offer,labels*(labels-1)/2,1);
  CHECK(below(offer,501));
  total = inverse_power(232*Z4_PASSES);
  for (i = 0; i < Z4_PASSES; i++) add(&total,vectors);
  add(&total,offer);
  for (i = 0; i < TARGET; i++) scale(&total,2,1);
  CHECK(below(total,257) && below(total,TARGET));
  puts("PTZ4 statistical false acceptance and value change < 2^-257 for <= 2^192 offers and <= 2^192 live attempts");
  /* Replace unopened pads. Charge a generator use even for the opened
     seeds, to cover a possible sampling failure before they are sent. */
  hide = inverse_power(246);
  add(&hide,inverse_power(424));
  scale(&hide,Z4_PASSES*Z_N+2,1);
  add(&hide,inverse_power(244-5));
  add(&hide,inverse_power(PRECISION-8));
  for (i = 0; i < 32; i++) scale(&hide,2,1);
  CHECK(below(hide,197) && below(hide,TARGET));
  puts("PTZ4 honest verifier simulation < 2^-197 for <= 2^32 sessions under the generator assumption");
  /* The example in LIVE.md charges one joint host replacement per game.
     For two real views, pay for both simulations and both replacements. */
  add(&total,inverse_power(194));
  add(&hide,inverse_power(194));
  scale(&hide,2,1);
  CHECK(below(total,TARGET) && below(hide,TARGET));
}

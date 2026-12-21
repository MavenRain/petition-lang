#ifndef PETITION_ZK4_INTERNAL_H
#define PETITION_ZK4_INTERNAL_H
#include "zk4.h"
#include "zk_internal.h"

/* Two consecutive Keccak-f calls, 16 random rows per trace bit. */
enum {
  Z4_LANES=16, Z4_PASSES=2, Z4_ROUNDS=48, Z4_GROUP=32, Z4_Q=Z_N/Z4_GROUP,
  Z4_WORDS=14, Z4_RATE=8*Z4_WORDS, Z4_PAD=24*Z4_RATE,
  Z4_CHECKS=56, Z4_MAX_COLS=Z_WIDE+2*Z4_LANES,
  Z4_KEY_BYTES=4096, Z4_COINS=24576, Z4_BETA=384,
  Z4_FIRST=2*Z4_LANES*Z4_COINS, Z4_FINAL=Z4_Q+Z4_LANES*Z4_BETA,
  Z4_REPLY=Z4_LANES*Z_STRIDE, Z4_RECORD=4*(Z4_MAX_COLS+Z4_CHECKS)
};
typedef enum { Z4_INPUT=1, Z4_RESULT, Z4_POINT } Z4Purpose;
typedef struct {
  uint64_t initial[25];
  uint64_t block[LOOKUP_ROWS][2][Z4_WORDS];
} Z4Stops;
typedef struct {
  uint8_t target[200], offer[STARK_DIGEST], mode[8], input[ZK4_ID], claim[ZK4_ID];
} Z4Header;
typedef char Z4SizeCheck[(Z4_Q == Z_K-64*Z4_ROUNDS && Z4_Q <= Z3_Q &&
                           Z4_FIRST <= Z3_FIRST_BYTES && Z4_FINAL <= Z3_FINAL_BYTES &&
                           Z4_RATE*2 == ZK4_ID && ZK4_SEED <= Z3_SALT &&
                           Z4_MAX_COLS <= Z3_MAX_COLS && Z4_BETA == Z3_BETA &&
                           sizeof(Z4Header) == 752u &&
                           sizeof(Z4Header) == 200u+STARK_DIGEST+8u+2u*ZK4_ID &&
                           sizeof(Zk4Offer) == 14440u &&
                           sizeof(Zk4Offer) == 8u+STARK_DIGEST+2u*LOOKUP_ROWS*ZK4_ID &&
                           sizeof(Zk4Opening) == 2u+ZK4_SEED &&
                           sizeof(Zk4OutputOpening) == 64u+ZK4_SEED &&
                           sizeof(((ZCircuit *)0)->block[0]) == Z4_WORDS*sizeof(Zp)) ? 1 : -1];
struct Z4Boundary {
  Z4Header header;
  RomProgram program;
  Z4Stops input, output;
};
typedef struct {
  Zp h[Z4_MAX_COLS+Z4_CHECKS-1];
} Z4Key;

void z4_initial(uint64_t state[25], Z4Purpose purpose);
void z4_expand(uint8_t *out, Z4Purpose purpose, const uint8_t seed[ZK4_SEED]);
int z4_key(Z4Key *key, const uint8_t *bytes, unsigned cols);
int z4_record(uint8_t *out, const Z4Key *key, const ZPoint *point, unsigned cols,
              const uint8_t *seed);
ZkError z4_statement(ZStatement *s, struct Z4Boundary *bounds, const ForwardTarget *target,
                     const Zk4Offer *offer, const Zk4Claim *claim);
int z4_offer_matches(const RomProgram *program, const Zk4Offer *offer);
int z4_value_row(const LookupTable *table, const LookupOutput *result, unsigned *out);
int z4_channel(const Zk4Channel *channel);
void z4_indices(unsigned *index, const ZFinal *coins);
void z4_seal(uint8_t id[ZK4_ID], Z4Purpose purpose, const uint8_t *shift,
             const uint8_t *seed);

int z4_witness(ZPoint *trace, const ZStatement *s, const Zk4Opening *input,
               unsigned row, const Zk4OutputOpening *result);
#endif

/* Public statement for one execution of a checked S6 table.
   Use an immutable table from lookup_prepare and a resolved program key.
   The target files, claim and proof can contain arbitrary bytes. */
#ifndef PETITION_STARK_H
#define PETITION_STARK_H

#include "rom.h"

#define STARK_SIZE 28168u
#define STARK_DIGEST 96u

typedef struct { uint8_t bytes[STARK_DIGEST]; } StarkDigest;
typedef struct { uint8_t bytes[STARK_SIZE]; } StarkProof;
typedef struct {
  StarkDigest input;
  LookupOutput output;
} StarkClaim;
typedef struct {
  RomProgram program;
  const uint8_t *weights, *certificate;
  size_t nw, nc;
} StarkTarget;

typedef enum {
  SP_OK, SP_SIZE, SP_TARGET, SP_INPUT, SP_OUTPUT, SP_HEADER, SP_FIELD,
  SP_AIR, SP_DEGREE, SP_ROOT, SP_QUOTIENT, SP_FOLD, SP_FINAL, SP_BUDGET,
  SP_MEMORY
} StarkError;

const char *stark_code(StarkError e);
const char *stark_cause(StarkError e);
StarkError stark_input(const RomProgram *p, unsigned token, StarkDigest *out);
StarkError stark_prove(const StarkTarget *target, unsigned token, StarkProof *proof);
StarkError stark_verify(const StarkTarget *target, const StarkClaim *expected,
                        const uint8_t *proof, size_t size);

#endif

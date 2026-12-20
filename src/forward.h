/* PTF1 verifies a public execution of one integer block. The caller
   supplies immutable, resolved inputs. Use a separate proof buffer.
   In GGUF mode pass the complete request and the two original images. */
#ifndef PETITION_FORWARD_H
#define PETITION_FORWARD_H

#include "gguf.h"
#include "stark.h"

#define FORWARD_SIZE 1399240u

typedef struct { uint8_t bytes[FORWARD_SIZE]; } ForwardProof;
typedef struct {
  GgufBytes base, file;
  const GgufRequest *request;
  unsigned id;
} ForwardRoute;
typedef enum { FORWARD_PACKED, FORWARD_GGUF } ForwardKind;
typedef struct {
  ForwardKind kind;
  union {
    StarkTarget packed;
    ForwardRoute gguf;
  } as;
} ForwardTarget;

typedef enum {
  FW_OK, FW_SIZE, FW_TARGET, FW_ROUTE, FW_INPUT, FW_OUTPUT, FW_HEADER,
  FW_FIELD, FW_AIR, FW_DEGREE, FW_ROOT, FW_QUOTIENT, FW_FOLD, FW_FINAL,
  FW_BUDGET, FW_MEMORY
} ForwardError;

const char *forward_code(ForwardError error);
const char *forward_cause(ForwardError error);
ForwardError forward_prove(const ForwardTarget *target, unsigned token, ForwardProof *proof);
ForwardError forward_verify(const ForwardTarget *target, const StarkClaim *expected,
                            const uint8_t *proof, size_t size);

#endif

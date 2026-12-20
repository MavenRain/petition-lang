/* PTZ1. Use the immutable, resolved profile 1 target. Only the prover
   needs the 66 private bytes made by zk_commit. Keep buffers distinct. */
#ifndef PETITION_ZK_H
#define PETITION_ZK_H

#include "forward.h"

#define ZK_PROOF_SIZE 4751720u

typedef struct { uint8_t bytes[66]; } ZkOpening;
typedef struct { uint8_t bytes[STARK_DIGEST]; } ZkCommitment;
typedef struct { ZkCommitment input; LookupOutput output; } ZkClaim;
typedef struct { uint8_t bytes[ZK_PROOF_SIZE]; } ZkProof;

typedef enum {
  ZK_OK, ZK_SIZE, ZK_TARGET, ZK_ROUTE, ZK_INPUT, ZK_OUTPUT, ZK_HEADER,
  ZK_FIELD, ZK_ROOT, ZK_FOLD, ZK_SUM, ZK_AIR, ZK_RANDOM, ZK_MEMORY, ZK_BUDGET
} ZkError;

const char *zk_code(ZkError error);
const char *zk_cause(ZkError error);
ZkError zk_commit(const RomProgram *p, unsigned token, ZkOpening *secret, ZkCommitment *out);
ZkError zk_prove(const ForwardTarget *target, const ZkOpening *secret, ZkProof *proof);
ZkError zk_verify(const ForwardTarget *target, const ZkClaim *expected,
                  const uint8_t *proof, size_t size);
void zk_forget(void *data, size_t size);

#endif

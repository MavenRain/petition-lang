/* PTZ1, PTZ2 and PTZ3. Use the immutable, resolved profile 1 target. Only the
   prover needs the 66 bytes from zk_commit. Keep buffers distinct. */
#ifndef PETITION_ZK_H
#define PETITION_ZK_H

#include "forward.h"

#define ZK_PROOF_SIZE 4751720u
#define ZK_COMMITTED_PROOF_SIZE 6021520u
#define ZK_PREDICATE_PROOF_SIZE 4751760u
#define ZK3_PROOF_SIZE 6939024u
#define ZK3_COMMITTED_PROOF_SIZE 8526224u
#define ZK3_PREDICATE_PROOF_SIZE 6939024u

typedef struct { uint8_t bytes[66]; } ZkOpening;
typedef struct { uint8_t bytes[STARK_DIGEST]; } ZkCommitment;
typedef struct { ZkCommitment input; LookupOutput output; } ZkClaim;
typedef struct { uint8_t bytes[ZK_PROOF_SIZE]; } ZkProof;

/* The output opening is independent of the input opening. Keep it private
   until the recipient is authorized to see the length and bytes. */
typedef struct { uint8_t bytes[128]; } ZkOutputOpening;
typedef struct { uint8_t bytes[STARK_DIGEST]; } ZkOutputCommitment;
typedef struct { ZkCommitment input; ZkOutputCommitment output; } ZkCommittedClaim;
typedef struct { uint8_t bytes[ZK_COMMITTED_PROOF_SIZE]; } ZkCommittedProof;

typedef enum {
  ZK_EMPTY=1, ZK_NONEMPTY, ZK_LENGTH, ZK_PREFIX, ZK_SUFFIX, ZK_CONTAINS, ZK_ONE_OF
} ZkPredicateKind;
typedef struct {
  ZkPredicateKind kind;
  union {
    struct { uint8_t min, max; } length;
    LookupOutput pattern;
    struct { unsigned count; LookupOutput values[LOOKUP_ROWS]; } set;
  } as;
} ZkPredicate;
typedef struct { ZkCommitment input; ZkPredicate predicate; } ZkPredicateClaim;
typedef struct { uint8_t bytes[ZK_PREDICATE_PROOF_SIZE]; } ZkPredicateProof;

/* Select PTZ3 independently at both endpoints. Its soundness bound assumes
   quantum random oracles. See docs/POST-QUANTUM.md for the precise game. */
typedef struct { uint8_t bytes[ZK3_PROOF_SIZE]; } Zk3Proof;
typedef struct { uint8_t bytes[ZK3_COMMITTED_PROOF_SIZE]; } Zk3CommittedProof;
typedef struct { uint8_t bytes[ZK3_PREDICATE_PROOF_SIZE]; } Zk3PredicateProof;

typedef enum {
  ZK_OK, ZK_SIZE, ZK_TARGET, ZK_ROUTE, ZK_INPUT, ZK_OUTPUT, ZK_HEADER,
  ZK_FIELD, ZK_ROOT, ZK_FOLD, ZK_SUM, ZK_AIR, ZK_RANDOM, ZK_MEMORY, ZK_BUDGET,
  ZK_PREDICATE, ZK_OPENING, ZK_CHANNEL, ZK_OFFER, ZK_RECORD
} ZkError;

const char *zk_code(ZkError error);
const char *zk_cause(ZkError error);
ZkError zk_commit(const RomProgram *p, unsigned token, ZkOpening *secret, ZkCommitment *out);
ZkError zk_prove(const ForwardTarget *target, const ZkOpening *secret, ZkProof *proof);
ZkError zk_verify(const ForwardTarget *target, const ZkClaim *expected,
                  const uint8_t *proof, size_t size);
ZkError zk_prove_committed(const ForwardTarget *target, const ZkOpening *secret,
                           ZkOutputOpening *opening, ZkOutputCommitment *output,
                           ZkCommittedProof *proof);
ZkError zk_verify_committed(const ForwardTarget *target, const ZkCommittedClaim *expected,
                            const uint8_t *proof, size_t size);
ZkError zk_open_output(const RomProgram *program, const ZkOutputCommitment *expected,
                      const ZkOutputOpening *opening, LookupOutput *output);
ZkError zk_parse_predicate(const char *text, ZkPredicate *predicate);
ZkError zk_prove_predicate(const ForwardTarget *target, const ZkOpening *secret,
                           const ZkPredicate *predicate, ZkPredicateProof *proof);
ZkError zk_verify_predicate(const ForwardTarget *target, const ZkPredicateClaim *expected,
                            const uint8_t *proof, size_t size);
ZkError zk3_prove(const ForwardTarget *target, const ZkOpening *secret, Zk3Proof *proof);
ZkError zk3_verify(const ForwardTarget *target, const ZkClaim *expected,
                   const uint8_t *proof, size_t size);
ZkError zk3_prove_committed(const ForwardTarget *target, const ZkOpening *secret,
                            ZkOutputOpening *opening, ZkOutputCommitment *output,
                            Zk3CommittedProof *proof);
ZkError zk3_verify_committed(const ForwardTarget *target, const ZkCommittedClaim *expected,
                             const uint8_t *proof, size_t size);
ZkError zk3_prove_predicate(const ForwardTarget *target, const ZkOpening *secret,
                            const ZkPredicate *predicate, Zk3PredicateProof *proof);
ZkError zk3_verify_predicate(const ForwardTarget *target, const ZkPredicateClaim *expected,
                             const uint8_t *proof, size_t size);
void zk_forget(void *data, size_t size);

#endif

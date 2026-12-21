/* Live PTZ4 over a private, one-shot channel with classical messages.
   The verifier generates and retains the offer. Use the same authenticated
   offer and immutable target throughout. See docs/LIVE.md. */
#ifndef PETITION_ZK4_H
#define PETITION_ZK4_H
#include "zk.h"

enum { ZK4_SEED=80, ZK4_ID=224 };
typedef struct { uint8_t bytes[ZK4_ID]; } Zk4InputId;
typedef struct { uint8_t bytes[ZK4_ID]; } Zk4OutputId;
typedef struct { uint8_t bytes[2+ZK4_SEED]; } Zk4Opening;
typedef struct { uint8_t bytes[64+ZK4_SEED]; } Zk4OutputOpening;

typedef struct {
  uint8_t header[8], program[STARK_DIGEST];
  uint8_t input[LOOKUP_ROWS][ZK4_ID], output[LOOKUP_ROWS][ZK4_ID];
} Zk4Offer;

typedef enum { ZK4_PUBLIC, ZK4_COMMITTED, ZK4_PREDICATE } Zk4Mode;
typedef struct {
  Zk4Mode mode;
  Zk4InputId input;
  union {
    LookupOutput output;
    Zk4OutputId commitment;
    ZkPredicate predicate;
  } as;
} Zk4Claim;

/* Callbacks transfer exactly n bytes, return 1 on success and retain
   no pointers. Use a new duplex stream per attempt. No rewinds. */
typedef struct {
  void *context;
  int (*send)(void *context, const uint8_t *data, size_t n);
  int (*receive)(void *context, uint8_t *data, size_t n);
} Zk4Channel;

/* Only the verifier calls zk4_offer. Never import an offer from the prover
   as verifier state. Protect the local copy against substitution. */
ZkError zk4_offer(const RomProgram *program, Zk4Offer *offer);
ZkError zk4_commit(const RomProgram *program, const Zk4Offer *offer, unsigned token,
                   Zk4Opening *opening, Zk4InputId *id);
ZkError zk4_commit_output(const RomProgram *program, const Zk4Offer *offer,
                          const Zk4Opening *input, Zk4OutputOpening *opening,
                          Zk4OutputId *id);
ZkError zk4_open_output(const RomProgram *program, const Zk4Offer *offer,
                        const Zk4OutputId *id, const Zk4OutputOpening *opening,
                        LookupOutput *output);

/* Supply the result opening for committed mode only; pass NULL otherwise
   (rejected with ZK_OPENING). Both parties supply the complete public
   claim. Only the live verifier can report acceptance. */
ZkError zk4_prove(const ForwardTarget *target, const Zk4Offer *offer,
                  const Zk4Claim *claim, const Zk4Opening *input,
                  const Zk4OutputOpening *result, const Zk4Channel *channel);
ZkError zk4_verify(const ForwardTarget *target, const Zk4Offer *own_offer,
                   const Zk4Claim *expected, const Zk4Channel *channel);
#endif

/* Shared encoding and response checks. File profiles derive coins from
   the transcript. PTZ4 fills the same buffers from the live verifier. */
#ifndef PETITION_ZK_WORK_H
#define PETITION_ZK_WORK_H
#include "zk_internal.h"

typedef struct {
  ZLayout shape;
  ZDomain domain;
  ZPoint point[Z_N];
  ZChallenge challenge;
  Zp v[Z_N], pool[4096];
  unsigned used, fills;
  uint8_t salt[Z_N*Z3_SALT];
  ZDigest tree[2*Z_N];
  unsigned index[Z3_Q];
  ZFirst seed;
  ZFinal response;
} ZProver;

typedef struct {
  ZDomain domain;
  ZChallenge challenge;
  unsigned index[Z3_Q];
  ZPoint point[Z3_Q];
  ZFirst seed;
  ZFinal response;
  Zp values[Z_N], folded[2*Z_K];
} ZVerifier;

int z_encode(ZProver *p);
ZkError z_replies(ZProver *p, const ZStatement *s, uint8_t *out);
ZkError z_check_replies(ZVerifier *v, const ZStatement *s, const uint8_t *replies);
#endif

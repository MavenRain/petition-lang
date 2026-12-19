/* Exercise the bounded rejection sampler with a deterministic test
   source. The production hash links in the separate arithmetic test. */
#include "stark_internal.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static SpStatement statement;
static StarkDigest roots[9];
static unsigned calls[2], reject_forever, root_count;

static void require(int ok, int line) {
  if (!ok) {
    fprintf(stderr,"S9 sampler failed at line %d\n",line);
    exit(1);
  }
}
#define REQUIRE(ok) require((ok),__LINE__)

/* Both coordinates see p, p+1 and 2^252-1 before a legal value.
   One accepts at attempt 3 and the other at the last attempt. */
void sp_hash(StarkDigest *out, unsigned purpose, const void *header, size_t n,
             const void *tail, size_t m) {
  const uint8_t *bytes = tail;
  unsigned i, c, attempt;
  REQUIRE(purpose == 6 && n == 360 && !memcmp(header,statement.header,360));
  REQUIRE(m == root_count*96+3 && bytes[m-3] == root_count);
  for (i = 0; i < root_count; i++) REQUIRE(!memcmp(roots[i].bytes,bytes+96*i,96));
  c = bytes[m-2];
  attempt = bytes[m-1];
  REQUIRE(c < 2 && calls[c]++ == attempt && attempt < 128);
  memset(out->bytes,255,96);
  if (reject_forever) return;
  if (attempt < 2) {
    memset(out->bytes,0,32);
    out->bytes[0] = 0xf8;
    out->bytes[7] = 17;
    out->bytes[31] = (uint8_t)(1+attempt);
  } else if (attempt == (c ? 127u : 3u)) {
    memset(out->bytes,0,32);
    out->bytes[0] = 0xf0;
    out->bytes[31] = (uint8_t)(8+c);
  }
}

int main(void) {
  Fq value;
  unsigned i;
  memset(statement.header,0xa5,sizeof statement.header);
  for (i = 0; i < 9; i++) memset(roots[i].bytes,(int)(10+i),96);
  REQUIRE(!sp_challenge(&value,&statement,roots,0));
  REQUIRE(!sp_challenge(&value,&statement,roots,9));
  for (root_count = 1; root_count <= 8; root_count++) {
    calls[0] = calls[1] = 0;
    REQUIRE(sp_challenge(&value,&statement,roots,root_count));
    REQUIRE(calls[0] == 4 && calls[1] == 128);
    REQUIRE(fp_equal(value.a,fp_uint(8)) && fp_equal(value.b,fp_uint(9)));
  }
  root_count = 1;
  reject_forever = 1;
  calls[0] = calls[1] = 0;
  REQUIRE(!sp_challenge(&value,&statement,roots,root_count));
  REQUIRE(calls[0] == 128 && calls[1] == 0);
  puts("S9 sampler transcripts=8 last_attempt=127 exhausted=128");
  return 0;
}

/* Only an online verifier accepts PTZ4. Do not derive either challenge
   from the transcript. Keep all received bytes before sampling coins. */
#include "zk4_internal.h"
#include "zk_work.h"

typedef struct {
  ZVerifier v;
  Z4Key key;
  uint8_t key_bytes[Z4_KEY_BYTES], replies[Z4_REPLY];
  uint8_t records[Z_N*Z4_RECORD];
} LiveVerifier;

static ZkError challenge(const Zk4Channel *c, uint8_t *bytes, size_t count) {
  if (!z_entropy(bytes,count)) return ZK_RANDOM;
  return c->send(c->context,bytes,count) == 1 ? ZK_OK : ZK_CHANNEL;
}

static ZkError receive_points(LiveVerifier *work, const Zk4Channel *c, unsigned cols) {
  uint8_t opening[ZK4_SEED+4*Z4_MAX_COLS], record[Z4_RECORD];
  ZVerifier *v = &work->v;
  unsigned i, size = 4*(cols+Z4_CHECKS);
  z4_indices(v->index,&v->response);
  for (i = 0; i < Z4_Q; i++) {
    ZPoint *point = &v->point[i];
    if (c->receive(c->context,opening,ZK4_SEED+4*cols) != 1) return ZK_CHANNEL;
    if (!z_read(point->v,opening+ZK4_SEED,cols)) return ZK_FIELD;
    if (!z4_record(record,&work->key,point,cols,opening)) return ZK_BUDGET;
    if (memcmp(record,work->records+v->index[i]*size,size)) return ZK_RECORD;
  }
  return ZK_OK;
}

static ZkError verify_pass(LiveVerifier *work, const Zk4Channel *c, const ZStatement *s) {
  ZVerifier *v = &work->v;
  unsigned i, cols = s->layout.cols, size = 4*(cols+Z4_CHECKS);
  ZkError e;
  if (!z_entropy(work->key_bytes,Z4_KEY_BYTES)) return ZK_RANDOM;
  if (!z4_key(&work->key,work->key_bytes,cols)) return ZK_BUDGET;
  if (c->send(c->context,work->key_bytes,Z4_KEY_BYTES) != 1) return ZK_CHANNEL;
  for (i = 0; i < Z_N; i += Z4_GROUP) {
    unsigned at = i*size, j;
    if (c->receive(c->context,work->records+at,Z4_GROUP*size) != 1) return ZK_CHANNEL;
    for (j = at; j < at+Z4_GROUP*size; j += 4)
      if (z_load(work->records+j) >= Z_P) return ZK_FIELD;
  }
  e = challenge(c,v->seed.bytes,Z4_FIRST);
  if (e != ZK_OK) return e;
  if (c->receive(c->context,work->replies,Z4_REPLY) != 1) return ZK_CHANNEL;
  e = challenge(c,v->response.bytes,Z4_FINAL);
  if (e != ZK_OK) return e;
  e = receive_points(work,c,cols);
  if (e != ZK_OK) return e;
  return z_check_replies(v,s,work->replies);
}

ZkError zk4_verify(const ForwardTarget *target, const Zk4Offer *own_offer,
                   const Zk4Claim *expected, const Zk4Channel *c) {
  ZStatement s;
  struct Z4Boundary bounds;
  LiveVerifier *work;
  Z4Header header;
  ZkError e;
  unsigned pass;
  if (!z4_channel(c)) return ZK_CHANNEL;
  e = z4_statement(&s,&bounds,target,own_offer,expected);
  if (e != ZK_OK) return e;
  if (c->receive(c->context,(uint8_t *)&header,sizeof header) != 1) return ZK_CHANNEL;
  if (memcmp(&header,&bounds.header,sizeof header)) return ZK_HEADER;
  work = malloc(sizeof *work);
  if (!work) return ZK_MEMORY;
  if (!z_domain(&work->v.domain)) e = ZK_BUDGET;
  for (pass = 0; pass < Z4_PASSES && e == ZK_OK; pass++)
    e = verify_pass(work,c,&s);
  /* Only the public messages and verifier coins occupy this workspace. */
  free(work);
  return e;
}

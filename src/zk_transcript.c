/* Fixed-length PTZ messages. Separate the input hash, ordered trees,
   two rounds of Fiat-Shamir and the final query stream. */
#include "zk_internal.h"

ZLayout z_layout(ZMode mode) {
  ZLayout shape;
  shape.roots = mode == Z_PUBLIC ? Z_ROOTS : Z_HEADER2;
  shape.reply = shape.roots+Z_Q*STARK_DIGEST;
  shape.open = shape.reply+Z_LANES*Z_STRIDE;
  shape.width = mode == Z_COMMITTED ? Z_WIDE : Z_WIDTH;
  shape.cols = shape.width+2*Z_LANES;
  shape.leaf = Z_SALT+4*shape.cols;
  shape.path = shape.leaf+4*STARK_DIGEST;
  shape.size = shape.open+Z_Q*shape.path;
  return shape;
}

/* The prover and the separate verifier both link this file. The
   volatile pointer keeps each store. */
void zk_forget(void *data, size_t size) {
  volatile uint8_t *p = data;
  while (size--) *p++ = 0;
}

void z_store(uint8_t *p, uint32_t x) {
  unsigned i;
  for (i = 0; i < 4; i++) p[i] = (uint8_t)(x>>(24-8*i));
}

uint32_t z_load(const uint8_t *p) {
  return (uint32_t)p[0]<<24 | (uint32_t)p[1]<<16 | (uint32_t)p[2]<<8 | p[3];
}

int z_read(Zp *v, const uint8_t *p, unsigned n) {
  unsigned i;
  for (i = 0; i < n; i++) {
    v[i] = z_load(p+4*i);
    if (v[i] >= Z_P) return 0;
  }
  return 1;
}

void z_write(uint8_t *p, const Zp *v, unsigned n) {
  unsigned i;
  for (i = 0; i < n; i++) z_store(p+4*i,v[i]);
}

void z_leaf(StarkDigest *out, unsigned index, const uint8_t *leaf, const ZLayout *shape) {
  uint8_t pos[4];
  z_store(pos,index);
  sp_hash(out,Z_LEAF,pos,4,leaf,shape->leaf);
}

void z_node(StarkDigest *out, const StarkDigest *left, const StarkDigest *right) {
  sp_hash(out,Z_NODE,left->bytes,STARK_DIGEST,right->bytes,STARK_DIGEST);
}

void z_seed(StarkDigest *out, const uint8_t *proof, const ZLayout *shape) {
  sp_hash(out,Z_STATEMENT,proof,shape->roots,proof+shape->roots,shape->reply-shape->roots);
}

void z_response(StarkDigest *out, const StarkDigest *seed,
                const uint8_t *proof, const ZLayout *shape) {
  sp_hash(out,Z_RESPONSE,seed->bytes,STARK_DIGEST,proof+shape->reply,shape->open-shape->reply);
}

void z_coins(ZCoins *c, const StarkDigest *seed, unsigned tag, unsigned lane) {
  c->seed = *seed;
  c->tag = tag;
  c->lane = lane;
  c->next = 0;
  c->used = STARK_DIGEST;
}

static void refill(ZCoins *c) {
  uint8_t pos[8];
  z_store(pos,c->lane);
  z_store(pos+4,c->next++);
  sp_hash(&c->block,c->tag,c->seed.bytes,STARK_DIGEST,pos,8);
  c->used = 0;
}

int z_sample(ZCoins *c, Zp *out, unsigned n) {
  unsigned i = 0;
  while (i < n) {
    Zp x;
    if (c->used == STARK_DIGEST) {
      if (c->next >= 256) return 0;
      refill(c);
    }
    x = z_load(c->block.bytes+c->used) >> 1;
    c->used += 4;
    if (x < Z_P) out[i++] = x;
  }
  return 1;
}

/* One independently chosen position from each block of 16. */
void z_queries(unsigned *index, const StarkDigest *seed) {
  ZCoins c;
  unsigned i;
  z_coins(&c,seed,Z_QUERY,0);
  for (i = 0; i < Z_Q; i++) {
    if (c.used == STARK_DIGEST) refill(&c);
    index[i] = i*Z_BLOCK+(c.block.bytes[c.used++]&15);
  }
}

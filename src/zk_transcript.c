/* Fixed-length PTZ messages. Separate the input hash, ordered trees,
   two rounds of Fiat-Shamir and the final query stream. */
#include "zk_internal.h"

ZLayout z_layout(ZMode mode, ZSuite suite) {
  ZLayout shape;
  int wide = suite == Z_PTZ3;
  shape.suite = suite;
  shape.lanes = wide ? Z3_LANES : Z_LANES;
  shape.block = wide ? Z3_BLOCK : Z_BLOCK;
  shape.trees = Z_N/shape.block;
  shape.picks = wide ? Z3_PICKS : 1;
  shape.queries = shape.trees*shape.picks;
  shape.salt = wide ? Z3_SALT : Z_SALT;
  shape.digest = wide ? Z3_DIGEST : STARK_DIGEST;
  shape.roots = !wide && mode == Z_PUBLIC ? Z_ROOTS : Z_HEADER2;
  shape.reply = shape.roots+shape.trees*shape.digest;
  shape.open = shape.reply+shape.lanes*Z_STRIDE;
  shape.width = mode == Z_COMMITTED ? Z_WIDE : Z_WIDTH;
  shape.cols = shape.width+2*shape.lanes;
  shape.leaf = shape.salt+4*shape.cols;
  shape.path = shape.leaf+(wide ? Z3_HEIGHT : 4)*shape.digest;
  shape.size = shape.open+shape.queries*shape.path;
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

void z_leaf(ZDigest *out, unsigned index, const uint8_t *leaf, const ZLayout *shape) {
  uint8_t pos[4];
  z_store(pos,index);
  sp_xof(out->bytes,shape->digest,shape->suite == Z_PTZ3 ? Z3_LEAF : Z_LEAF,
         pos,4,leaf,shape->leaf);
}

void z_node(ZDigest *out, const ZDigest *left, const ZDigest *right, const ZLayout *shape) {
  sp_xof(out->bytes,shape->digest,shape->suite == Z_PTZ3 ? Z3_NODE : Z_NODE,
         left->bytes,shape->digest,right->bytes,shape->digest);
}

/* Encode every public input to the equations, including the eligibility
   mask. Do not hash C structs, pointers, padding or native byte order. */
static uint8_t *words(uint8_t *p, const uint64_t *v, unsigned n) {
  unsigned i;
  for (i = 0; i < n; i++, p += 8) {
    z_store(p,(uint32_t)(v[i]>>32));
    z_store(p+4,(uint32_t)v[i]);
  }
  return p;
}

void z_seed(ZFirst *out, const uint8_t *proof, const ZStatement *s) {
  const ZLayout *shape = &s->layout;
  if (shape->suite == Z_PTZ3) {
    uint8_t relation[8*(25+12+12)+LOOKUP_ROWS*(3+8*25)];
    uint8_t *p = words(relation,s->start,25);
    unsigned i;
    p = words(p,s->stop,12);
    p = words(p,s->result,12);
    for (i = 0; i < LOOKUP_ROWS; i++) {
      *p++ = (uint8_t)(s->token[i]>>8);
      *p++ = (uint8_t)s->token[i];
      *p++ = s->allowed[i];
      p = words(p,s->prefixes[i],25);
    }
    sp_xof(out->bytes,sizeof out->bytes,Z3_FIRST,proof,shape->reply,relation,sizeof relation);
    zk_forget(relation,sizeof relation);
  } else {
    sp_hash(&out->seed,Z_STATEMENT,proof,shape->roots,proof+shape->roots,shape->reply-shape->roots);
  }
}

void z_response(ZFinal *out, const ZFirst *seed,
                const uint8_t *proof, const ZLayout *shape) {
  const uint8_t *reply = proof+shape->reply;
  size_t n = shape->open-shape->reply;
  if (shape->suite == Z_PTZ3)
    sp_xof(out->bytes,sizeof out->bytes,Z3_FINAL,seed->bytes,Z3_DIGEST,reply,n);
  else sp_hash(&out->seed,Z_RESPONSE,seed->seed.bytes,STARK_DIGEST,reply,n);
}

void z_coins(ZCoins *c, const StarkDigest *seed, unsigned tag, unsigned lane) {
  c->stream = NULL;
  c->length = 0;
  c->fixed = 0;
  c->seed = *seed;
  c->tag = tag;
  c->lane = lane;
  c->next = 0;
  c->used = STARK_DIGEST;
}

void z_stream(ZCoins *c, const uint8_t *stream, unsigned length) {
  c->stream = stream;
  c->length = length;
  c->fixed = 1;
  c->used = 0;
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
    if (c->fixed) {
      if (!c->stream || c->used > c->length || c->length-c->used < 4) return 0;
      x = z_load(c->stream+c->used) >> 1;
    } else {
      if (c->used == STARK_DIGEST) {
        if (c->next >= 256) return 0;
        refill(c);
      }
      x = z_load(c->block.bytes+c->used) >> 1;
    }
    c->used += 4;
    if (x < Z_P) out[i++] = x;
  }
  return 1;
}

/* PTZ3 takes the first five distinct offsets in each independent strip.
   Exhaustion refuses the proof. Keep the original sampler for PTZ1/2. */
int z_queries(unsigned *index, const ZFinal *seed, const ZLayout *shape) {
  ZCoins c;
  unsigned i;
  if (shape->suite == Z_PTZ3) {
    for (i = 0; i < Z3_TREES; i++) {
      unsigned j, used = 0;
      uint64_t seen = 0;
      for (j = 0; j < Z3_DRAW && used < Z3_PICKS; j++) {
        unsigned offset = seed->bytes[i*Z3_DRAW+j] & (Z3_BLOCK-1);
        uint64_t bit = UINT64_C(1)<<offset;
        if (seen & bit) continue;
        seen |= bit;
        index[i*Z3_PICKS+used++] = i*Z3_BLOCK+offset;
      }
      if (used != Z3_PICKS) return 0;
    }
    return 1;
  }
  z_coins(&c,&seed->seed,Z_QUERY,0);
  for (i = 0; i < Z_Q; i++) {
    if (c.used == STARK_DIGEST) refill(&c);
    index[i] = i*Z_BLOCK+(c.block.bytes[c.used++]&15);
  }
  return 1;
}

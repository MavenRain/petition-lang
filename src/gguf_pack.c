/* Scatter each packed byte into an initially zero matrix. The inverse
   in gguf_unpack.c reads the complete set of coordinates separately. */
#include "gguf_codec.h"

static unsigned coordinate(Tensor id, unsigned p, unsigned n, unsigned k) {
  switch (id) {
  case TOKEN:
    if (k < 2304) return 64*(k/9)+38+k%9;
    k -= 2304;
    return 64*(256+k/2)+(k%2 ? 38 : k/2);
  case POSITION: return 64*(k/6)+32+k%6;
  case ATTN_NORM: case KEY: case FFN_NORM: case OUTPUT_NORM: return k;
  case QUERY: return 38;
  case VALUE: case ATTN_OUTPUT: return 65*k;
  case GATE: return 64*(k/7)+32+k%7;
  case UP: return 64*k+k/p;
  case DOWN: return 47*n*p+k;
  case OUTPUT: return 64*(k/9)+47+k%9;
  }
  return DENSE_LIMIT;
}

int dense_expand(const LookupTable *t, Tensor id, const uint8_t *packed, size_t size,
                 uint8_t *dense, size_t length) {
  DenseShape shape = dense_shape(t,id);
  unsigned k;
  if (!shape.name || size != shape.packed || length > DENSE_LIMIT ||
      length != shape.rows*shape.cols) return 0;
  memset(dense,0,length);
  for (k = 0; k < size; k++) {
    unsigned j = coordinate(id,t->bound+1u,t->n,k);
    if (j >= length) return 0;
    dense[j] = packed[k];
  }
  return 1;
}

RomError dense_observe(const LookupTable *t, const RomObservations *in, RomObservations *out) {
  uint8_t dense[DENSE_LIMIT];
  RomWeights w;
  RomBlock block;
  size_t nc, at;
  unsigned i;
  RomError e = rom_sizes(t,&w.size,&nc);
  if (e != ROM_OK) return e;
  if (!in || !out || in->size != w.size-ROM_HEADER) return W_SIZE;
  at = ROM_HEADER+2*t->n+ROM_TENSORS*ROM_DESCRIPTOR;
  if (at > w.size) return W_SIZE;
  memcpy(w.bytes+ROM_HEADER,in->body,at-ROM_HEADER);
  for (i = 1; i <= ROM_TENSORS; i++) {
    DenseShape s = dense_shape(t,(Tensor)i);
    size_t bytes = s.rows*s.cols, bad;
    if (s.packed > w.size-at ||
        !dense_expand(t,(Tensor)i,in->body+(at-ROM_HEADER),s.packed,dense,bytes) ||
        !dense_gather(t,(Tensor)i,dense,bytes,w.bytes+at,s.packed,&bad)) return W_WEIGHT;
    at += s.packed;
  }
  if (at != w.size || memcmp(w.bytes+ROM_HEADER,in->body,in->size)) return W_WEIGHT;
  e = rom_read_body(t,w.bytes,w.size,&block);
  if (e == ROM_OK) e = rom_compare(t,&block,out,NULL,NULL,(nc-ROM_CASES)/ROM_STRIDE);
  if (e != ROM_OK) return e;
  for (i = 0; i < t->n; i++) {
    const LookupTrace *a = &out->traces[i], *b = &in->traces[i];
    if (a->size != b->size || memcmp(a->bytes,b->bytes,a->size)) return W_TRACE;
  }
  out->size = in->size;
  memcpy(out->body,w.bytes+ROM_HEADER,in->size);
  return ROM_OK;
}

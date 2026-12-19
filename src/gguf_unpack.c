/* The reader computes the extents from the current snapshot. It
   never uses an offset, shape or mask supplied by the PTW prefix. */
#include "gguf_codec.h"

DenseShape dense_shape(const LookupTable *t, Tensor id) {
  unsigned n = t->n, p = t->bound+1u, h = n*p;
  DenseShape shapes[] = {
    {NULL,0,0,0},
    {"token",256+n,64,2304+2*n},
    {"position",p,64,6*p},
    {"attn_norm",1,64,64},
    {"attn_q",64,64,1},
    {"attn_k",64,64,32},
    {"attn_v",64,64,32},
    {"attn_output",64,64,32},
    {"ffn_norm",1,64,64},
    {"ffn_gate",h,64,7*h},
    {"ffn_up",h,64,h},
    {"ffn_down",64,h,9*h},
    {"output_norm",1,64,64},
    {"output",257,64,257*9}
  };
  return shapes[id >= TOKEN && id <= OUTPUT ? id : 0];
}

/* Read one interval per row, with one extra byte for an address
   embedding. Check even a completely omitted row. */
int dense_gather(const LookupTable *t, Tensor id, const uint8_t *dense, size_t length,
                 uint8_t *packed, size_t size, size_t *bad) {
  DenseShape shape = dense_shape(t,id);
  unsigned row;
  size_t pos = 0, at = 0;
  *bad = 0;
  if (!shape.name || length > DENSE_LIMIT || length != shape.rows*shape.cols ||
      size != shape.packed) return 0;
  for (row = 0; row < shape.rows; row++) {
    unsigned start = 0, count = 0, extra = shape.cols, col;
    switch (id) {
    case TOKEN:
      if (row < 256) { start = 38; count = 9; }
      else { start = row-256; count = 1; extra = 38; }
      break;
    case POSITION: start = 32; count = 6; break;
    case ATTN_NORM: case FFN_NORM: case OUTPUT_NORM: count = 64; break;
    case QUERY: start = 38; count = row == 0; break;
    case KEY: count = row == 0 ? 32 : 0; break;
    case VALUE: case ATTN_OUTPUT: start = row; count = row < 32; break;
    case GATE: start = 32; count = 7; break;
    case UP: start = row/(t->bound+1u); count = 1; break;
    case DOWN: count = row >= 47 && row <= 55 ? shape.cols : 0; break;
    case OUTPUT: start = 47; count = 9; break;
    }
    for (col = 0; col < shape.cols; col++, at++) {
      if ((col >= start && col-start < count) || col == extra) {
        if (pos >= size) return 0;
        packed[pos++] = dense[at];
      } else if (dense[at]) {
        *bad = at;
        return 0;
      }
    }
  }
  return pos == size && at == length;
}

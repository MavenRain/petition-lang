#ifndef PETITION_GGUF_INTERNAL_H
#define PETITION_GGUF_INTERNAL_H
#include "gguf.h"
#include "gguf_codec.h"
#include "store/hash.h"
#include <stdio.h>

#define G_ORIGINAL_MAX 64u
#define G_FIELDS (G_ORIGINAL_MAX+3u+2u*GGUF_ROUTES)
#define G_TENSORS (G_ORIGINAL_MAX+ROM_TENSORS*GGUF_ROUTES)
#define G_FIRST (1u << 20)
#define G_LAST (1152u << 10)
#define G_HEADER 24u
#define G_NAME_CAP 64u

typedef struct {
  char name[G_NAME_CAP];
  uint32_t rank, type, dim[4];
  size_t start, offset, length;
} GgufTensor;
typedef struct {
  unsigned keys, tensors, alignment;
  size_t metadata, directory, data, length;
  char key[G_FIELDS][G_NAME_CAP];
  GgufTensor tensor[G_TENSORS];
  size_t digest, binding[GGUF_ROUTES], cert[GGUF_ROUTES];
} GgufLayout;

static inline int gguf_fail(GgufError *e, const char *code, size_t byte, unsigned id) {
  e->code = code;
  e->byte = byte;
  e->id = id;
  return 0;
}

static inline size_t gguf_prefix(const GgufRoute *r) {
  return ROM_HEADER+2*r->program.table->n+ROM_DESCRIPTOR*ROM_TENSORS;
}

/* Call only with the checked alignments, all powers of two. */
static inline size_t gguf_pad(size_t end, unsigned a) {
  return (a-end%a)%a;
}

static inline int gguf_name(char out[G_NAME_CAP], unsigned id, const char *field) {
  int n = snprintf(out,G_NAME_CAP,"petition.%u.%s",id,field);
  return n > 0 && (unsigned)n < G_NAME_CAP;
}

int gguf_request(const GgufRequest *req, GgufError *error);
int gguf_layout(GgufBytes input, const GgufLayout *original,
                const GgufRequest *req, GgufLayout *result, GgufError *error);
#endif

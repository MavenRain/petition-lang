/* Fixed profile 1. The guest has no file system or program key. */
#ifndef PETITION_GGUF_CODEC_H
#define PETITION_GGUF_CODEC_H
#include "rom_internal.h"

#define DENSE_LIMIT (ROM_CHANNELS*ROM_HIDDEN)
#define DENSE_GROUPS(n,p) (256u+(n)+(p)+3u+256u+3u*(n)*(p)+257u)

typedef struct {
  const char *name;
  unsigned rows, cols, packed;
} DenseShape;

/* These helpers take one checked table and one ID in TOKEN..OUTPUT. */
DenseShape dense_shape(const LookupTable *t, Tensor id);
int dense_gather(const LookupTable *t, Tensor id, const uint8_t *dense, size_t length,
                 uint8_t *packed, size_t size, size_t *bad);
int dense_expand(const LookupTable *t, Tensor id, const uint8_t *packed, size_t size,
                 uint8_t *dense, size_t length);
RomError dense_observe(const LookupTable *t, const RomObservations *in, RomObservations *out);
#endif

#ifndef PETITION_ROM_INTERNAL_H
#define PETITION_ROM_INTERNAL_H

#include "rom.h"
#include <limits.h>
#include <string.h>

#if CHAR_BIT != 8 || INT_MAX < 2147483647 || UINT_MAX < 4294967295u || SIZE_MAX < 4294967295u
#error "The integer profile requires octets and at least 32-bit int and size_t."
#endif

#define ROM_CHANNELS 64u
#define ROM_SLOTS (LOOKUP_BOUND+1u)
#define ROM_HIDDEN (LOOKUP_ROWS*ROM_SLOTS)
#define ROM_CASES 128u
#define ROM_STRIDE 12u
#define ROM_DESCRIPTOR 20u

/* The numeric values are the wire IDs. Each mask is fixed by its ID. */
typedef enum {
  TOKEN = 1, POSITION, ATTN_NORM, QUERY, KEY, VALUE, ATTN_OUTPUT,
  FFN_NORM, GATE, UP, DOWN, OUTPUT_NORM, OUTPUT
} Tensor;
#define ROM_TENSORS 13u

typedef struct {
  unsigned n, slots;
  const uint8_t *map;
  const uint8_t *matrix[ROM_TENSORS+1];
} RomBlock;

typedef struct {
  uint16_t input, symbol;
  uint8_t position, halt, top, second;
} Decision;
typedef struct {
  LookupAddress address;
  unsigned count;
  Decision steps[ROM_SLOTS];
} Decisions;

static inline unsigned rom_word(const uint8_t *p) {
  return ((unsigned)p[0] << 8) | p[1];
}

static inline void rom_put(uint8_t *p, unsigned x) {
  p[0] = (uint8_t)(x >> 8);
  p[1] = (uint8_t)(x & 255u);
}

static inline void rom_put32(uint8_t *p, size_t x) {
  rom_put(p, (unsigned)(x >> 16));
  rom_put(p+2, (unsigned)(x & 65535u));
}

static inline int32_t coefficient(uint8_t b) {
  return b < 128 ? (int32_t)b : (int32_t)b-256;
}

/* Only the reader constructs a RomBlock. The calculation has no
   table, reference output, trace, case list or claimed row length. */
RomError rom_decide(const RomBlock *block, uint16_t input, Decisions *result);
RomError rom_read_body(const LookupTable *t, const uint8_t *w, size_t nw, RomBlock *block);
RomError rom_compare(const LookupTable *t, const RomBlock *block, RomObservations *observations,
                     uint8_t *issue, const uint8_t *check, size_t cases);
RomError rom_cases(const RomProgram *p, const uint8_t *w, size_t nw,
                   uint8_t *out, size_t count);

#endif

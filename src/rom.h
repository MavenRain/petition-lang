/* One local bounded comparison. A RomProgram comes from a checked
   table and its resolved entry record. The key is never a display name. */
#ifndef PETITION_ROM_H
#define PETITION_ROM_H

#include "lookup.h"

#define ROM_RULES 6
#define ROM_RECORD 2
#define ROM_HEADER 96u
#define ROM_WEIGHT_LIMIT 40590u
#define ROM_CERT_LIMIT 24704u

typedef enum {
  ROM_OK, W_SIZE, W_FORMAT, W_PROGRAM, W_TABLE, W_ROUTE, W_MAP, W_INPUT,
  W_CONTEXT, W_PREDICT, W_TENSOR, W_ARITH, W_SHAPE, W_OFFSET, W_WEIGHT,
  W_WINNER, W_SYMBOL, W_STOP, W_CERT, W_CASE, W_POSITION, W_FEEDBACK, W_TRACE
} RomError;

typedef struct {
  const LookupTable *table;
  uint8_t key[32];
} RomProgram;

typedef struct { size_t size; uint8_t bytes[ROM_WEIGHT_LIMIT]; } RomWeights;
typedef struct { size_t size; uint8_t bytes[ROM_CERT_LIMIT]; } RomCertificate;
/* The two coefficient observations together recover the whole body.
   The separate resolved-program envelope is absent in the guest. */
typedef struct {
  size_t size;
  uint8_t body[ROM_WEIGHT_LIMIT - ROM_HEADER];
  LookupTrace traces[LOOKUP_ROWS];
} RomObservations;

const char *rom_code(RomError error);
const char *rom_cause(RomError error);
RomError rom_sizes(const LookupTable *t, size_t *nw, size_t *nc);
RomError rom_compile(const RomProgram *p, RomWeights *w, RomCertificate *c);
RomError rom_certify(const RomProgram *p, const uint8_t *w, size_t nw, RomCertificate *c);
RomError rom_check(const RomProgram *p, const uint8_t *w, size_t nw, const uint8_t *c, size_t nc);
/* Kernel observation only. It cannot issue a certificate. */
RomError rom_observe(const LookupTable *t, RomObservations *out);

#endif

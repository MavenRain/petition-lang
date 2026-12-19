/* The only external table input is a length-delimited PIT1 frame.
   Use the immutable result of lookup_prepare for all other operations. */
#ifndef PETITION_LOOKUP_H
#define PETITION_LOOKUP_H

#include "kernel/url.h"

#define LOOKUP_ROWS 32u
#define LOOKUP_BOUND 63u
#define LOOKUP_STOP 256u
#define LOOKUP_VERSION 1u
#define LOOKUP_DECODING 1u
#define LOOKUP_FRAME (9u + 166u + 5u + LOOKUP_ROWS * (6u + 2u * LOOKUP_BOUND))
#define TRACE_START 46u
#define TRACE_STRIDE 7u
#define TRACE_LIMIT (TRACE_START + LOOKUP_BOUND + TRACE_STRIDE * (LOOKUP_BOUND + 1u))

typedef enum {
  LK_OK, LK_TABLE, LK_TABLE_INDEX, LK_TOKEN, LK_RECORD, LK_INPUT, LK_CONTEXT,
  LK_PREDICT, LK_POSITION, LK_HALT, LK_TRACE_SIZE, LK_TRACE_INIT,
  LK_TRACE_INDEX, LK_FEEDBACK, LK_EMIT, LK_STOP, LK_OUTPUT, LK_PADDING
} LookupError;

typedef struct {
  unsigned inputs, context, predictions;
  size_t trace_bytes;
} LookupBudget;

typedef struct { uint16_t token; uint8_t row; } LookupAddress;
typedef struct {
  LookupAddress address;
  uint8_t position, halt;
  uint16_t input;
} LookupState;
typedef struct { uint16_t symbol; LookupState state; } LookupStep;
typedef struct { uint8_t length, bytes[LOOKUP_BOUND]; } LookupOutput;
typedef struct { size_t size; uint8_t bytes[TRACE_LIMIT]; } LookupTrace;
typedef struct { uint16_t token; LookupOutput payload; } LookupRecord;
typedef struct {
  unsigned n, bound;
  size_t size;
  uint8_t label[32], wire[LOOKUP_FRAME];
  LookupRecord records[LOOKUP_ROWS];
} LookupTable;

const char *lookup_code(LookupError e);
const char *lookup_cause(LookupError e);
size_t lookup_trace_size(unsigned bound);
int lookup_hex(const unsigned char *p, size_t size, unsigned char *out, size_t capacity);
LookupError lookup_prepare(LookupTable *out, const Repository *repo, unsigned n, unsigned bound,
                           const unsigned char *p, size_t size, LookupBudget limits);
LookupError lookup_select(const LookupTable *t, const unsigned *tokens, size_t count, LookupState *out);
LookupError lookup_count(const LookupTable *t, const LookupState *s, unsigned *position);
LookupError lookup_emit(const LookupTable *t, const LookupState *s, LookupStep *out);
LookupError lookup_run(const LookupTable *t, LookupAddress a, LookupTrace *out);
LookupError lookup_reference(const LookupTable *t, LookupAddress a, LookupTrace *out);
LookupError lookup_check(const LookupTable *t, LookupAddress a, const uint8_t *p, size_t size);

#endif

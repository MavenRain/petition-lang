/* SELECT, COUNT, EMIT and the checks on a complete physical trace. */
#include <string.h>
#include "lookup.h"

static const LookupOutput *record(const LookupTable *t, LookupAddress a) {
  if (!t || t->n > LOOKUP_ROWS || t->bound > LOOKUP_BOUND || a.row >= t->n ||
      a.token <= LOOKUP_STOP || a.token != t->records[a.row].token ||
      t->records[a.row].payload.length > t->bound) return NULL;
  return &t->records[a.row].payload;
}

LookupError lookup_select(const LookupTable *t, const unsigned *tokens, size_t count, LookupState *out) {
  unsigned i;
  if (count != 1 || !tokens || !out) return LK_INPUT;
  if (!t || !t->n || t->n > LOOKUP_ROWS || t->bound > LOOKUP_BOUND) return LK_TABLE;
  for (i = 0; i < t->n; i++) {
    if (*tokens == t->records[i].token) {
      LookupState s = {{(uint16_t)*tokens, (uint8_t)i}, 0, 0, (uint16_t)*tokens};
      if (!record(t, s.address)) return LK_TOKEN;
      *out = s;
      return LK_OK;
    }
  }
  return LK_TOKEN;
}

LookupError lookup_count(const LookupTable *t, const LookupState *s, unsigned *position) {
  const LookupOutput *w;
  if (!s || !position) return LK_INPUT;
  if (s->halt) return LK_HALT;
  w = record(t, s->address);
  if (!w) return LK_TOKEN;
  if (s->position > w->length) return LK_POSITION;
  if (s->input != (s->position ? w->bytes[s->position-1] : s->address.token)) return LK_FEEDBACK;
  *position = s->position;
  return LK_OK;
}

LookupError lookup_emit(const LookupTable *t, const LookupState *s, LookupStep *out) {
  unsigned p;
  const LookupOutput *w;
  LookupStep step;
  LookupError e = lookup_count(t, s, &p);
  if (e != LK_OK) return e;
  if (!out) return LK_OUTPUT;
  w = &t->records[s->address.row].payload;
  step.state = *s;
  if (p < w->length) {
    step.symbol = w->bytes[p];
    step.state.input = step.symbol;
    step.state.position++;
  } else {
    step.symbol = LOOKUP_STOP;
    step.state.halt = 1;
  }
  *out = step;
  return LK_OK;
}

static unsigned word(const uint8_t *p) {
  return ((unsigned)p[0] << 8) | p[1];
}

static void write_word(uint8_t *p, uint16_t x) {
  p[0] = (uint8_t)(x >> 8);
  p[1] = (uint8_t)x;
}

/* Derive every cut and transition from the checked index. Do not
   follow a position, length or row pointer supplied by the trace. */
LookupError lookup_check(const LookupTable *t, LookupAddress a, const uint8_t *p, size_t size) {
  const LookupOutput *w = record(t, a);
  unsigned i, j, feedback = a.token;
  if (!w) return LK_TOKEN;
  if (!p || size != lookup_trace_size(t->bound)) return LK_TRACE_SIZE;
  if (memcmp(p, "PTR\1", 4) || p[4] != LOOKUP_VERSION || p[5] != LOOKUP_DECODING ||
      p[6] != t->n || p[7] != t->bound || p[43] || p[44]) return LK_TRACE_INIT;
  if (memcmp(p+8, t->label, 32) || word(p+40) != a.token || p[42] != a.row)
    return LK_TRACE_INDEX;
  if (p[45] != w->length || memcmp(p+TRACE_START, w->bytes, w->length)) return LK_OUTPUT;
  for (i = w->length; i < t->bound; i++) if (p[TRACE_START+i]) return LK_PADDING;
  for (i = 0; i <= t->bound; i++) {
    const uint8_t *row = p+TRACE_START+t->bound+TRACE_STRIDE*i;
    unsigned symbol;
    if (i > w->length) {
      for (j = 0; j < TRACE_STRIDE; j++) if (row[j] != 255) return LK_PADDING;
      continue;
    }
    if (row[0] != a.row) return LK_TRACE_INDEX;
    if (row[1] != i) return LK_POSITION;
    if (word(row+2) != feedback) return LK_FEEDBACK;
    symbol = word(row+4);
    if (i == w->length) {
      if (symbol != LOOKUP_STOP || row[6] != 1) return LK_STOP;
    } else {
      if (symbol == LOOKUP_STOP || row[6]) return LK_STOP;
      if (symbol != w->bytes[i] || symbol != p[TRACE_START+i]) return LK_EMIT;
      feedback = symbol;
    }
  }
  return LK_OK;
}

static void initialize(const LookupTable *t, LookupAddress a, LookupTrace *trace) {
  uint8_t *p = trace->bytes;
  memset(trace, 0, sizeof *trace);
  trace->size = lookup_trace_size(t->bound);
  memcpy(p, "PTR\1", 4);
  p[4] = LOOKUP_VERSION;
  p[5] = LOOKUP_DECODING;
  p[6] = (uint8_t)t->n;
  p[7] = (uint8_t)t->bound;
  memcpy(p+8, t->label, 32);
  write_word(p+40, a.token);
  p[42] = a.row;
  memset(p+TRACE_START+t->bound, 255, TRACE_STRIDE*(t->bound+1));
}

LookupError lookup_run(const LookupTable *t, LookupAddress a, LookupTrace *out) {
  LookupTrace result;
  LookupState s;
  unsigned i, token = a.token;
  LookupError e;
  if (!out) return LK_OUTPUT;
  e = lookup_select(t, &token, 1, &s);
  if (e != LK_OK) return e;
  if (a.row != s.address.row) return LK_TOKEN;
  initialize(t, a, &result);
  for (i = 0; i <= t->bound; i++) {
    LookupStep step;
    uint8_t *row = result.bytes+TRACE_START+t->bound+TRACE_STRIDE*i;
    e = lookup_emit(t, &s, &step);
    if (e != LK_OK) return e;
    row[0] = s.address.row;
    row[1] = s.position;
    write_word(row+2, s.input);
    write_word(row+4, step.symbol);
    row[6] = step.state.halt;
    if (step.state.halt) {
      result.bytes[45] = s.position;
      e = lookup_check(t, a, result.bytes, result.size);
      if (e == LK_OK) *out = result;
      return e;
    }
    if (i == t->bound) return LK_PREDICT;
    result.bytes[TRACE_START+i] = (uint8_t)step.symbol;
    s = step.state;
  }
  return LK_STOP;
}

/* Separate direct semantics. Scan the source again, without the
   decoded records, offsets, SELECT, COUNT, EMIT or a trace step. */
static unsigned read_pair(const uint8_t *p) {
  static const char alphabet[] = "0123456789abcdef";
  unsigned i, hi = 16, lo = 16;
  for (i = 0; i < 16; i++) {
    if (p[0] == alphabet[i]) hi = i;
    if (p[1] == alphabet[i]) lo = i;
  }
  return hi == 16 || lo == 16 ? 256 : 16*hi+lo;
}

LookupError lookup_reference(const LookupTable *t, LookupAddress a, LookupTrace *out) {
  const uint8_t *sep, *p;
  LookupTrace trace;
  unsigned i, j, length = 0;
  size_t pos;
  if (!out || !t || !t->n || t->n > LOOKUP_ROWS || t->bound > LOOKUP_BOUND ||
      t->size < 9 || t->size > LOOKUP_FRAME) return LK_TABLE;
  if (a.row >= t->n || a.token <= LOOKUP_STOP) return LK_TOKEN;
  p = t->wire;
  sep = memchr(p+9, '|', t->size-9);
  if (!sep) return LK_TABLE;
  pos = (size_t)(sep-p) + 1;
  if (t->size-pos < 4 || read_pair(p+pos) != t->n || read_pair(p+pos+2) != t->bound)
    return LK_TABLE;
  pos += 4;
  for (j = 0; j <= a.row; j++) {
    if (t->size-pos < 6) return LK_RECORD;
    if (j == a.row && (read_pair(p+pos) != a.token/256u || read_pair(p+pos+2) != a.token%256u))
      return LK_TOKEN;
    length = read_pair(p+pos+4);
    pos += 6;
    if (length > t->bound || 2*length > t->size-pos) return LK_RECORD;
    if (j < a.row) pos += 2*length;
  }
  initialize(t, a, &trace);
  trace.bytes[45] = (uint8_t)length;
  for (i = 0; i <= length; i++) {
    unsigned x = i ? read_pair(p+pos+2*(i-1)) : a.token;
    unsigned y = i == length ? LOOKUP_STOP : read_pair(p+pos+2*i);
    uint8_t *row = trace.bytes+TRACE_START+t->bound+i*TRACE_STRIDE;
    if (i < length) {
      if (y > 255) return LK_RECORD;
      trace.bytes[TRACE_START+i] = (uint8_t)y;
    }
    row[0] = a.row;
    row[1] = (uint8_t)i;
    write_word(row+2, (uint16_t)x);
    write_word(row+4, (uint16_t)y);
    row[6] = (uint8_t)(i == length);
  }
  *out = trace;
  return LK_OK;
}

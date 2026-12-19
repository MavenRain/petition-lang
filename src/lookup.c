/* Check the snapshot before allocating guest data or decoding payloads.
   All temporary storage has constant capacity, independent of the input. */
#include <string.h>
#include "lookup.h"
#include "store/hash.h"

static const struct { const char *code, *cause; } errors[] = {
  {"OK", "ok"},
  {"K_TABLE", "use a complete PIT1/1/1 frame with the exact sizes"},
  {"K_TABLE_INDEX", "use the canonical issues URL of this repository"},
  {"K_TOKEN", "use distinct address tokens from 257 through 65535 and select a known token"},
  {"K_RECORD", "check the record length and lower case hexadecimal data"},
  {"K_INPUT", "supply exactly one decimal address token without a preamble"},
  {"K_CONTEXT", "reserve the input and all feedback slots"},
  {"K_PREDICT", "reserve a prediction for every byte and the final stop"},
  {"K_POSITION", "use a position from zero through the length of this row"},
  {"K_HALT", "a halted state has no further step"},
  {"K_TRACE_SIZE", "use the exact trace size for this table"},
  {"K_TRACE_INIT", "check the trace version, sizes and initial state"},
  {"K_TRACE_INDEX", "use this table and the selected address throughout"},
  {"K_FEEDBACK", "use the selected token then the previous byte"},
  {"K_EMIT", "emit the exact byte at the current position"},
  {"K_STOP", "emit stop and halt exactly at the end of the record"},
  {"K_OUTPUT", "check the output length and bytes against the selected record"},
  {"K_PADDING", "use zero output padding and all ff after halt"}
};

const char *lookup_code(LookupError e) {
  return errors[e].code;
}

const char *lookup_cause(LookupError e) {
  return errors[e].cause;
}

size_t lookup_trace_size(unsigned bound) {
  if (bound > LOOKUP_BOUND) return 0;
  return TRACE_START + bound + TRACE_STRIDE * (bound+1);
}

static unsigned digit(uint8_t c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'a' && c <= 'f') return c - 'a' + 10u;
  return 16;
}

/* The caller has checked two or four available digits. */
static unsigned field(const uint8_t *p, unsigned width) {
  unsigned i, x = 0;
  for (i = 0; i < width; i++) {
    unsigned d = digit(p[i]);
    if (d == 16) return 65536u;
    x = (x << 4) | d;
  }
  return x;
}

int lookup_hex(const unsigned char *p, size_t size, unsigned char *out, size_t capacity) {
  size_t i;
  if (size % 2 || size/2 > capacity || size/2 > TRACE_LIMIT || (size && (!p || !out))) return 0;
  for (i = 0; i < size; i++) if (digit(p[i]) == 16) return 0;
  for (i = 0; i < size/2; i++) out[i] = (uint8_t)field(p+2*i, 2);
  return 1;
}

typedef struct {
  uint16_t token;
  uint8_t length;
  size_t offset;
} RowLayout;

static LookupError layout(RowLayout *rows, const Repository *repo, unsigned n, unsigned b,
                          const uint8_t *p, size_t size) {
  static const char prefix[] = "PIT1/1/1|";
  uint8_t url[LINK_LIMIT];
  size_t pos = sizeof prefix-1, len;
  Repository normalized;
  unsigned i, j;
  if (!p || size > LOOKUP_FRAME || size < pos || memcmp(p, prefix, pos)) return LK_TABLE;
  if (!repo) return LK_TABLE_INDEX;
  len = url_render(url, sizeof url, repo, URL_ISSUES);
  if (!len || len > 166 || size-pos <= len ||
      url_parse(url, len, URL_ISSUES, repo, &normalized) != URL_OK ||
      memcmp(p+pos, url, len) || p[pos+len] != '|') return LK_TABLE_INDEX;
  pos += len + 1;
  if (size-pos < 4+6*n || size-pos > 4+(6+2*b)*n ||
      field(p+pos, 2) != n || field(p+pos+2, 2) != b) return LK_TABLE;
  pos += 4;
  for (i = 0; i < n; i++) {
    unsigned token, length;
    if (size-pos < 6) return LK_RECORD;
    token = field(p+pos, 4);
    if (token <= LOOKUP_STOP || token > UINT16_MAX) return LK_TOKEN;
    for (j = 0; j < i; j++) if (rows[j].token == token) return LK_TOKEN;
    length = field(p+pos+4, 2);
    pos += 6;
    if (length > b || length > (size-pos)/2) return LK_RECORD;
    rows[i].token = (uint16_t)token;
    rows[i].length = (uint8_t)length;
    rows[i].offset = pos;
    for (j = 0; j < 2*length; j++) if (digit(p[pos+j]) == 16) return LK_RECORD;
    pos += 2*length;
  }
  return pos == size ? LK_OK : LK_RECORD;
}

LookupError lookup_prepare(LookupTable *out, const Repository *repo, unsigned n, unsigned bound,
                           const unsigned char *p, size_t size, LookupBudget limits) {
  RowLayout rows[LOOKUP_ROWS];
  LookupTable t;
  LookupTrace machine, direct;
  LookupError e;
  unsigned i, j;
  if (!out || !n || n > LOOKUP_ROWS || bound > LOOKUP_BOUND) return LK_TABLE;
  if (!limits.inputs) return LK_INPUT;
  if (limits.context < 1+bound) return LK_CONTEXT;
  if (limits.predictions < bound+1) return LK_PREDICT;
  if (limits.trace_bytes < lookup_trace_size(bound)) return LK_TRACE_SIZE;
  e = layout(rows, repo, n, bound, p, size);
  if (e != LK_OK) return e;
  memset(&t, 0, sizeof t);
  t.n = n;
  t.bound = bound;
  t.size = size;
  memcpy(t.wire, p, size);
  store_digest(t.wire, size, t.label);
  for (i = 0; i < n; i++) {
    LookupRecord *r = &t.records[i];
    r->token = rows[i].token;
    r->payload.length = rows[i].length;
    for (j = 0; j < r->payload.length; j++)
      r->payload.bytes[j] = (uint8_t)field(t.wire+rows[i].offset+2*j, 2);
  }
  for (i = 0; i < n; i++) {
    LookupAddress a = {rows[i].token, (uint8_t)i};
    e = lookup_run(&t, a, &machine);
    if (e != LK_OK) return e;
    e = lookup_reference(&t, a, &direct);
    if (e != LK_OK) return e;
    if (machine.size != direct.size || memcmp(machine.bytes, direct.bytes, direct.size)) return LK_EMIT;
  }
  *out = t;
  return LK_OK;
}

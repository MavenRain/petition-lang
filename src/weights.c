/* PTW version 1. Generate the canonical sparse matrices directly.
   The reader in rom_reader.c checks the encoded result. */
#include "rom_internal.h"
#include "store/hash.h"

typedef struct {
  RomWeights *w;
  unsigned next;
  size_t pos, dir, end;
  int invalid;
} Writer;

static void rom_header(uint8_t *p, const RomProgram *program, int cert, size_t size, size_t cut) {
  const LookupTable *t = program->table;
  unsigned slots = t->bound+1;
  memcpy(p, cert ? "PTC\1" : "PTW\1", 4);
  p[4] = ROM_RECORD;
  p[5] = ROM_RULES;
  p[6] = LOOKUP_VERSION;
  p[7] = LOOKUP_DECODING;
  p[8] = p[9] = p[10] = p[11] = 1;
  p[12] = (uint8_t)t->n;
  p[13] = (uint8_t)t->bound;
  p[14] = 1;
  p[15] = p[16] = (uint8_t)slots;
  p[17] = ROM_TENSORS;
  rom_put(p+18, LOOKUP_STOP);
  memcpy(p+20, program->key, 32);
  memcpy(p+52, t->label, 32);
  rom_put(p+84, t->n*slots);
  rom_put(p+86, ROM_CHANNELS);
  rom_put32(p+88, size);
  rom_put32(p+92, cut);
}

/* Sizes here are bounded by checked N and B. Each row-major stream
   must end exactly at the next cut before a new one can begin. */
static void begin(Writer *s, Tensor id, unsigned rows, unsigned columns, size_t length) {
  uint8_t *p;
  if (s->invalid || s->next != (unsigned)id || s->next > ROM_TENSORS ||
      rows > UINT16_MAX || columns > UINT16_MAX || s->pos != s->end ||
      s->pos > s->w->size || length > s->w->size-s->pos ||
      s->dir > s->pos || ROM_DESCRIPTOR > s->pos-s->dir) {
    s->invalid = 1;
    return;
  }
  p = s->w->bytes+s->dir;
  p[0] = (uint8_t)id;
  p[1] = 1;
  p[2] = 8;
  p[3] = 0;
  rom_put(p+4, rows);
  rom_put(p+6, columns);
  rom_put32(p+8, s->pos);
  rom_put32(p+12, length);
  p[16] = (uint8_t)id;
  p[17] = p[18] = p[19] = 1;
  s->dir += ROM_DESCRIPTOR;
  s->next++;
  s->end += length;
}

static void put(Writer *s, int value) {
  if (s->invalid || s->pos >= s->end || value < -128 || value > 127) {
    s->invalid = 1;
    return;
  }
  s->w->bytes[s->pos++] = (uint8_t)(value < 0 ? value+256 : value);
}

static int bit_sign(unsigned value, unsigned bit) {
  return value & (1u << bit) ? 1 : -1;
}

static void ones(Writer *s, Tensor id, unsigned rows, unsigned count) {
  unsigned i;
  begin(s, id, rows, ROM_CHANNELS, count);
  for (i = 0; i < count; i++) put(s, 1);
}

static RomError body(const LookupTable *t, RomWeights *w) {
  unsigned n = t->n, p = t->bound+1, h = n*p;
  size_t directory = ROM_HEADER+2*n, first = directory+ROM_TENSORS*ROM_DESCRIPTOR;
  Writer s = {w, 1, first, directory, first, 0};
  unsigned j, i, k;
  if (w->size < first || w->size > sizeof w->bytes) return W_SIZE;
  for (i = 0; i < n; i++) rom_put(w->bytes+ROM_HEADER+2*i, t->records[i].token);
  begin(&s, TOKEN, 256+n, ROM_CHANNELS, 2304+2*n);
  for (i = 0; i < 256; i++) {
    put(&s, 1);
    for (k = 0; k < 8; k++) put(&s, bit_sign(i,k));
  }
  for (i = 0; i < 2*n; i++) put(&s, 1);
  begin(&s, POSITION, p, ROM_CHANNELS, 6*p);
  for (i = 0; i < p; i++)
    for (k = 0; k < 6; k++) put(&s, bit_sign(i,k));
  ones(&s, ATTN_NORM, 1, 64);
  begin(&s, QUERY, ROM_CHANNELS, ROM_CHANNELS, 1);
  put(&s, 8);
  ones(&s, KEY, 64, 32);
  ones(&s, VALUE, 64, 32);
  ones(&s, ATTN_OUTPUT, 64, 32);
  ones(&s, FFN_NORM, 1, 64);
  begin(&s, GATE, h, ROM_CHANNELS, 7*h);
  for (i = 0; i < h; i++) {
    for (k = 0; k < 6; k++) put(&s, 3*bit_sign(i%p,k));
    put(&s, -15);
  }
  ones(&s, UP, h, h);
  begin(&s, DOWN, ROM_CHANNELS, h, 9*h);
  for (k = 0; k < 9; k++) {
    for (j = 0; j < n; j++) {
      const LookupOutput *r = &t->records[j].payload;
      for (i = 0; i < r->length; i++) put(&s, bit_sign(r->bytes[i],k));
      put(&s, bit_sign(LOOKUP_STOP,k));
      for (i = r->length+1u; i < p; i++) put(&s, 0);
    }
  }
  ones(&s, OUTPUT_NORM, 1, 64);
  begin(&s, OUTPUT, 257, ROM_CHANNELS, 257*9);
  for (i = 0; i < 257; i++)
    for (k = 0; k < 9; k++) put(&s, bit_sign(i,k));
  if (s.invalid || s.dir != first || s.next != ROM_TENSORS+1 ||
      s.pos != s.end || s.end != w->size) return W_OFFSET;
  return ROM_OK;
}

RomError rom_certify(const RomProgram *p, const uint8_t *w, size_t nw, RomCertificate *c) {
  RomCertificate tmp;
  size_t expected, cases;
  RomError e;
  if (!p || !w || !c) return W_SIZE;
  e = rom_sizes(p->table,&expected,&tmp.size);
  if (e != ROM_OK) return e;
  if (nw != expected) return W_SIZE;
  cases = (tmp.size-ROM_CASES)/ROM_STRIDE;
  e = rom_cases(p,w,nw,tmp.bytes+ROM_CASES,cases);
  if (e != ROM_OK) return e;
  rom_header(tmp.bytes,p,1,tmp.size,cases);
  store_digest(w,nw,tmp.bytes+96);
  e = rom_check(p,w,nw,tmp.bytes,tmp.size);
  if (e != ROM_OK) return e;
  c->size = tmp.size;
  memcpy(c->bytes,tmp.bytes,tmp.size);
  return ROM_OK;
}

RomError rom_compile(const RomProgram *p, RomWeights *w, RomCertificate *c) {
  RomWeights tmp;
  size_t nc;
  RomError e;
  if (!p || !w || !c) return W_SIZE;
  e = rom_sizes(p->table, &tmp.size, &nc);
  if (e != ROM_OK) return e;
  rom_header(tmp.bytes,p,0,tmp.size,ROM_HEADER+2*p->table->n);
  e = body(p->table, &tmp);
  if (e == ROM_OK) e = rom_certify(p,tmp.bytes,tmp.size,c);
  if (e != ROM_OK) return e;
  w->size = tmp.size;
  memcpy(w->bytes,tmp.bytes,tmp.size);
  return ROM_OK;
}

RomError rom_observe(const LookupTable *t, RomObservations *out) {
  RomWeights w;
  RomBlock block;
  RomObservations tmp;
  size_t nc;
  RomError e;
  if (!out) return W_SIZE;
  e = rom_sizes(t, &w.size, &nc);
  if (e == ROM_OK) e = body(t,&w);
  /* No resolved envelope exists in the guest. Read only the body. */
  if (e == ROM_OK) e = rom_read_body(t,w.bytes,w.size,&block);
  if (e == ROM_OK) e = rom_compare(t,&block,&tmp,NULL,NULL,(nc-ROM_CASES)/ROM_STRIDE);
  if (e == ROM_OK) {
    out->size = w.size-ROM_HEADER;
    memcpy(out->body,w.bytes+ROM_HEADER,out->size);
    memcpy(out->traces,tmp.traces,t->n*sizeof *tmp.traces);
  }
  return e;
}

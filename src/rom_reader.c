/* An independent reader for the complete PTW and PTC streams.
   Never follow an offset, shape or count supplied by a file. */
#include "rom_internal.h"
#include "store/hash.h"

static const struct { const char *code, *cause; } reasons[] = {
  {"OK", "ok"},
  {"W_SIZE", "supply both complete files at the exact sizes"},
  {"W_FORMAT", "use PTW and PTC version 1 with machine and decoding 1"},
  {"W_PROGRAM", "rebuild for the resolved program and current checking rules"},
  {"W_TABLE", "use the same checked PIT frame, N and B"},
  {"W_ROUTE", "require one route to block 1 for this entry"},
  {"W_MAP", "keep the complete ordered token map"},
  {"W_INPUT", "use one address input"},
  {"W_CONTEXT", "reserve exactly B+1 context slots and use p+1"},
  {"W_PREDICT", "reserve exactly B+1 predictions"},
  {"W_TENSOR", "use all 13 tensor IDs and masks in order"},
  {"W_ARITH", "use signed 8-bit storage and integer profile 1"},
  {"W_SHAPE", "check the exact channel, row and column counts"},
  {"W_OFFSET", "pack the tensors at the required consecutive offsets"},
  {"W_WEIGHT", "check each coefficient and all unused columns"},
  {"W_WINNER", "require the unique maximum and runner-up scores"},
  {"W_SYMBOL", "check each winning symbol against the reference"},
  {"W_STOP", "use stop 256 and halt exactly once at the end"},
  {"W_CERT", "bind the complete encoded weight bytes"},
  {"W_CASE", "cover each address and every reachable position in order"},
  {"W_POSITION", "use the exact position for this prefix"},
  {"W_FEEDBACK", "use the first token and each previous winning byte"},
  {"W_TRACE", "compare the full output, terminal state and padded trace"}
};

const char *rom_code(RomError e) {
  return reasons[e].code;
}

const char *rom_cause(RomError e) {
  return reasons[e].cause;
}

static uint32_t number(const uint8_t *p) {
  return (uint32_t)rom_word(p) << 16 | rom_word(p+2);
}

RomError rom_sizes(const LookupTable *t, size_t *nw, size_t *nc) {
  unsigned i, j, slots, count = 0;
  size_t w, c;
  if (!t || !t->n || t->n > LOOKUP_ROWS || t->bound > LOOKUP_BOUND ||
      t->size < 9 || t->size > LOOKUP_FRAME) return W_TABLE;
  if (!nw || !nc) return W_SIZE;
  slots = t->bound+1;
  for (i = 0; i < t->n; i++) {
    const LookupRecord *r = t->records+i;
    if (r->payload.length > t->bound) return W_TABLE;
    if (r->token <= LOOKUP_STOP) return W_MAP;
    for (j = 0; j < i; j++) if (t->records[j].token == r->token) return W_MAP;
    count += r->payload.length+1u;
  }
  w = 5262u + 4*t->n + 6*slots + 17*t->n*slots;
  c = ROM_CASES + ROM_STRIDE*count;
  if (w > ROM_WEIGHT_LIMIT || c > ROM_CERT_LIMIT) return W_SIZE;
  *nw = w;
  *nc = c;
  return ROM_OK;
}

/* The caller has checked exact file lengths. Check every field
   before any dependent payload, including both repeated bindings. */
static RomError envelope(const RomProgram *p, const uint8_t *data, size_t size, int cert) {
  const LookupTable *t = p->table;
  if (memcmp(data, cert ? "PTC\1" : "PTW\1", 4) ||
      data[6] != LOOKUP_VERSION || data[7] != LOOKUP_DECODING) return W_FORMAT;
  if (data[4] != ROM_RECORD || data[5] != ROM_RULES || memcmp(data+20,p->key,32))
    return W_PROGRAM;
  if (data[8] != 1) return W_ARITH;
  if (data[9] != 1 || data[10] != 1 || data[11] != 1) return W_ROUTE;
  if (data[12] != t->n || data[13] != t->bound || memcmp(data+52,t->label,32))
    return W_TABLE;
  if (data[14] != 1) return W_INPUT;
  if (data[15] != t->bound+1) return W_CONTEXT;
  if (data[16] != t->bound+1) return W_PREDICT;
  if (data[17] != ROM_TENSORS) return W_TENSOR;
  if (rom_word(data+18) != LOOKUP_STOP) return W_STOP;
  if (rom_word(data+84) != t->n*(1+t->bound) || rom_word(data+86) != ROM_CHANNELS)
    return W_SHAPE;
  if (number(data+88) != size) return W_SIZE;
  if (cert) {
    if (number(data+92) != (size-ROM_CASES)/ROM_STRIDE) return W_CASE;
  } else if (number(data+92) != ROM_HEADER+2*t->n) return W_OFFSET;
  return ROM_OK;
}

static int bits(const uint8_t *p, unsigned value, unsigned count, int unit) {
  unsigned i;
  for (i = 0; i < count; i++) {
    if (coefficient(p[i]) != (value%2 ? unit : -unit)) return 0;
    value /= 2;
  }
  return value == 0;
}

static int units(const uint8_t *p, unsigned n) {
  unsigned i;
  for (i = 0; i < n; i++) if (p[i] != 1) return 0;
  return 1;
}

/* Check the complete arithmetic support. In particular no value
   from the PIT payload is used to decide the signs of live columns. */
static int valid_codes(const LookupTable *t, const RomBlock *b) {
  const uint8_t *const *m = b->matrix;
  unsigned i, j, p = b->slots, h = b->n*p;
  for (i = 0; i < 256; i++) {
    const uint8_t *e = m[TOKEN]+9*i;
    if (e[0] != 1 || !bits(e+1,i,8,1)) return 0;
  }
  if (!units(m[TOKEN]+2304,2*b->n)) return 0;
  for (i = 0; i < p; i++) if (!bits(m[POSITION]+6*i,i,6,1)) return 0;
  if (!units(m[ATTN_NORM],64) || m[QUERY][0] != 8 || !units(m[KEY],32) ||
      !units(m[VALUE],32) || !units(m[ATTN_OUTPUT],32) || !units(m[FFN_NORM],64) ||
      !units(m[UP],h) || !units(m[OUTPUT_NORM],64)) return 0;
  for (i = 0; i < h; i++) {
    const uint8_t *g = m[GATE]+7*i;
    int live = i%p <= t->records[i/p].payload.length;
    if (!bits(g,i%p,6,3) || coefficient(g[6]) != -15) return 0;
    for (j = 0; j < 9; j++) {
      int32_t x = coefficient(m[DOWN][j*h+i]);
      if (live ? (x != 1 && x != -1) : x != 0) return 0;
    }
  }
  for (i = 0; i <= LOOKUP_STOP; i++)
    if (!bits(m[OUTPUT]+9*i,i,9,1)) return 0;
  return 1;
}

/* The public C boundary takes a checked, immutable table. Also reject
   inconsistent copies before trusting an index or payload. */
static int frame(const LookupTable *t) {
  LookupTable fresh;
  LookupBudget budget = {1, ROM_SLOTS, ROM_SLOTS, TRACE_LIMIT};
  Repository repo;
  const uint8_t *url = t->wire+9;
  const uint8_t *bar = memchr(url, '|', t->size-9);
  unsigned i;
  if (!bar || bar-url < 7 ||
      url_parse(url,(size_t)(bar-url)-7,URL_BASE,NULL,&repo) != URL_OK ||
      lookup_prepare(&fresh,&repo,t->n,t->bound,t->wire,t->size,budget) != LK_OK ||
      memcmp(t->label,fresh.label,32)) return 0;
  for (i = 0; i < t->n; i++) {
    const LookupRecord *x = t->records+i, *y = fresh.records+i;
    if (x->token != y->token || x->payload.length != y->payload.length ||
        memcmp(x->payload.bytes,y->payload.bytes,x->payload.length)) return 0;
  }
  return 1;
}

static RomError directory(const LookupTable *t, const uint8_t *w, size_t nw, RomBlock *b) {
  unsigned n = t->n, p = t->bound+1, h = n*p, i;
  struct Shape { unsigned rows, cols, size; };
  const struct Shape shapes[ROM_TENSORS] = {
    {256+n,64,256*9+2*n}, {p,64,6*p}, {1,64,64}, {64,64,1},
    {64,64,32}, {64,64,32}, {64,64,32}, {1,64,64}, {h,64,7*h},
    {h,64,h}, {64,h,9*h}, {1,64,64}, {257,64,257*9}
  };
  size_t dir = ROM_HEADER+2*n, pos = dir+ROM_DESCRIPTOR*ROM_TENSORS;
  if (pos > nw) return W_SIZE;
  b->n = n;
  b->slots = p;
  b->map = w+ROM_HEADER;
  for (i = 0; i < n; i++)
    if (rom_word(b->map+2*i) != t->records[i].token) return W_MAP;
  for (i = 0; i < ROM_TENSORS; i++) {
    const struct Shape *s = shapes+i;
    const uint8_t *d = w+dir+i*ROM_DESCRIPTOR;
    if (d[0] != i+1 || d[16] != i+1 || d[17] != 1) return W_TENSOR;
    if (d[19] != 1) return W_ROUTE;
    if (d[1] != 1 || d[2] != 8 || d[3] || d[18] != 1) return W_ARITH;
    if (rom_word(d+4) != s->rows || rom_word(d+6) != s->cols) return W_SHAPE;
    if (number(d+8) != pos || number(d+12) != s->size || s->size > nw-pos) return W_OFFSET;
    b->matrix[i+1] = w+pos;
    pos += s->size;
  }
  return pos == nw ? ROM_OK : W_OFFSET;
}

RomError rom_read_body(const LookupTable *t, const uint8_t *w, size_t nw, RomBlock *block) {
  RomBlock b = {0};
  size_t expected, nc;
  RomError e = rom_sizes(t,&expected,&nc);
  if (e != ROM_OK) return e;
  if (!block || !w || nw != expected) return W_SIZE;
  if (!frame(t)) return W_TABLE;
  e = directory(t,w,nw,&b);
  if (e != ROM_OK) return e;
  if (!valid_codes(t,&b)) return W_WEIGHT;
  *block = b;
  return ROM_OK;
}

static RomError verify_case(const uint8_t *c, LookupAddress a, const Decision *d) {
  if (c[0] != a.row) return W_CASE;
  if (c[1] != d->position) return W_POSITION;
  if (rom_word(c+2) != a.token) return W_MAP;
  if (rom_word(c+4) != d->input) return W_FEEDBACK;
  if (rom_word(c+6) != d->symbol) return W_SYMBOL;
  if (c[8] != d->halt) return W_STOP;
  if (c[9] != d->top || c[10] != d->second) return W_WINNER;
  if (c[11] != d->position+1) return W_CONTEXT;
  return ROM_OK;
}

static void put_case(uint8_t *p, LookupAddress a, const Decision *d) {
  p[0] = a.row;
  p[1] = d->position;
  rom_put(p+2, a.token);
  rom_put(p+4, d->input);
  rom_put(p+6, d->symbol);
  p[8] = d->halt;
  p[9] = d->top;
  p[10] = d->second;
  p[11] = (uint8_t)(d->position+1);
}

/* Build both padding regions and every trace field independently
   of the reference. Only a verified complete sequence can enter. */
static void trace_of(const LookupTable *t, const Decisions *seq, LookupTrace *out) {
  unsigned i;
  uint8_t *p = out->bytes, *rows = p+TRACE_START+t->bound;
  memset(out,0,sizeof *out);
  out->size = lookup_trace_size(t->bound);
  memcpy(p,"PTR\1",4);
  p[4] = LOOKUP_VERSION;
  p[5] = LOOKUP_DECODING;
  p[6] = (uint8_t)t->n;
  p[7] = (uint8_t)t->bound;
  memcpy(p+8,t->label,32);
  rom_put(p+40,seq->address.token);
  p[42] = seq->address.row;
  p[45] = (uint8_t)(seq->count-1);
  memset(rows,255,TRACE_STRIDE*(t->bound+1));
  for (i = 0; i < seq->count; i++) {
    const Decision *d = seq->steps+i;
    uint8_t *r = rows+TRACE_STRIDE*i;
    r[0] = seq->address.row;
    r[1] = d->position;
    rom_put(r+2,d->input);
    rom_put(r+4,d->symbol);
    r[6] = d->halt;
    if (!d->halt) p[TRACE_START+i] = (uint8_t)d->symbol;
  }
}

RomError rom_compare(const LookupTable *t, const RomBlock *block, RomObservations *observations,
                     uint8_t *issue, const uint8_t *check, size_t cases) {
  unsigned j, i;
  size_t index = 0;
  for (j = 0; j < t->n; j++) {
    LookupAddress a = {t->records[j].token, (uint8_t)j};
    Decisions seq = {0};
    LookupTrace actual, reference;
    RomError e = rom_decide(block,a.token,&seq);
    if (!seq.count) return e == ROM_OK ? W_CASE : e;
    if (seq.address.row != j || seq.address.token != a.token) return W_MAP;
    if (seq.count > t->bound+1) return W_PREDICT;
    if (lookup_reference(t,a,&reference) != LK_OK) return W_TABLE;
    /* Check earlier decisions even if a subsequent prediction failed.
       This identifies an omitted stop before a zero tail. */
    for (i = 0; i < seq.count; i++) {
      const Decision *d = seq.steps+i;
      const uint8_t *r = reference.bytes+TRACE_START+t->bound+TRACE_STRIDE*i;
      if (i > reference.bytes[45] || d->halt != r[6]) return W_STOP;
      if (d->position != i) return W_POSITION;
      if (d->input != rom_word(r+2)) return W_FEEDBACK;
      if (d->symbol != rom_word(r+4)) return W_SYMBOL;
      if (index >= cases) return W_CASE;
      if (check) {
        RomError claim = verify_case(check+ROM_STRIDE*index,a,d);
        if (claim != ROM_OK) return claim;
      }
      if (issue) put_case(issue+ROM_STRIDE*index,a,d);
      index++;
    }
    if (e != ROM_OK) return e;
    if (!seq.steps[seq.count-1].halt || seq.count != 1u+reference.bytes[45]) return W_STOP;
    trace_of(t,&seq,&actual);
    if (actual.size != reference.size || memcmp(actual.bytes,reference.bytes,actual.size) ||
        lookup_check(t,a,actual.bytes,actual.size) != LK_OK) return W_TRACE;
    if (observations) observations->traces[j] = actual;
  }
  return index == cases ? ROM_OK : W_CASE;
}

RomError rom_check(const RomProgram *p, const uint8_t *w, size_t nw, const uint8_t *c, size_t nc) {
  size_t expect_w, expect_c;
  RomBlock block;
  RomError e;
  uint8_t digest[32];
  if (!p || !w || !c) return W_SIZE;
  e = rom_sizes(p->table,&expect_w,&expect_c);
  if (e != ROM_OK) return e;
  if (nw != expect_w || nc != expect_c) return W_SIZE;
  e = envelope(p,w,nw,0);
  if (e == ROM_OK) e = envelope(p,c,nc,1);
  if (e != ROM_OK) return e;
  store_digest(w,nw,digest);
  if (memcmp(digest,c+96,32)) return W_CERT;
  e = rom_read_body(p->table,w,nw,&block);
  if (e != ROM_OK) return e;
  return rom_compare(p->table,&block,NULL,NULL,c+ROM_CASES,(nc-ROM_CASES)/ROM_STRIDE);
}

RomError rom_cases(const RomProgram *p, const uint8_t *w, size_t nw,
                   uint8_t *out, size_t count) {
  RomBlock block;
  size_t expected, nc;
  RomError e;
  if (!p || !w || !out) return W_SIZE;
  e = rom_sizes(p->table,&expected,&nc);
  if (e != ROM_OK) return e;
  if (nw != expected || count != (nc-ROM_CASES)/ROM_STRIDE) return W_SIZE;
  e = envelope(p,w,nw,0);
  if (e == ROM_OK) e = rom_read_body(p->table,w,nw,&block);
  if (e != ROM_OK) return e;
  return rom_compare(p->table,&block,NULL,out,NULL,count);
}

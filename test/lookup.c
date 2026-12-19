/* Build the expected rows from source values. Do not use the decoder
   or a trace writer to determine the expected position or symbol. */
#include "lookup.h"
#include "store/hash.h"
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static unsigned checks, tables, addresses, predictions, mutations, seen[256];
static Repository repo = {1, 1, {'a'}, {'x'}};
static const LookupBudget limits = {1, 64, 64, 557};
static const char header[] = "PIT1/1/1|https://github.com/a/x/issues|";

static void require_at(int ok, const char *what, unsigned line) {
  checks++;
  if (!ok) {
    fprintf(stderr, "lookup check %u failed at line %u, %s\n", checks, line, what);
    exit(1);
  }
}

#define MUST(x) require_at((x), #x, __LINE__)

typedef struct {
  unsigned n, b;
  unsigned token[32], length[32];
  unsigned char data[32][63];
  unsigned char wire[4405];
  size_t size;
} Fixture;

static void digits(Fixture *f, unsigned x, unsigned width) {
  static const char h[] = "0123456789abcdef";
  while (width) {
    width--;
    MUST(f->size < sizeof f->wire);
    f->wire[f->size++] = (unsigned char)h[(x >> (4*width)) & 15];
  }
}

static void fixture(Fixture *f, unsigned n, unsigned b, int full) {
  unsigned j, i;
  f->n = n;
  f->b = b;
  f->size = sizeof header - 1;
  memcpy(f->wire, header, f->size);
  digits(f, n, 2);
  digits(f, b, 2);
  for (j = 0; j < n; j++) {
    f->token[j] = !j ? 257 : j == n-1 ? 65535 : 9999 - 71*j;
    f->length[j] = full || j == n-1 ? b : j*b/(n-1);
    digits(f, f->token[j], 4);
    digits(f, f->length[j], 2);
    for (i = 0; i < f->length[j]; i++) {
      f->data[j][i] = (unsigned char)(j*63 + i);
      digits(f, f->data[j][i], 2);
    }
  }
}

static unsigned word(const unsigned char *p) {
  return p[0]*256u + p[1];
}

static void compare(const Fixture *f, const LookupTable *table, unsigned j) {
  LookupTrace machine, direct;
  LookupState s;
  LookupStep next;
  unsigned char label[32];
  unsigned i, l = f->length[j], pos, u = f->token[j];
  const unsigned char *p;
  MUST(lookup_select(table, &u, 1, &s) == LK_OK);
  MUST(s.address.row == j && s.address.token == u && !s.halt && !s.position && s.input == u);
  MUST(lookup_run(table, s.address, &machine) == LK_OK);
  MUST(lookup_reference(table, s.address, &direct) == LK_OK);
  p = machine.bytes;
  MUST(machine.size == 53 + 8*f->b && direct.size == machine.size);
  MUST(!memcmp(p, direct.bytes, machine.size));
  MUST(lookup_check(table, s.address, p, machine.size) == LK_OK);
  store_digest(f->wire, f->size, label);
  MUST(!memcmp(p, "PTR\1\1\1", 6) && p[6] == f->n && p[7] == f->b);
  MUST(!memcmp(p+8, label, 32) && word(p+40) == u);
  MUST(p[42] == j && !p[43] && !p[44] && p[45] == l);
  for (i = 0; i < f->b; i++) MUST(p[46+i] == (i < l ? f->data[j][i] : 0));
  for (i = 0; i <= f->b; i++) {
    const unsigned char *row = p + 46 + f->b + 7*i;
    if (i > l) {
      unsigned k;
      for (k = 0; k < 7; k++) MUST(row[k] == 255);
    } else {
      unsigned y = i == l ? 256 : f->data[j][i];
      unsigned x = i ? f->data[j][i-1] : u;
      MUST(lookup_count(table, &s, &pos) == LK_OK && pos == i);
      MUST(row[0] == j && row[1] == i && word(row+2) == x);
      MUST(word(row+4) == y && row[6] == (i == l));
      MUST(lookup_emit(table, &s, &next) == LK_OK && next.symbol == y);
      MUST(next.state.position == (i < l ? i+1 : l) && next.state.halt == (i == l));
      MUST(next.state.input == (i < l ? y : x));
      MUST(next.state.address.row == j && next.state.address.token == u);
      if (i < l) seen[y]++;
      s = next.state;
      predictions++;
    }
  }
  MUST(s.halt && s.position == l);
  MUST(lookup_count(table, &s, &pos) == LK_HALT);
  MUST(lookup_emit(table, &s, &next) == LK_HALT);
  addresses++;
}

static void cover(void) {
  Fixture f;
  LookupTable t;
  unsigned n, b, j;
  for (n = 1; n <= 32; n++) {
    for (b = 0; b <= 63; b++) {
      LookupBudget exact = {1, b+1, b+1, 53+8*b};
      fixture(&f, n, b, 0);
      MUST(lookup_prepare(&t, &repo, n, b, f.wire, f.size, exact) == LK_OK);
      for (j = 0; j < n; j++) compare(&f, &t, j);
      tables++;
    }
  }
  fixture(&f, 32, 63, 1);
  MUST(lookup_prepare(&t, &repo, 32, 63, f.wire, f.size, limits) == LK_OK);
  for (j = 0; j < 32; j++) compare(&f, &t, j);
  tables++;
  for (j = 0; j < 256; j++) MUST(seen[j] != 0);
}

/* Use the actual largest frame, including the two largest names.
   Form it independently of the link layout and rendering routines. */
static void largest(void) {
  static const char prefix[] = "PIT1/1/1|https://github.com/";
  Fixture f;
  Repository r = {39, 100, {0}, {0}};
  LookupTable t;
  LookupState s;
  unsigned j, token;
  size_t offset = sizeof prefix-1;
  memset(r.owner, 'a', 39);
  memset(r.name, 'x', 100);
  fixture(&f, 32, 63, 1);
  MUST(f.size - (sizeof header-1) == 4228);
  memmove(f.wire+176, f.wire+sizeof header-1, 4228);
  memcpy(f.wire, prefix, offset);
  memcpy(f.wire+offset, r.owner, 39);
  f.wire[offset+39] = '/';
  memcpy(f.wire+offset+40, r.name, 100);
  memcpy(f.wire+offset+140, "/issues|", 8);
  f.size = offset+148+4228;
  MUST(f.size == 4404 && f.size == LOOKUP_FRAME);
  MUST(lookup_prepare(&t, &r, 32, 63, f.wire, f.size, limits) == LK_OK);
  MUST(t.size == f.size && !memcmp(t.wire, f.wire, f.size));
  for (j = 0; j < 32; j++) compare(&f, &t, j);
  tables++;
  for (token = 0; token <= 65535; token++) {
    LookupError e = lookup_select(&t, &token, 1, &s);
    for (j = 0; j < 32 && token != f.token[j]; j++) {}
    if (j == 32) MUST(e == LK_TOKEN);
    else MUST(e == LK_OK && s.address.row == j && s.address.token == token);
  }
  MUST(lookup_prepare(&t, &r, 32, 63, f.wire, 4403, limits) == LK_RECORD);
  f.wire[4404] = '0';
  MUST(lookup_prepare(&t, &r, 32, 63, f.wire, 4405, limits) == LK_TABLE);
  f.wire[offset+139] = 'X';
  MUST(lookup_prepare(&t, &r, 32, 63, f.wire, 4404, limits) == LK_TABLE_INDEX);
  f.wire[offset+139] = 'x';
  r.owner_size = 40;
  MUST(lookup_prepare(&t, &r, 32, 63, f.wire, 4404, limits) == LK_TABLE_INDEX);
  r.owner_size = 39;
  r.name_size = 101;
  MUST(lookup_prepare(&t, &r, 32, 63, f.wire, 4404, limits) == LK_TABLE_INDEX);
}

static void bounded_hex(void) {
  unsigned char bytes[557], text[1116], saved[557];
  size_t i;
  memset(text, 'f', sizeof text);
  MUST(lookup_hex(text, 1114, bytes, sizeof bytes));
  for (i = 0; i < sizeof bytes; i++) MUST(bytes[i] == 255);
  memcpy(saved, bytes, sizeof bytes);
  memset(text, '0', sizeof text);
  MUST(!lookup_hex(text, 1116, bytes, sizeof bytes));
  MUST(!lookup_hex(text, 1114, bytes, 556));
  MUST(!lookup_hex(text, 1113, bytes, sizeof bytes));
  MUST(!lookup_hex(text, SIZE_MAX-1, bytes, SIZE_MAX));
  MUST(!lookup_hex(NULL, 2, bytes, sizeof bytes));
  MUST(!lookup_hex(text, 2, NULL, sizeof bytes));
  text[1113] = 'A';
  MUST(!lookup_hex(text, 1114, bytes, sizeof bytes));
  MUST(!memcmp(saved, bytes, sizeof bytes));
  MUST(lookup_hex(NULL, 0, NULL, 0));
}

static void rejected(const Fixture *f, size_t size, LookupBudget budget, LookupError want) {
  LookupTable t;
  unsigned char before[sizeof t];
  LookupError e;
  memset(&t, 0xa5, sizeof t);
  memcpy(before, &t, sizeof t);
  e = lookup_prepare(&t, &repo, f->n, f->b, f->wire, size, budget);
  MUST(e != LK_OK && (want == LK_OK || e == want));
  MUST(!memcmp(&t, before, sizeof t));
}

static void boundary(void) {
  Fixture f;
  LookupBudget budget = limits;
  LookupTable t;
  LookupState s, bad;
  LookupStep step;
  size_t i, base = sizeof header - 1;
  unsigned tokens[2] = {257, 65535};
  fixture(&f, 2, 63, 0);
  budget.inputs = 0;
  rejected(&f, f.size, budget, LK_INPUT);
  budget = limits;
  budget.context = 63;
  rejected(&f, f.size, budget, LK_CONTEXT);
  budget = limits;
  budget.predictions = 63;
  rejected(&f, f.size, budget, LK_PREDICT);
  budget = limits;
  budget.trace_bytes = 556;
  rejected(&f, f.size, budget, LK_TRACE_SIZE);
  for (i = 0; i < f.size; i++) rejected(&f, i, limits, LK_OK);
  rejected(&f, f.size+1, limits, LK_OK);
  rejected(&f, SIZE_MAX, limits, LK_TABLE);
  for (i = 0; i < f.size; i++) {
    unsigned char original = f.wire[i];
    f.wire[i] = 0;
    rejected(&f, f.size, limits, LK_OK);
    f.wire[i] = original;
  }
  MUST(lookup_prepare(&t, &repo, 2, 63, f.wire, f.size, limits) == LK_OK);
  MUST(lookup_select(&t, NULL, 0, &s) == LK_INPUT);
  MUST(lookup_select(&t, tokens, 2, &s) == LK_INPUT);
  MUST(lookup_select(&t, tokens, SIZE_MAX, &s) == LK_INPUT);
  tokens[0] = 256;
  MUST(lookup_select(&t, tokens, 2, &s) == LK_INPUT);
  MUST(lookup_select(&t, tokens, 1, &s) == LK_TOKEN);
  tokens[0] = 65536u + 257u;
  MUST(lookup_select(&t, tokens, 1, &s) == LK_TOKEN);
  tokens[0] = 258;
  MUST(lookup_select(&t, tokens, 1, &s) == LK_TOKEN);
  MUST(lookup_select(&t, tokens+1, 1, &s) == LK_OK);
  bad = s;
  bad.position = 64;
  MUST(lookup_emit(&t, &bad, &step) == LK_POSITION);
  bad = s;
  bad.input = 257;
  MUST(lookup_emit(&t, &bad, &step) == LK_FEEDBACK);
  bad = s;
  bad.address.row = 2;
  MUST(lookup_emit(&t, &bad, &step) == LK_TOKEN);
  bad.address.row = 0;
  MUST(lookup_emit(&t, &bad, &step) == LK_TOKEN);
  memcpy(f.wire+base+10, "0101", 4);
  rejected(&f, f.size, limits, LK_TOKEN);
  memcpy(f.wire+base+10, "0100", 4);
  rejected(&f, f.size, limits, LK_TOKEN);
  memcpy(f.wire+base+10, "ffff40", 6);
  rejected(&f, f.size, limits, LK_RECORD);
  f.n = 0;
  rejected(&f, f.size, limits, LK_TABLE);
  f.n = 33;
  rejected(&f, f.size, limits, LK_TABLE);
  f.n = UINT_MAX;
  rejected(&f, f.size, limits, LK_TABLE);
  f.n = 2;
  f.b = 64;
  rejected(&f, f.size, limits, LK_TABLE);
  f.b = UINT_MAX;
  rejected(&f, f.size, limits, LK_TABLE);
}

static void altered(const LookupTable *t, LookupAddress a, LookupTrace v,
                    size_t field, unsigned char to, LookupError want) {
  MUST(field < v.size && v.bytes[field] != to);
  v.bytes[field] = to;
  MUST(lookup_check(t, a, v.bytes, v.size) == want);
}

static void corrupt(void) {
  Fixture f;
  LookupTable t, other;
  LookupTrace v, w;
  LookupState s;
  LookupAddress a;
  unsigned which, bit, j;
  size_t i;
  fixture(&f, 32, 63, 0);
  MUST(lookup_prepare(&t, &repo, 32, 63, f.wire, f.size, limits) == LK_OK);
  /* Empty, two bytes, 63 bytes. Every bit is significant, even after halt. */
  for (which = 0; which < 3; which++) {
    j = which < 2 ? which : 31;
    MUST(lookup_select(&t, &f.token[j], 1, &s) == LK_OK);
    a = s.address;
    MUST(lookup_run(&t, a, &v) == LK_OK && v.size == 557);
    for (i = 0; i < v.size; i++) {
      MUST(lookup_check(&t, a, v.bytes, i) == LK_TRACE_SIZE);
      for (bit = 0; bit < 8; bit++) {
        w = v;
        w.bytes[i] ^= (unsigned char)(1u << bit);
        MUST(lookup_check(&t, a, w.bytes, w.size) != LK_OK);
        mutations++;
      }
    }
    MUST(lookup_check(&t, a, v.bytes, v.size+1) == LK_TRACE_SIZE);
    MUST(lookup_check(&t, a, v.bytes, SIZE_MAX) == LK_TRACE_SIZE);
    MUST(v.bytes[109+7*f.length[j]+6] == 1);
    MUST(word(v.bytes+109+7*f.length[j]+4) == 256);
  }
  MUST(lookup_select(&t, &f.token[1], 1, &s) == LK_OK);
  a = s.address;
  MUST(lookup_run(&t, a, &v) == LK_OK);
  altered(&t, a, v, 3, 2, LK_TRACE_INIT);
  altered(&t, a, v, 4, 2, LK_TRACE_INIT);
  altered(&t, a, v, 5, 2, LK_TRACE_INIT);
  altered(&t, a, v, 8, (unsigned char)(v.bytes[8]^1), LK_TRACE_INDEX);
  altered(&t, a, v, 42, 0, LK_TRACE_INDEX);
  altered(&t, a, v, 43, 1, LK_TRACE_INIT);
  altered(&t, a, v, 44, 1, LK_TRACE_INIT);
  altered(&t, a, v, 45, 255, LK_OUTPUT);
  altered(&t, a, v, 46, 0, LK_OUTPUT);
  altered(&t, a, v, 48, 1, LK_PADDING);
  altered(&t, a, v, 109, 0, LK_TRACE_INDEX);
  altered(&t, a, v, 110, 1, LK_POSITION);
  altered(&t, a, v, 111, 0, LK_FEEDBACK);
  altered(&t, a, v, 114, 5, LK_EMIT);
  altered(&t, a, v, 115, 1, LK_STOP);
  altered(&t, a, v, 119, 64, LK_FEEDBACK);
  altered(&t, a, v, 127, 0, LK_STOP);
  altered(&t, a, v, 129, 0, LK_STOP);
  altered(&t, a, v, 130, 0, LK_PADDING);
  w = v;
  memcpy(w.bytes+109, v.bytes+123, 7);
  w.bytes[110] = 0;
  memcpy(w.bytes+111, v.bytes+111, 2);
  MUST(lookup_check(&t, a, w.bytes, w.size) == LK_STOP);
  w = v;
  memcpy(w.bytes+130, v.bytes+123, 7);
  MUST(lookup_check(&t, a, w.bytes, w.size) == LK_PADDING);
  w.bytes[127] = 0;
  w.bytes[129] = 0;
  MUST(lookup_check(&t, a, w.bytes, w.size) == LK_STOP);
  /* Change a different record. No selected byte or token changes. */
  f.wire[f.size-1] = f.wire[f.size-1] == '0' ? '1' : '0';
  MUST(lookup_prepare(&other, &repo, 32, 63, f.wire, f.size, limits) == LK_OK);
  MUST(lookup_check(&other, a, v.bytes, v.size) == LK_TRACE_INDEX);
  a.row = 255;
  MUST(lookup_run(&t, a, &w) == LK_TOKEN);
  MUST(lookup_reference(&t, a, &w) == LK_TOKEN);
  MUST(lookup_check(&t, a, v.bytes, v.size) == LK_TOKEN);
}

int main(void) {
  cover();
  largest();
  bounded_hex();
  boundary();
  corrupt();
  printf("S6 maximum 4404 bytes, 65536 input tokens, 557 trace bytes\n");
  printf("S6 table checks %u, tables %u, addresses %u, predictions %u, "
         "all 256 bytes, trace bit changes %u\n", checks, tables, addresses, predictions, mutations);
  return 0;
}

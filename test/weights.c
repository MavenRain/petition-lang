/* Check the entire profile using independently constructed cuts and
   coefficients. The dense calculation below uses no reader routines. */
#include "rom_internal.h"
#include "store/hash.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static unsigned checks, tables, addresses, predictions, bad, seen[257];
static LookupTable table;
static RomProgram program;
static RomWeights weights, copy;
static RomCertificate certificate, saved;
static unsigned length[32], token[32], offsets[14];
static uint8_t payload[32][63];
static const LookupBudget limits = {1, 64, 64, 557};

static void require(int ok, int line, const char *test) {
  checks++;
  if (!ok) {
    fprintf(stderr, "ROM failure at %d, %s (table %u)\n", line, test, tables);
    exit(1);
  }
}
#define MUST(x) require((x), __LINE__, #x)

static unsigned u16(const uint8_t *p) {
  return 256u*p[0] + p[1];
}

static unsigned u32(const uint8_t *p) {
  return 65536u*u16(p) + u16(p+2);
}

static void input(unsigned n, unsigned b, int full, int longest) {
  char frame[4405];
  Repository repo = {1, 1, {'a'}, {'x'}};
  unsigned i, j;
  int pos;
  if (longest) {
    repo.owner_size = 39;
    repo.name_size = 100;
    memset(repo.owner, 'a', 39);
    memset(repo.name, 'x', 100);
  }
  pos = snprintf(frame, sizeof frame, "PIT1/1/1|https://github.com/%.*s/%.*s/issues|%02x%02x",
                 (int)repo.owner_size, (char *)repo.owner, (int)repo.name_size, (char *)repo.name, n, b);
  MUST(pos > 0 && pos <= 180);
  for (j = 0; j < n; j++) {
    token[j] = j == 0 ? 257 : j+1 == n ? 65535 : 50000-171*j;
    length[j] = full ? b : j+1 == n ? b : 0;
    pos += snprintf(frame+pos, sizeof frame-pos, "%04x%02x", token[j], length[j]);
    for (i = 0; i < length[j]; i++) {
      payload[j][i] = (uint8_t)(63*j+i);
      pos += snprintf(frame+pos, sizeof frame-pos, "%02x", (unsigned)payload[j][i]);
    }
  }
  MUST(pos <= 4404 && (!longest || pos == 4404));
  MUST(lookup_prepare(&table, &repo, n, b, (const uint8_t *)frame, (size_t)pos, limits) == LK_OK);
  program.table = &table;
  /* A distinct caller identity. The CLI test also checks the actual PTN key. */
  for (i = 0; i < 32; i++) program.key[i] = (uint8_t)(i*13+7);
}

static void header(const uint8_t *p, size_t size, int cert) {
  MUST(!memcmp(p, cert ? "PTC\1\2\6\1\1" : "PTW\1\2\6\1\1", 8));
  MUST(u32(p+8) == 0x01010101u);
  MUST(p[12] == table.n && p[13] == table.bound && p[14] == 1);
  MUST(p[15] == table.bound+1 && p[16] == table.bound+1 && p[17] == 13);
  MUST(u16(p+18) == 256 && !memcmp(p+20, program.key, 32) && !memcmp(p+52, table.label, 32));
  MUST(u16(p+84) == table.n*(table.bound+1) && u16(p+86) == 64 && u32(p+88) == size);
}

static int sign(unsigned x, unsigned bit) {
  return ((x/(1u << bit))%2) ? 1 : -1;
}

static void layout(void) {
  unsigned n = table.n, p = table.bound+1, h = n*p;
  const unsigned rows[] = {256+n,p,1,64,64,64,64,1,h,h,64,1,257};
  const unsigned cols[] = {64,64,64,64,64,64,64,64,64,64,h,64,64};
  const unsigned sizes[] = {2304+2*n,6*p,64,1,32,32,32,64,7*h,h,9*h,64,2313};
  const uint8_t *w = weights.bytes;
  unsigned i, j, k, d = 96+2*n, at = d+260;
  MUST(weights.size == 5262+4*n+6*p+17*h);
  header(w, weights.size, 0);
  MUST(u32(w+92) == d);
  for (j = 0; j < n; j++) MUST(u16(w+96+2*j) == token[j]);
  for (i = 0; i < 13; i++) {
    const uint8_t *desc = w+d+20*i;
    MUST(desc[0] == i+1 && desc[1] == 1 && desc[2] == 8 && !desc[3]);
    MUST(u16(desc+4) == rows[i] && u16(desc+6) == cols[i]);
    MUST(u32(desc+8) == at && u32(desc+12) == sizes[i]);
    MUST(desc[16] == i+1 && desc[17] == 1 && desc[18] == 1 && desc[19] == 1);
    offsets[i+1] = at;
    at += sizes[i];
  }
  MUST(at == weights.size);
  at = offsets[1];
  for (i = 0; i < 256; i++) {
    MUST(w[at++] == 1);
    for (k = 0; k < 8; k++) MUST(w[at++] == (uint8_t)sign(i,k));
  }
  for (i = 0; i < 2*n; i++) MUST(w[at++] == 1);
  MUST(at == offsets[2]);
  for (i = 0; i < p; i++)
    for (k = 0; k < 6; k++) MUST(w[at++] == (uint8_t)sign(i,k));
  for (i = 0; i < 225; i++) MUST(w[at++] == (i == 64 ? 8 : 1));
  MUST(at == offsets[9]);
  for (i = 0; i < h; i++) {
    for (k = 0; k < 6; k++) MUST(w[at++] == (uint8_t)(sign(i%p,k)*3));
    MUST(w[at++] == 241);
  }
  for (i = 0; i < h; i++) MUST(w[at++] == 1);
  for (k = 0; k < 9; k++)
    for (j = 0; j < n; j++)
      for (i = 0; i < p; i++) {
        unsigned y = i < length[j] ? payload[j][i] : 256;
        MUST(w[at++] == (uint8_t)(i <= length[j] ? sign(y,k) : 0));
      }
  for (i = 0; i < 64; i++) MUST(w[at++] == 1);
  for (i = 0; i < 257; i++)
    for (k = 0; k < 9; k++) MUST(w[at++] == (uint8_t)sign(i,k));
  MUST(at == weights.size);
}

static void cases(void) {
  uint8_t digest[32];
  const uint8_t *c = certificate.bytes;
  unsigned i, j, at = 128;
  header(c, certificate.size, 1);
  store_digest(weights.bytes, weights.size, digest);
  MUST(!memcmp(digest, c+96, 32));
  for (j = 0; j < table.n; j++) {
    addresses++;
    for (i = 0; i <= length[j]; i++) {
      unsigned y = i < length[j] ? payload[j][i] : 256;
      MUST(at+12 <= certificate.size && c[at] == j && c[at+1] == i);
      MUST(u16(c+at+2) == token[j]);
      MUST(u16(c+at+4) == (i ? payload[j][i-1] : token[j]));
      MUST(u16(c+at+6) == y && c[at+8] == (y == 256));
      MUST(c[at+9] == 18 && c[at+10] == 14 && c[at+11] == i+1);
      seen[y]++;
      predictions++;
      at += 12;
    }
  }
  MUST(at == certificate.size && u32(c+92) == (at-128)/12);
}

static void answer(unsigned n, unsigned b, int full, int longest) {
  size_t nw, nc;
  input(n, b, full, longest);
  MUST(rom_sizes(&table, &nw, &nc) == ROM_OK);
  MUST(rom_compile(&program, &weights, &certificate) == ROM_OK);
  MUST(nw == weights.size && nc == certificate.size);
  layout();
  cases();
  MUST(rom_check(&program, weights.bytes, nw, certificate.bytes, nc) == ROM_OK);
  tables++;
}

/* Expand every implicit zero for a small independent calculation.
   Scores and case fields must follow from these encoded values. */
static int scalar(int id, unsigned k) {
  unsigned v = weights.bytes[offsets[id]+k];
  return (int)(v ^ 128u) - 128;
}

static int dot(const int *x, const int *y, unsigned n) {
  int v = 0;
  while (n) {
    n--;
    v += x[n]*y[n];
  }
  return v;
}

static void rms(int *x, int id) {
  int ss = dot(x, x, 64), d = 1, i;
  MUST(ss > 0 && ss <= 335);
  while (d*d*64 < ss) d++;
  for (i = 0; i < 64; i++) {
    int v = x[i]*scalar(id,(unsigned)i);
    int z = abs(v), u = (2*z+d)/(2*d);
    if ((2*z)% (2*d) == d && (u%2)) u--;
    x[i] = v < 0 ? -u : u;
  }
}

static void dense(void) {
  int gate[64][64] = {{0}}, up[64][64] = {{0}}, down[64][64] = {{0}};
  int word[257][64] = {{0}}, q[64] = {0}, k[64] = {0};
  unsigned i, j, h, a, p, slots = table.bound+1, width = table.n*slots;
  unsigned at = 128;
  MUST(width <= 64);
  q[38] = scalar(4,0);
  for (i = 0; i < 32; i++) k[i] = scalar(5,i);
  for (h = 0; h < width; h++) {
    for (i = 0; i < 7; i++) gate[h][32+i] = scalar(9,7*h+i);
    up[h][h/slots] = scalar(10,h);
    for (i = 0; i < 9; i++) down[47+i][h] = scalar(11,i*width+h);
  }
  for (i = 0; i < 257; i++)
    for (j = 0; j < 9; j++) word[i][47+j] = scalar(13,9*i+j);
  for (a = 0; a < table.n; a++) {
    int context[64][64] = {{0}};
    unsigned input_id = 256+a;
    for (p = 0; p < slots; p++) {
      int x[64] = {0}, hidden[64] = {0};
      int best = -1000, next = -1000, attn = -1000;
      unsigned route = 0, winner = 0;
      if (input_id >= 256) {
        x[input_id-256] = scalar(1,2304+2*(input_id-256));
        x[38] = scalar(1,2305+2*(input_id-256));
      } else {
        for (j = 0; j < 9; j++) x[38+j] = scalar(1,9*input_id+j);
      }
      for (j = 0; j < 6; j++) x[32+j] += scalar(2,6*p+j);
      memcpy(context[p], x, sizeof x);
      rms(context[p], 3);
      for (i = 0; i <= p; i++) {
        int score = dot(q,context[p],64)*dot(k,context[i],64)/8;
        if (score > attn) {
          attn = score;
          route = i;
        } else MUST(attn > score);
      }
      MUST(route == 0 && attn == 1);
      for (i = 0; i < 32; i++) x[i] += scalar(7,i)*scalar(6,i)*context[route][i];
      rms(x,8);
      for (h = 0; h < width; h++) {
        int g = dot(gate[h], x, 64);
        MUST(g <= -3 || g == 3);
        hidden[h] = (g > 0 ? g : 0)*dot(up[h],x,64);
      }
      for (i = 0; i < 64; i++) x[i] += dot(down[i], hidden, 64);
      rms(x,12);
      for (i = 0; i < 257; i++) {
        int score = dot(word[i],x,64);
        if (score > best) {
          next = best;
          best = score;
          winner = i;
        } else if (score > next) next = score;
      }
      MUST(best > next && best == 18 && next == 14);
      MUST(at+12 <= certificate.size && winner == u16(certificate.bytes+at+6));
      at += 12;
      if (winner == 256) break;
      input_id = winner;
    }
    MUST(p == length[a]);
  }
  MUST(at == certificate.size);
}

static void rejected(RomError want, const uint8_t *w, size_t nw, const uint8_t *c, size_t nc) {
  RomError got = rom_check(&program, w, nw, c, nc);
  if (got != want) fprintf(stderr, "expected %s got %s at mutant %u\n",
                           rom_code(want), rom_code(got), bad);
  MUST(got == want);
  bad++;
}

/* Refresh the digest. A digest-only verifier would pass these. */
static void altered(unsigned offset, unsigned value, RomError want) {
  unsigned char original = weights.bytes[offset];
  MUST(offset < weights.size && original != value);
  weights.bytes[offset] = (uint8_t)value;
  store_digest(weights.bytes, weights.size, certificate.bytes+96);
  rejected(want, weights.bytes, weights.size, certificate.bytes, certificate.size);
  weights.bytes[offset] = original;
  store_digest(weights.bytes, weights.size, certificate.bytes+96);
}

static void claim(unsigned offset, RomError want) {
  MUST(offset < certificate.size);
  certificate.bytes[offset] ^= 1;
  rejected(want, weights.bytes, weights.size, certificate.bytes, certificate.size);
  certificate.bytes[offset] ^= 1;
}

static void malformed(void) {
  unsigned i, j, d = 100, h = 6;
  size_t nw = weights.size, nc = certificate.size;
  uint8_t *w = weights.bytes, *c = certificate.bytes;
  MUST(table.n == 2 && table.bound == 2 && !length[0] && length[1] == 2);
  MUST(rom_compile(&program, &copy, &saved) == ROM_OK);
  MUST(nw == copy.size && !memcmp(w,copy.bytes,nw));
  MUST(nc == saved.size && !memcmp(c,saved.bytes,nc));
  rejected(W_SIZE, NULL, nw, c, nc);
  rejected(W_SIZE, w, nw, NULL, nc);
  for (i = 0; i < nw; i++) rejected(W_SIZE, w, i, c, nc);
  for (i = 0; i < nc; i++) rejected(W_SIZE, w, nw, c, i);
  rejected(W_SIZE, w, nw+1, c, nc);
  rejected(W_SIZE, w, nw, c, nc+1);
  rejected(W_SIZE, w, (size_t)-1, c, nc);
  rejected(W_SIZE, w, nw, c, (size_t)-1);
  altered(0,0,W_FORMAT);
  altered(3,2,W_FORMAT);
  altered(4,1,W_PROGRAM);
  altered(5,4,W_PROGRAM);
  altered(6,2,W_FORMAT);
  altered(7,0,W_FORMAT);
  altered(8,2,W_ARITH);
  altered(9,0,W_ROUTE);
  altered(9,2,W_ROUTE);
  altered(10,2,W_ROUTE);
  altered(11,2,W_ROUTE);
  altered(12,33,W_TABLE);
  altered(13,64,W_TABLE);
  altered(14,0,W_INPUT);
  altered(14,2,W_INPUT);
  altered(15,2,W_CONTEXT);
  altered(16,2,W_PREDICT);
  altered(17,12,W_TENSOR);
  altered(17,14,W_TENSOR);
  altered(18,0,W_STOP);
  altered(20,99,W_PROGRAM);
  altered(52,w[52]^1,W_TABLE);
  altered(84,255,W_SHAPE);
  altered(87,65,W_SHAPE);
  altered(88,255,W_SIZE);
  altered(92,255,W_OFFSET);
  altered(96,0,W_MAP);
  altered(99,1,W_MAP);
  for (i = 0; i < 13; i++) {
    unsigned rec = d+20*i;
    altered(rec, i ? i : 2, W_TENSOR);
    altered(rec, 255, W_TENSOR);
    altered(rec+1, 2, W_ARITH);
    altered(rec+2, 4, W_ARITH);
    altered(rec+3, 1, W_ARITH);
    altered(rec+4, 255, W_SHAPE);
    altered(rec+7, 0, W_SHAPE);
    altered(rec+8, 255, W_OFFSET);
    altered(rec+11, w[rec+11]^1, W_OFFSET);
    altered(rec+12, 255, W_OFFSET);
    altered(rec+15, w[rec+15]^1, W_OFFSET);
    altered(rec+16, 0, W_TENSOR);
    altered(rec+17, 0, W_TENSOR);
    altered(rec+18, 0, W_ARITH);
    altered(rec+19, 2, W_ROUTE);
    altered(offsets[i+1],128,W_WEIGHT);
  }
  altered(offsets[1]+2,1,W_WEIGHT);
  altered(offsets[2]+6,255,W_WEIGHT);
  altered(offsets[9]+6,127,W_WEIGHT);
  altered(offsets[11]+1,1,W_WEIGHT);
  altered(offsets[11]+8*h,255,W_STOP);
  altered(offsets[11]+h+3,255,W_SYMBOL);
  altered(offsets[11]+8*h+5,255,W_STOP);
  altered(offsets[11]+5,1,W_WINNER);
  program.key[12] ^= 1;
  rejected(W_PROGRAM, w, nw, c, nc);
  program.key[12] ^= 1;
  claim(0,W_FORMAT);
  claim(5,W_PROGRAM);
  claim(8,W_ARITH);
  claim(9,W_ROUTE);
  claim(51,W_PROGRAM);
  claim(52,W_TABLE);
  claim(91,W_SIZE);
  claim(95,W_CASE);
  claim(96,W_CERT);
  for (i = 128; i < nc; i += 12) {
    static const RomError fault[] = {
      W_CASE,W_POSITION,W_MAP,W_MAP,W_FEEDBACK,W_FEEDBACK,W_SYMBOL,W_SYMBOL,
      W_STOP,W_WINNER,W_WINNER,W_CONTEXT
    };
    for (j = 0; j < 12; j++) claim(i+j,fault[j]);
  }
  MUST(rom_check(&program,w,nw,c,nc) == ROM_OK);
}

static void token_domain(void) {
  RomBlock block;
  unsigned x, i, selected = 0;
  MUST(rom_read_body(&table,weights.bytes,weights.size,&block) == ROM_OK);
  for (x = 0; x <= 65535; x++) {
    Decisions seq;
    RomError e = rom_decide(&block,(uint16_t)x,&seq);
    for (i = 0; i < 32 && x != token[i]; i++) {}
    if (i < 32) {
      MUST(e == ROM_OK && seq.count == 64 && seq.address.row == i && seq.address.token == x);
      MUST(seq.steps[0].input == x && seq.steps[63].symbol == 256 && seq.steps[63].halt == 1);
      selected++;
    } else MUST(!seq.count && e == (x <= 256 ? W_INPUT : W_MAP));
  }
  MUST(selected == 32);
  printf("S7 select 65536 tokens, %u mapped, 257 byte and stop inputs refused\n",selected);
}

static void boundaries(void) {
  RomObservations values;
  size_t nw, nc;
  unsigned n, b, j;
  MUST(rom_sizes(NULL, &nw, &nc) == W_TABLE);
  for (n = 1; n <= 32; n++)
    for (b = 0; b <= 63; b++)
      answer(n, b, 0, 0);
  answer(32,63,1,1);
  MUST(table.size == 4404 && weights.size == 40590 && certificate.size == 24704);
  MUST(rom_observe(&table, &values) == ROM_OK);
  MUST(values.size == 40494 && values.size+96 == weights.size);
  MUST(memcmp(values.body,weights.bytes+96,values.size) == 0);
  token_domain();
  for (j = 0; j < 32; j++) {
    LookupAddress a = {(uint16_t)token[j], (uint8_t)j};
    LookupTrace t;
    MUST(lookup_reference(&table, a, &t) == LK_OK);
    MUST(t.size == values.traces[j].size && !memcmp(t.bytes, values.traces[j].bytes, t.size));
  }
  for (j = 0; j <= 256; j++) MUST(seen[j]);
  table.n = 33;
  MUST(rom_sizes(&table, &nw, &nc) == W_TABLE);
  table.n = 0;
  MUST(rom_sizes(&table, &nw, &nc) == W_TABLE);
  table.n = 32;
  table.bound = 64;
  MUST(rom_sizes(&table, &nw, &nc) == W_TABLE);
  table.bound = 63;
  table.records[31].payload.length = 64;
  MUST(rom_sizes(&table, &nw, &nc) == W_TABLE);
  table.records[31].payload.length = 63;
  table.records[31].token = table.records[0].token;
  MUST(rom_sizes(&table, &nw, &nc) == W_MAP);
  input(1,1,1,0);
  table.records[0].payload.bytes[0] ^= 1;
  MUST(rom_observe(&table,&values) == W_TABLE);
  MUST(values.size == 40494 && !memcmp(values.body,weights.bytes+96,values.size));
  memset(&copy, 0x37, sizeof copy);
  memset(&saved, 0x52, sizeof saved);
  MUST(rom_compile(&program, &copy, &saved) != ROM_OK);
  MUST(copy.bytes[0] == 0x37 && saved.bytes[0] == 0x52);
  input(1,1,1,0);
  table.wire[table.size-1] ^= 1;
  MUST(rom_compile(&program, &copy, &saved) != ROM_OK);
  MUST(copy.bytes[0] == 0x37 && saved.bytes[0] == 0x52);
}

int main(void) {
  answer(2,2,0,0);
  dense();
  malformed();
  answer(1,0,0,0);
  MUST(weights.size == 5289 && certificate.size == 140);
  dense();
  answer(1,63,1,0);
  dense();
  answer(32,1,1,0);
  dense();
  boundaries();
  MUST(tables == 2053 && addresses == 33860 && predictions == 100485 && bad == 5874);
  printf("S7 ROM %u checks, %u tables, %u addresses, %u decisions, %u refused variants\n",
         checks, tables, addresses, predictions, bad);
  return 0;
}

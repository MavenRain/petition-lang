/* Profile 1. This file sees only projected coefficients and a token.
   The reader has checked every matrix, dimension and code. The range
   argument in docs/WEIGHTS.md applies before the first multiplication. */
#include "rom_internal.h"

enum { X = 32, C = 38, F = 39, Y = 47 };
typedef struct {
  int32_t key;
  int32_t value[LOOKUP_ROWS];
} Memory;

/* Divisors are 1, 2, 3, 6 or 8. Magnitudes are at most 18. */
static int32_t nearest(int32_t x, int32_t d) {
  int32_t m = x < 0 ? -x : x, q = m/d, r = m%d;
  if (2*r > d || (2*r == d && q%2)) q++;
  return x < 0 ? -q : q;
}

static int normalize(int32_t *v, const uint8_t *gain, const int32_t *x) {
  unsigned i;
  int32_t sum = 0, d;
  for (i = 0; i < ROM_CHANNELS; i++) {
    if (x[i] < -6 || x[i] > 6) return 0;
    sum += x[i]*x[i];
  }
  if (sum < 1 || sum > 335) return 0;
  for (d = 1; d <= 3 && 64*d*d < sum; d++) {}
  if (d > 3) return 0;
  for (i = 0; i < ROM_CHANNELS; i++) v[i] = nearest(x[i]*coefficient(gain[i]), d);
  return 1;
}

/* Resolve the stored token map exactly once at SELECT. A feedback
   byte has its own embedding row and can never address a new record. */
static RomError select_address(const RomBlock *b, uint16_t token, LookupAddress *a) {
  unsigned i, row = b->n;
  if (token <= LOOKUP_STOP) return W_INPUT;
  for (i = 0; i < b->n; i++) {
    if (rom_word(b->map+2*i) != token) continue;
    if (row != b->n) return W_MAP;
    row = i;
  }
  if (row == b->n) return W_MAP;
  a->row = (uint8_t)row;
  a->token = token;
  return ROM_OK;
}

static void embed(const RomBlock *b, unsigned row, unsigned pos, unsigned input, int32_t *x) {
  const uint8_t *e = b->matrix[TOKEN];
  const uint8_t *p = b->matrix[POSITION]+6*pos;
  unsigned i;
  if (!pos) {
    x[row] = coefficient(e[2304+2*row]);
    x[C] = coefficient(e[2305+2*row]);
  } else {
    x[C] = coefficient(e[9*input]);
    for (i = 0; i < 8; i++) x[F+i] = coefficient(e[9*input+1+i]);
  }
  for (i = 0; i < 6; i++) x[X+i] += coefficient(p[i]);
}

static RomError attention(const RomBlock *b, unsigned pos, Memory *memory, int32_t *x) {
  int32_t v[ROM_CHANNELS], q, greatest = -1;
  unsigned i, best = 0, ties = 0;
  Memory *m = &memory[pos];
  if (!normalize(v, b->matrix[ATTN_NORM], x)) return W_ARITH;
  q = coefficient(b->matrix[QUERY][0])*v[C];
  m->key = 0;
  for (i = 0; i < LOOKUP_ROWS; i++) {
    m->key += coefficient(b->matrix[KEY][i])*v[i];
    m->value[i] = coefficient(b->matrix[VALUE][i])*v[i];
  }
  for (i = 0; i <= pos; i++) {
    /* Q and K have only lane zero in their support. */
    int32_t score = nearest(q*memory[i].key, 8);
    if (score > greatest) {
      greatest = score;
      best = i;
      ties = 1;
    } else if (score == greatest) ties++;
  }
  if (ties != 1 || greatest != 1) return W_WINNER;
  for (i = 0; i < LOOKUP_ROWS; i++)
    x[i] += coefficient(b->matrix[ATTN_OUTPUT][i])*memory[best].value[i];
  return ROM_OK;
}

static int32_t hard_silu(int32_t x) {
  int32_t t = x+3;
  return nearest(x*(t < 0 ? 0 : t > 6 ? 6 : t), 6);
}

/* Visit the full hidden dimension for every prediction. No address,
   time index, expected symbol or row length selects a down column. */
static RomError feed_forward(const RomBlock *b, int32_t *x) {
  int32_t v[ROM_CHANNELS], hidden[ROM_HIDDEN];
  unsigned i, j, h = b->n*b->slots;
  if (!normalize(v, b->matrix[FFN_NORM], x)) return W_ARITH;
  for (i = 0; i < h; i++) {
    const uint8_t *gate = b->matrix[GATE] + 7*i;
    int32_t a = 0, up = v[i/b->slots]*coefficient(b->matrix[UP][i]);
    for (j = 0; j < 7; j++) a += v[X+j]*coefficient(gate[j]);
    hidden[i] = hard_silu(a)*up;
  }
  for (i = 0; i < 9; i++) {
    const uint8_t *row = b->matrix[DOWN]+i*h;
    int32_t sum = 0;
    for (j = 0; j < h; j++) sum += hidden[j]*coefficient(row[j]);
    x[Y+i] += sum;
  }
  return ROM_OK;
}

static RomError logits(const RomBlock *b, const int32_t *x, Decision *d) {
  int32_t v[ROM_CHANNELS], top = -19, second = -19;
  unsigned i, j, winner = 0;
  if (!normalize(v, b->matrix[OUTPUT_NORM], x)) return W_ARITH;
  for (i = 0; i <= LOOKUP_STOP; i++) {
    const uint8_t *row = b->matrix[OUTPUT]+9*i;
    int32_t score = 0;
    for (j = 0; j < 9; j++) score += coefficient(row[j])*v[Y+j];
    if (score > top) {
      second = top;
      top = score;
      winner = i;
    } else if (score > second) second = score;
  }
  if (top <= second || top != 18 || second != 14) return W_WINNER;
  d->symbol = (uint16_t)winner;
  d->halt = (uint8_t)(winner == LOOKUP_STOP);
  d->top = (uint8_t)top;
  d->second = (uint8_t)second;
  return ROM_OK;
}

RomError rom_decide(const RomBlock *b, uint16_t input, Decisions *out) {
  Memory memory[ROM_SLOTS];
  unsigned pos;
  RomError e;
  if (!b || !out || !b->n || b->n > LOOKUP_ROWS) return W_SHAPE;
  if (!b->slots || b->slots > ROM_SLOTS) return W_CONTEXT;
  out->count = 0;
  e = select_address(b, input, &out->address);
  if (e != ROM_OK) return e;
  for (pos = 0; pos < b->slots; pos++) {
    Decision *d = &out->steps[pos];
    int32_t x[ROM_CHANNELS] = {0};
    if (pos && input > UINT8_MAX) return W_FEEDBACK;
    d->input = input;
    d->position = (uint8_t)pos;
    embed(b, out->address.row, pos, input, x);
    e = attention(b, pos, memory, x);
    if (e != ROM_OK) return e;
    e = feed_forward(b, x);
    if (e != ROM_OK) return e;
    e = logits(b, x, d);
    if (e != ROM_OK) return e;
    out->count = pos+1;
    if (d->halt) return ROM_OK;
    if (pos+1 == b->slots) return W_STOP;
    input = d->symbol;
  }
  return W_PREDICT;
}

/* Construct the openings from coefficients and a token alone.
   The declared mask leaves a single possible address coordinate.
   Work in order A[j], X[0..5], C, F[0..7], Y[0..8]. */
#include "forward_internal.h"

typedef struct {
  int32_t k[SP_N], v[SP_N];
} Prefix;

static int32_t divide_even(int32_t x, int32_t d) {
  int32_t q = x/d, r = x%d;
  int32_t twice = 2*(r < 0 ? -r : r);
  if (twice > d || (twice == d && q%2)) q += x < 0 ? -1 : 1;
  return q;
}

/* Omitted lanes contribute zero. The retained lanes are in ascending
   order. Each norm uses its own gains, including the final Y lanes. */
static int normalize(const int32_t *x, unsigned count, unsigned j,
                     const uint8_t *gain, int32_t *sd, int32_t *out) {
  int32_t sum = 0, d;
  unsigned i;
  for (i = 0; i < count; i++) {
    if (x[i] < -6 || x[i] > 6) return 0;
    sum += x[i]*x[i];
  }
  if (sum < 1 || sum > 335) return 0;
  for (d = 1; d <= 3 && 64*d*d < sum; d++) {}
  if (d > 3) return 0;
  sd[0] = sum;
  sd[1] = d;
  for (i = 0; i < count; i++)
    out[i] = divide_even(x[i]*coefficient(gain[i ? i+31 : j]),d);
  return 1;
}

static int attend(const RomBlock *b, unsigned j, unsigned p, unsigned input,
                  Prefix *past, int32_t *r) {
  const uint8_t *const *m = b->matrix;
  int32_t *x = r+FW_X, *v = r+FW_N1;
  int32_t high = -1;
  unsigned i, best = 0, ties = 0;
  if (p == 0) {
    x[0] = coefficient(m[TOKEN][2304+2*j]);
    x[7] = coefficient(m[TOKEN][2305+2*j]);
  } else {
    if (input > 255) return 0;
    for (i = 0; i < 9; i++) x[7+i] = coefficient(m[TOKEN][9*input+i]);
  }
  for (i = 0; i < 6; i++) x[i+1] = coefficient(m[POSITION][6*p+i]);
  if (!normalize(x,16,j,m[ATTN_NORM],r+FW_SUM1,v)) return 0;
  r[FW_Q] = v[7]*coefficient(m[QUERY][0]);
  r[FW_K] = past->k[p] = v[0]*coefficient(m[KEY][j]);
  r[FW_V] = past->v[p] = v[0]*coefficient(m[VALUE][j]);
  r[FW_FIRST_K] = past->k[0];
  r[FW_FIRST_V] = past->v[0];
  for (i = 0; i <= p; i++) {
    int32_t score = divide_even(r[FW_Q]*past->k[i],8);
    if (i == p) r[FW_SELF] = score;
    if (score > high) { high = score; best = i; ties = 1; }
    else if (score == high) ties++;
  }
  if (ties != 1 || high != 1) return 0;
  r[FW_HIGH] = high;
  r[FW_BEST] = (int32_t)best;
  r[FW_PROJECT] = past->v[best]*coefficient(m[ATTN_OUTPUT][j]);
  memcpy(r+FW_RESIDUAL,x,16*sizeof *x);
  r[FW_RESIDUAL] += r[FW_PROJECT];
  return 1;
}

static int project(const RomBlock *b, unsigned j, int32_t *r) {
  const uint8_t *const *m = b->matrix;
  int32_t hidden[ROM_HIDDEN], residual[25], *n = r+FW_N2;
  unsigned i, k, h = b->n*b->slots;
  if (!normalize(r+FW_RESIDUAL,16,j,m[FFN_NORM],r+FW_SUM2,n)) return 0;
  r[FW_UP] = n[0]*coefficient(m[UP][j*b->slots]);
  for (i = 0; i < h; i++) {
    unsigned q = i%b->slots;
    int32_t gate = 0, clip, silu;
    int32_t up = (i/b->slots == j ? n[0] : 0)*coefficient(m[UP][i]);
    for (k = 0; k < 7; k++) gate += n[k+1]*coefficient(m[GATE][7*i+k]);
    if (gate < -33 || gate > 3) return 0;
    clip = gate+3;
    if (clip < 0) clip = 0;
    if (clip > 6) clip = 6;
    silu = divide_even(gate*clip,6);
    hidden[i] = up*silu;
    if (i < b->slots) {
      r[FW_GATE+q] = gate;
      r[FW_CLAMP+q] = clip;
      r[FW_SILU+q] = silu;
    }
    if (gate != r[FW_GATE+q] || up != (i/b->slots == j ? r[FW_UP] : 0)) return 0;
    if (i/b->slots == j) r[FW_HIDDEN+q] = hidden[i];
    else if (hidden[i]) return 0;
  }
  memcpy(residual,r+FW_RESIDUAL,16*sizeof *r);
  for (k = 0; k < 9; k++) {
    int32_t sum = 0;
    for (i = 0; i < h; i++) sum += hidden[i]*coefficient(m[DOWN][k*h+i]);
    /* The first residual is zero in Y. */
    residual[16+k] = r[FW_DOWN+k] = sum;
  }
  return normalize(residual,25,j,m[OUTPUT_NORM],r+FW_SUM3,r+FW_N3);
}

static int predict(const RomBlock *b, int32_t *r) {
  int32_t top = -19, second = -19;
  unsigned z, k, winner = 0;
  for (z = 0; z <= LOOKUP_STOP; z++) {
    int32_t score = 0;
    for (k = 0; k < 9; k++)
      score += coefficient(b->matrix[OUTPUT][9*z+k])*r[FW_N3+16+k];
    r[FW_LOGITS+z] = score;
    if (score > top) { second = top; top = score; winner = z; }
    else if (score > second) second = score;
  }
  if (top != 18 || second != 14) return 0;
  r[FW_TOP] = top;
  r[FW_SECOND] = second;
  r[FW_SYMBOL] = (int32_t)winner;
  r[FW_HALT] = winner == LOOKUP_STOP;
  return 1;
}

ForwardError fw_witness(const RomBlock *b, unsigned token, uint8_t *rows) {
  Prefix past;
  unsigned i, p, j = b->n, input = token;
  for (i = 0; i < b->n; i++)
    if (rom_word(b->map+2*i) == token) {
      if (j != b->n) return FW_INPUT;
      j = i;
    }
  if (j == b->n) return FW_INPUT;
  memset(rows,0,SP_N*FW_STRIDE);
  for (p = 0; p < b->slots; p++) {
    int32_t r[FW_COLS] = {0};
    r[FW_J] = (int32_t)j;
    r[FW_POS] = (int32_t)p;
    r[FW_INPUT_WORD] = (int32_t)input;
    r[FW_CONTEXT] = (int32_t)p+1;
    if (!attend(b,j,p,input,&past,r) || !project(b,j,r) || !predict(b,r)) return FW_AIR;
    for (i = 0; i < FW_COLS; i++) {
      if (i != FW_INPUT_WORD && (r[i] < INT16_MIN || r[i] > INT16_MAX)) return FW_AIR;
      rom_put(rows+FW_STRIDE*p+2*i,(uint16_t)r[i]);
    }
    if (r[FW_HALT]) return FW_OK;
    input = (unsigned)r[FW_SYMBOL];
  }
  return FW_AIR;
}

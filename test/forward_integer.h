/* Independent integer reference for the test fixtures. Use all 64
   lanes and every hidden unit. The input is the packed file. No
   projection, rounding or address helper comes from the layer. */
static int signed_byte(uint8_t x) {
  return (x & 128) ? (int)x - 256 : (int)x;
}

static unsigned be(const uint8_t *p, unsigned n) {
  unsigned a = 0, i;
  for (i = 0; i < n; i++) a = 256*a + p[i];
  return a;
}

/* Search for the nearest integer. On equal distance prefer even. */
static int closest(int x, int divisor) {
  int a, best = 0;
  for (a = -18; a <= 18; a++) {
    int d = abs(x - a*divisor), old = abs(x - best*divisor);
    if (d < old || (d == old && !(a%2))) best = a;
  }
  return best;
}

static void rms(int *out, const int *x, const uint8_t *gain, int *sd) {
  int i, sum = 0, d;
  for (i = 0; i < 64; i++) sum += x[i]*x[i];
  MUST(sum > 0 && sum <= 335);
  d = sum <= 64 ? 1 : sum <= 256 ? 2 : 3;
  sd[0] = sum;
  sd[1] = d;
  for (i = 0; i < 64; i++) out[i] = closest(x[i]*signed_byte(gain[i]),d);
}

static void lanes(int *row, const int *x, unsigned selected, int result) {
  unsigned k;
  for (k = 0; k < 64; k++) {
    if (k == selected) row[0] = x[k];
    else if (k >= 32 && k < (result ? 56u : 47u)) row[k-31] = x[k];
    else MUST(x[k] == 0);
  }
}

static void compare_row(const uint8_t *bytes, const int *row, unsigned p) {
  unsigned i;
  for (i = 0; i < 635; i++) {
    unsigned word = (unsigned)row[i] & 65535u;
    int value = (int)be(bytes + 2*i,2);
    replay.bytes[360+1270*p+2*i] = (uint8_t)(word/256);
    replay.bytes[361+1270*p+2*i] = (uint8_t)word;
    if (i != 2 && value >= 32768) value -= 65536;
    if (row[i] != value)
      fprintf(stderr,"slot %u column %u want %d got %d\n",p,i,row[i],value);
    MUST(row[i] == value);
  }
}

/* Take coefficients at fixed cuts. Compare with both the S7 decisions
   and the machine. Never use their symbols to advance the reference. */
static void integer_oracle(const StarkTarget *t, unsigned token, const uint8_t *proof) {
  const LookupTable *table = t->program.table;
  const uint8_t *w = t->weights, *m[14];
  const unsigned n = w[12], slots = 1u+w[13], h = n*slots;
  const unsigned lengths[] = {0,2304+2*n,6*slots,64,1,32,32,32,64,7*h,h,9*h,64,2313};
  size_t at = 356+2*n;
  unsigned j = n, i, k, p, u = token;
  int key[64] = {0}, value[64][32] = {{0}}, hidden[2048];
  RomBlock block;
  Decisions seq;
  LookupAddress a;
  LookupTrace machine, scan;
  memset(&replay,0,sizeof replay);
  for (i = 1; i <= 13; i++) {
    MUST(at+lengths[i] <= t->nw);
    m[i] = w+at;
    at += lengths[i];
  }
  MUST(at == t->nw && h && h <= 2048);
  for (i = 0; i < n; i++) if (be(w+96+2*i,2) == token) j = i;
  MUST(j < n);
  a.row = (uint8_t)j;
  a.token = (uint16_t)token;
  MUST(lookup_run(table,a,&machine) == LK_OK);
  MUST(lookup_reference(table,a,&scan) == LK_OK);
  MUST(machine.size == scan.size && !memcmp(machine.bytes,scan.bytes,scan.size));
  MUST(rom_read_body(table,w,t->nw,&block) == ROM_OK);
  MUST(rom_decide(&block,(uint16_t)token,&seq) == ROM_OK);
  for (p = 0; p < slots; p++) {
    const uint8_t *step = machine.bytes+46+slots-1+7*p;
    int r[635] = {0}, x[64] = {0}, z[64], q, high = -2, second = -20, top = -20;
    unsigned slot = 0, winner = 257, ties = 0;
    r[0] = (int)j;
    r[1] = (int)p;
    r[2] = (int)u;
    r[5] = (int)p+1;
    if (!p) {
      x[j] = signed_byte(m[1][2304+2*j]);
      x[38] = signed_byte(m[1][2305+2*j]);
    } else {
      MUST(u <= 255);
      for (i = 0; i < 9; i++) x[38+i] = signed_byte(m[1][9*u+i]);
    }
    for (i = 0; i < 6; i++) x[32+i] = signed_byte(m[2][6*p+i]);
    lanes(r+6,x,j,0);
    rms(z,x,m[3],r+22);
    lanes(r+24,z,j,0);
    q = z[38]*signed_byte(m[4][0]);
    for (i = 0; i < 32; i++) {
      key[p] += z[i]*signed_byte(m[5][i]);
      value[p][i] = z[i]*signed_byte(m[6][i]);
    }
    r[40] = q;
    r[41] = key[p];
    r[42] = value[p][j];
    r[43] = key[0];
    r[44] = value[0][j];
    for (i = 0; i <= p; i++) {
      int score = closest(q*key[i],8);
      if (i == p) r[45] = score;
      if (score > high) { slot = i; high = score; ties = 1; }
      else if (score == high) ties++;
    }
    MUST(ties == 1 && high == 1 && slot == 0);
    r[46] = high;
    r[47] = (int)slot;
    r[48] = signed_byte(m[7][j])*value[slot][j];
    for (i = 0; i < 32; i++) x[i] += signed_byte(m[7][i])*value[slot][i];
    lanes(r+49,x,j,0);
    rms(z,x,m[8],r+65);
    lanes(r+67,z,j,0);
    r[83] = z[j];
    for (i = 0; i < h; i++) {
      unsigned col = i%slots;
      int gate = 0, clip, up = signed_byte(m[10][i])*z[i/slots], active;
      for (k = 0; k < 7; k++) gate += z[32+k]*signed_byte(m[9][7*i+k]);
      clip = gate < -3 ? 0 : gate > 3 ? 6 : 3+gate;
      active = closest(clip*gate,6);
      hidden[i] = up*active;
      if (i < slots) {
        r[84+col] = gate;
        r[148+col] = clip;
        r[212+col] = active;
      }
      MUST(gate == r[84+col] && clip == r[148+col] && active == r[212+col]);
      MUST(up == (i/slots == j ? r[83] : 0));
      if (i/slots == j) r[276+col] = hidden[i];
      else MUST(!hidden[i]);
      visits++;
    }
    for (i = 0; i < 9; i++) {
      for (k = 0; k < h; k++) r[340+i] += hidden[k]*signed_byte(m[11][i*h+k]);
      x[47+i] += r[340+i];
    }
    rms(z,x,m[12],r+349);
    lanes(r+351,z,j,1);
    MUST(r[22] == (p ? 15 : 8) && r[65] == (p ? 16 : 11));
    MUST(r[349] == (p ? 97 : 335) && r[350] == (p ? 2 : 3));
    for (k = 0; k < 9; k++) {
      MUST(abs(r[340+k]) == (p ? 3 : 6) && abs(r[367+k]) == 2);
      MUST(3*r[367+k] == (4-r[350])*r[340+k]);
    }
    for (i = 0; i < 257; i++) {
      int score = 0;
      for (k = 0; k < 9; k++) score += z[47+k]*signed_byte(m[13][9*i+k]);
      r[376+i] = score;
      if (score > top) { second = top; top = score; winner = i; }
      else if (score > second) second = score;
    }
    MUST(top == 18 && second == 14 && winner <= 256);
    r[633] = top;
    r[634] = second;
    r[3] = (int)winner;
    r[4] = winner == 256;
    MUST(p < seq.count && seq.steps[p].input == u && seq.steps[p].symbol == winner);
    MUST(seq.steps[p].top == top && seq.steps[p].second == second && seq.steps[p].halt == r[4]);
    MUST(step[0] == j && step[1] == p && be(step+2,2) == u &&
         be(step+4,2) == winner && step[6] == r[4]);
    compare_row(proof+360+1270*p,r,p);
    predictions++;
    if (winner == 256) break;
    MUST(proof[297+p] == winner);
    u = winner;
  }
  MUST(p < slots && p == proof[296] && p == machine.bytes[45] && seq.count == p+1);
  for (i = p; i < 63; i++) MUST(!proof[297+i]);
  for (i = 360+1270*(p+1); i < 81640; i++) MUST(!proof[i]);
}

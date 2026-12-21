/* The constraint sum on H is a random bilinear combination of the
   bit/round equations. Reindex rotated terms onto their source wire.
   Only the public weights move, so a query needs one masked point. */
#include "zk4_internal.h"

const uint8_t z_rotation[25] = {
   0, 1,62,28,27, 36,44, 6,55,20,  3,10,43,25,39,
  41,45,15,21, 8, 18, 2,61,56,14
};

const uint64_t z_round[24] = {
  UINT64_C(0x0000000000000001), UINT64_C(0x0000000000008082),
  UINT64_C(0x800000000000808a), UINT64_C(0x8000000080008000),
  UINT64_C(0x000000000000808b), UINT64_C(0x0000000080000001),
  UINT64_C(0x8000000080008081), UINT64_C(0x8000000000008009),
  UINT64_C(0x000000000000008a), UINT64_C(0x0000000000000088),
  UINT64_C(0x0000000080008009), UINT64_C(0x000000008000000a),
  UINT64_C(0x000000008000808b), UINT64_C(0x800000000000008b),
  UINT64_C(0x8000000000008089), UINT64_C(0x8000000000008003),
  UINT64_C(0x8000000000008002), UINT64_C(0x8000000000000080),
  UINT64_C(0x000000000000800a), UINT64_C(0x800000008000000a),
  UINT64_C(0x8000000080008081), UINT64_C(0x8000000000008080),
  UINT64_C(0x0000000080000001), UINT64_C(0x8000000080008008)
};

static Zp plus(Zp sum, Zp weight, Zp value) {
  return zp_add(sum,zp_mul(weight,value));
}

/* Move each initial-state bit's public weight to the selector that
   supplies it. For the result all non-nonce bits depend on the row.
   A single selector polynomial feeds both permutations. */
static Zp select_result(const ZCircuit *a, const uint64_t prefix[25]) {
  Zp v = 0;
  unsigned i, b;
  for (i = 0; i < 25; i++) {
    Zp bits = 0;
    for (b = 0; b < 64; b++)
      if (z_bit(prefix[i],b)) bits = zp_add(bits,a->first[64*b]);
    v = zp_sub(v,zp_mul(a->initial[i],bits));
  }
  return v;
}

static void boundaries(ZCircuit *a, const ZStatement *s, int result) {
  unsigned i, b;
  const uint64_t *stop = result ? s->result : s->stop;
  Zp fixed = a->count;
  for (i = 2; i < 10; i++) a->initial[i] = 0; /* 512 free nonce bits. */
  for (b = 0; b < 64; b++) {
    unsigned k = 64*b;
    a->first[k] = a->row[k];
    a->last[k+23] = a->row[k+23];
    if (!result)
      for (i = 0; i < 25; i++)
        if (z_bit(s->start[i],b)) fixed = plus(fixed,a->initial[i],a->first[k]);
    for (i = 0; i < 12; i++)
      if (z_bit(stop[i],b)) fixed = plus(fixed,a->final[i],a->last[k+23]);
    for (i = 0; i < 23; i++)
      if (z_bit(z_round[i],b)) a->iota[k+i] = a->row[k+i];
  }
  for (i = 0; i < LOOKUP_ROWS; i++) {
    Zp v = a->count;
    if (result) {
      a->select[64*i] = select_result(a,s->prefixes[i]);
      continue;
    }
    /* Count and restrict the selector once. Copy the token in network
       order into bytes 13 and 14, with low bits first inside a byte. */
    if (!s->allowed[i]) v = plus(v,a->valid,a->first[64*i]);
    for (b = 40; b < 56; b++) {
      Zp k = zp_mul(a->initial[1],a->first[64*b]);
      if (z_bit(s->token[i],(b-40)^8))
        v = z_bit(s->start[1],b) ? zp_add(v,k) : zp_sub(v,k);
    }
    a->select[64*i] = v;
  }
  /* Subtract the public contribution once in the sum over K points. */
  a->constant = zp_mul(fixed,(Z_P-1)/Z_K);
}

/* Both blocks use one seed. The ordinary transition at round 23
   carries every lane, including the capacity, into the second call.
   Reindex the two blocks of public bits onto the same selector. */
static void live_boundaries(ZCircuit *a, const ZStatement *s, int result) {
  const Z4Stops *stops = result ? &s->live->output : &s->live->input;
  unsigned i, b, r, j;
  Zp fixed = a->count;
  for (i = 1; i <= ZK4_SEED/8; i++) a->initial[i] = 0;
  for (b = 0; b < 64; b++) {
    unsigned k = 64*b;
    a->first[k] = a->row[k];
    a->middle[k+23] = a->row[k+23];
    a->last[k+47] = a->row[k+47];
    for (i = 0; i < 25; i++)
      if (z_bit(stops->initial[i],b)) fixed = plus(fixed,a->initial[i],a->first[k]);
    for (r = 0; r < Z4_ROUNDS-1; r++)
      if (z_bit(z_round[r%24],b)) a->iota[k+r] = a->row[k+r];
  }
  for (i = 0; i < LOOKUP_ROWS; i++) {
    Zp v = a->count;
    if (!s->allowed[i]) v = plus(v,a->valid,a->first[64*i]);
    for (j = 0; j < 2; j++)
      for (r = 0; r < Z4_WORDS; r++) {
        Zp bits = 0;
        for (b = 0; b < 64; b++)
          if (z_bit(stops->block[i][j][r],b))
            bits = zp_add(bits,a->row[64*b+23+24*j]);
        v = zp_sub(v,zp_mul(a->block[j][r],bits));
      }
    a->select[64*i] = v;
  }
  a->constant = zp_mul(fixed,(Z_P-1)/Z_K);
}

static int circuit(ZCircuit *a, const ZDomain *d, const ZStatement *s,
                   const ZFirst *seed, unsigned lane, int result) {
  ZCoins c;
  unsigned b, n = result ? Z_SELECT : Z_WIDTH;
  int live = s->layout.suite == Z_PTZ4;
  if (live) {
    if (!s->live || lane >= Z4_LANES) return 0;
    z_stream(&c,seed->bytes+(2*lane+result)*Z4_COINS,Z4_COINS);
  } else if (s->layout.suite == Z_PTZ3) {
    if (lane >= Z3_LANES) return 0;
    z_stream(&c,seed->bytes+Z3_DIGEST+(2*lane+result)*Z3_COINS,Z3_COINS);
  } else z_coins(&c,&seed->seed,result ? Z_SECOND : Z_CHALLENGE,lane);
  memset(a,0,sizeof *a);
  a->live = live;
  if (!z_sample(&c,a->mix,n) || !z_sample(&c,a->gate,n) ||
      !z_sample(&c,a->binary,25) || !z_sample(&c,a->initial,25)) return 0;
  if (live) {
    if (!z_sample(&c,a->block[0],Z4_WORDS) || !z_sample(&c,a->block[1],Z4_WORDS)) return 0;
  } else if (!z_sample(&c,a->final,12)) return 0;
  if (!result) {
    if (!z_sample(&c,&a->count,1) || !z_sample(&c,&a->valid,1)) return 0;
    do {
      if (!z_sample(&c,&a->scale,1)) return 0;
    } while (!a->scale);
  }
  for (b = 0; b < 64; b++)
    if (!z_sample(&c,a->row+64*b,live ? Z4_ROUNDS : 24)) return 0;
  if (live) {
    live_boundaries(a,s,result);
    z_extend(d,a->middle);
  } else boundaries(a,s,result);
  z_extend(d,a->row);
  z_extend(d,a->first);
  z_extend(d,a->last);
  z_extend(d,a->iota);
  z_extend(d,a->select);
  return 1;
}

int z_challenge(ZChallenge *a, const ZDomain *d, const ZStatement *s,
                const ZFirst *seed, unsigned lane) {
  a->width = s->layout.width;
  a->lanes = s->layout.lanes;
  return circuit(&a->input,d,s,seed,lane,0) &&
         (a->width == Z_WIDTH || circuit(&a->output,d,s,seed,lane,1));
}

Zp z_blend(const ZChallenge *a, const ZPoint *point, unsigned lane) {
  Zp sum = point->v[a->width+lane];
  unsigned i;
  for (i = 0; i < Z_WIDTH; i++) sum = plus(sum,a->input.mix[i],point->v[i]);
  for (; i < a->width; i++) sum = plus(sum,a->output.mix[i-Z_WIDTH],point->v[i]);
  return sum;
}

/* out = x XOR y for bit inputs. */
static Zp xor_error(Zp out, Zp x, Zp y) {
  return zp_add(zp_sub(zp_sub(out,x),y),zp_mul(zp_add(x,x),y));
}

static Zp gates(const Zp *w, const Zp *g) {
  Zp sum = 0;
  unsigned i, j;
  for (i = 0; i < 5; i++) {
    Zp parity = w[Z_A+i];
    for (j = 0; j < 4; j++) {
      unsigned k = Z_C+5*j+i;
      sum = plus(sum,g[k],xor_error(w[k],parity,w[Z_A+i+5*(j+1)]));
      parity = w[k];
    }
    sum = plus(sum,g[Z_D+i],xor_error(w[Z_D+i],w[Z_C+15+(i+4)%5],w[Z_ROT+(i+1)%5]));
  }
  for (i = 0; i < 25; i++) {
    unsigned row = Z_V+5*(i/5);
    Zp chi = zp_mul(zp_sub(1,w[row+(i+1)%5]),w[row+(i+2)%5]);
    sum = plus(sum,g[Z_T+i],xor_error(w[Z_T+i],w[Z_A+i],w[Z_D+i%5]));
    sum = plus(sum,g[Z_U+i],zp_sub(w[Z_U+i],chi));
    sum = plus(sum,g[Z_O+i],xor_error(w[Z_O+i],w[Z_V+i],w[Z_U+i]));
  }
  return sum;
}

static Zp residual(const ZCircuit *a, const Zp *w, Zp bit, unsigned index) {
  const unsigned step = Z_N/Z_K;
  unsigned i, prev = (index+Z_N-step)%Z_N;
  Zp row = a->row[index], last = a->last[index];
  Zp from = zp_sub(a->row[prev],a->last[prev]);
  Zp to = zp_sub(row,last);
  Zp sum = a->constant;
  Zp initial = zp_mul(a->gate[Z_SELECT],zp_mul(bit,zp_sub(bit,1)));
  sum = plus(sum,a->select[index],bit);
  sum = plus(sum,row,gates(w,a->gate));
  for (i = 0; i < 5; i++) {
    Zp turn = a->row[(index+64*step)%Z_N];
    Zp v = zp_sub(zp_mul(row,w[Z_ROT+i]),zp_mul(turn,w[Z_C+15+i]));
    sum = plus(sum,a->gate[Z_ROT+i],v);
  }
  for (i = 0; i < 25; i++) {
    Zp in = w[Z_A+i], out = w[Z_O+i];
    Zp turn = a->row[(index+64*step*z_rotation[i])%Z_N];
    Zp v = zp_sub(zp_mul(row,w[Z_V+z_pi(i)]),zp_mul(turn,w[Z_T+i]));
    Zp link = zp_sub(zp_mul(from,in),zp_mul(to,out));
    if (!i) link = plus(link,a->iota[index],zp_sub(zp_add(out,out),1));
    sum = plus(sum,a->gate[Z_V+i],v);
    sum = plus(sum,a->gate[Z_A+i],link);
    initial = plus(initial,a->binary[i],zp_mul(in,zp_sub(in,1)));
    initial = plus(initial,a->initial[i],in);
    if (a->live) {
      if (i < Z4_WORDS) {
        Zp weight = zp_mul(a->middle[index],a->block[0][i]);
        sum = plus(sum,plus(weight,last,a->block[1][i]),out);
      }
    } else if (i < 12) sum = plus(sum,zp_mul(last,a->final[i]),out);
  }
  return plus(sum,a->first[index],initial);
}

Zp z_residual(const ZChallenge *a, const ZPoint *point, unsigned index, unsigned lane) {
  const Zp *w = point->v;
  Zp sum = residual(&a->input,w,w[Z_SELECT],index);
  if (a->width == Z_WIDE)
    sum = zp_add(sum,residual(&a->output,w+Z_WIDTH,w[Z_SELECT],index));
  return plus(sum,a->input.scale,w[a->width+a->lanes+lane]);
}

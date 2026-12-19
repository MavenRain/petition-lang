/* Construct every byte from the public inputs. Do not call the prover,
   the machine, the production hash, FFT, AIR, transcript or FRI code. */
#include "stark_hash_oracle.h"

enum { EXACT, BAD_FEEDBACK, BAD_LDE, BAD_Q_DEGREE, BAD_DIVISION, BAD_FOLD, BAD_CONSTANT };
enum { REF_ROWS=360, REF_ODD=808, REF_Q=11048, REF_ROOT=19240, REF_FOLD=20104 };
typedef struct {
  Fp w[128], lagrange[64];
  Fp t[128][5], live[128], more[128], start[128];
  Fq q[128], layer[128];
  uint8_t *out;
  unsigned roots;
} Oracle;

static Fq scalar(Fp a) {
  Fq r;
  r.a = a;
  r.b = fp_uint(0);
  return r;
}

static Fq linear(Fq a, Fq b, Fp x) {
  Fq r;
  r.a = fp_add(a.a,fp_mul(b.a,x));
  r.b = fp_add(a.b,fp_mul(b.b,x));
  return r;
}

static void encode_pair(uint8_t *p, Fq z) {
  fp_write(p,z.a);
  fp_write(p+32,z.b);
}

static void ref_commit(Oracle *o, unsigned count) {
  uint8_t nodes[128][96], preimage[160], where[4];
  unsigned i, j, level = 0, r = o->roots;
  where[0] = (uint8_t)r;
  for (i = 0; i < count; i++) {
    where[1] = 0;
    where[2] = (uint8_t)i;
    if (!r) {
      for (j = 0; j < 5; j++) fp_write(preimage+32*j,o->t[i][j]);
    } else encode_pair(preimage,r == 1 ? o->q[i] : o->layer[i]);
    reference_hash(nodes[i],4,where,3,preimage,r ? 64 : 160);
  }
  while (count > 1) {
    count /= 2;
    where[1] = (uint8_t)++level;
    where[2] = 0;
    for (i = 0; i < count; i++) {
      where[3] = (uint8_t)i;
      uint8_t children[192];
      memcpy(children,nodes[2*i],96);
      memcpy(children+96,nodes[2*i+1],96);
      reference_hash(nodes[i],5,where,4,children,sizeof children);
    }
  }
  memcpy(o->out+REF_ROOT+96*r,nodes[0],96);
  o->roots++;
}

static Fq ref_coin(const Oracle *o) {
  uint8_t msg[9*96+3], digest[96];
  unsigned c, k, n = o->roots*96;
  Fq z;
  memcpy(msg,o->out+REF_ROOT,n);
  msg[n] = (uint8_t)o->roots;
  for (c = 0; c < 2; c++) {
    msg[n+1] = (uint8_t)c;
    for (k = 0; k < 128; k++) {
      msg[n+2] = (uint8_t)k;
      reference_hash(digest,6,o->out,360,msg,n+3);
      digest[0] &= 15;
      if (fp_read(c ? &z.b : &z.a,digest)) break;
    }
    MUST(k != 128);
  }
  return z;
}

/* Compute the Lagrange weights by direct geometric sums. */
static void ref_domain(Oracle *o) {
  Fp v = fp_uint(3), root = fp_uint(1), inv = fp_uint(1);
  unsigned i, j;
  for (i = 0; i <= 244; i++) {
    if (i == 185 || i == 189 || i == 244) root = fp_mul(root,v);
    v = fp_mul(v,v);
  }
  o->w[0] = fp_uint(1);
  for (i = 1; i < 128; i++) o->w[i] = fp_mul(root,o->w[i-1]);
  MUST(fp_equal(fp_add(o->w[64],o->w[0]),fp_uint(0)));
  for (j = 0; j < 6; j++) inv = fp_mul(inv,fp_half());
  for (i = 0; i < 64; i++) {
    v = fp_uint(0);
    for (j = 0; j < 64; j++) v = fp_add(v,o->w[((2*i+1)*j)%128]);
    o->lagrange[i] = fp_mul(v,inv);
  }
}

static void ref_matrix(Oracle *o, unsigned row, unsigned token, const LookupOutput *out, int change) {
  unsigned i, j, k;
  for (i = 0; i < 64; i++) {
    uint8_t *p = o->out+REF_ROWS+7*i;
    unsigned input = i ? (i <= out->length ? out->bytes[i-1] : 0) : token;
    unsigned symbol = i < out->length ? out->bytes[i] : 256;
    int used = i <= out->length;
    if (change == BAD_FEEDBACK && i == 1) input ^= 1;
    memset(p,255,7);
    if (used) {
      p[0] = (uint8_t)row;
      p[1] = (uint8_t)i;
      p[2] = (uint8_t)(input/256);
      p[3] = (uint8_t)input;
      p[4] = (uint8_t)(symbol/256);
      p[5] = (uint8_t)symbol;
      p[6] = i == out->length;
    }
    o->t[2*i][0] = fp_uint(p[0]);
    o->t[2*i][1] = fp_uint(p[1]);
    o->t[2*i][2] = fp_uint(p[2]*256u+p[3]);
    o->t[2*i][3] = fp_uint(p[4]*256u+p[5]);
    o->t[2*i][4] = fp_uint(p[6]);
    o->live[2*i] = fp_uint(used);
    o->more[2*i] = fp_uint(i < out->length);
    o->start[2*i] = fp_uint(!i);
  }
  for (i = 1; i < 128; i += 2) {
    for (j = 0; j < 128; j += 2) {
      Fp l = o->lagrange[((i+128-j)%128)/2];
      for (k = 0; k < 5; k++)
        o->t[i][k] = fp_add(o->t[i][k],fp_mul(l,o->t[j][k]));
      o->live[i] = fp_add(o->live[i],fp_mul(l,o->live[j]));
      o->more[i] = fp_add(o->more[i],fp_mul(l,o->more[j]));
      o->start[i] = fp_add(o->start[i],fp_mul(l,o->start[j]));
    }
    if (change == BAD_LDE && i == 3) o->t[i][0] = fp_add(o->t[i][0],fp_uint(1));
    for (k = 0; k < 5; k++) fp_write(o->out+REF_ODD+160*(i/2)+32*k,o->t[i][k]);
  }
  ref_commit(o,128);
}

/* The four linear columns equal public interpolants. Only products
   of a selector and another column can give a nonzero quotient. */
static void ref_quotient(Oracle *o, unsigned token, int change) {
  Fq alpha = ref_coin(o), power[8];
  Fp half = fp_sub(fp_uint(0),fp_half()), one = fp_uint(1);
  unsigned i, j;
  power[0] = scalar(one);
  for (i = 1; i < 8; i++) power[i] = fq_mul(power[i-1],alpha);
  for (i = 1; i < 128; i += 2) {
    Fp *t = o->t[i], *next = o->t[(i+2)%128];
    Fq value = scalar(fp_uint(0));
    value = linear(value,power[2],fp_mul(o->start[i],fp_sub(t[2],fp_uint(token))));
    value = linear(value,power[3],fp_mul(o->more[i],fp_sub(next[2],t[3])));
    value = linear(value,power[4],fp_mul(fp_sub(one,o->live[i]),fp_sub(t[2],fp_uint(65535))));
    value = linear(value,power[7],fp_mul(o->more[i],fp_sub(fp_sub(next[1],t[1]),one)));
    o->q[i] = fq_mul(value,scalar(half));
    if (change == BAD_DIVISION) o->q[i].a = fp_add(o->q[i].a,one);
  }
  for (i = 0; i < 128; i += 2)
    for (j = 1; j < 128; j += 2)
      o->q[i] = linear(o->q[i],o->q[j],o->lagrange[((i+128-j)%128)/2]);
  /* Change a point on H. All 64 off-domain equations still hold. */
  if (change == BAD_Q_DEGREE) o->q[0].b = fp_add(o->q[0].b,one);
  for (i = 0; i < 128; i++) encode_pair(o->out+REF_Q+64*i,o->q[i]);
  ref_commit(o,128);
}

static void ref_layers(Oracle *o, int change) {
  Fq beta = ref_coin(o), power = beta;
  unsigned n, i, j;
  size_t at = REF_FOLD;
  memcpy(o->layer,o->q,sizeof o->q);
  for (j = 0; j < 5; j++) {
    for (i = 0; i < 128; i++) o->layer[i] = linear(o->layer[i],power,o->t[i][j]);
    power = fq_mul(power,beta);
  }
  ref_commit(o,128);
  for (n = 128; n > 2; n /= 2) {
    Fq coin = ref_coin(o);
    for (i = 0; i < n/2; i++) {
      Fq a = o->layer[i], b = o->layer[i+n/2];
      Fp inverse = o->w[(128-i*(128/n))%128];
      Fq factor = fq_mul(coin,scalar(inverse));
      Fq diff = linear(a,b,fp_sub(fp_uint(0),fp_uint(1)));
      Fq result = linear(a,b,fp_uint(1));
      result = linear(result,fq_mul(factor,diff),fp_uint(1));
      result = fq_mul(result,scalar(fp_half()));
      if ((change == BAD_FOLD && n == 32 && i == 9) ||
          (change == BAD_CONSTANT && n == 4 && i == 1))
        result.b = fp_add(result.b,fp_uint(1));
      o->layer[i] = result;
      encode_pair(o->out+at,result);
      at += 64;
    }
    ref_commit(o,n/2);
  }
  MUST(at == 28168 && o->roots == 9);
  if (change == EXACT) MUST(!memcmp(o->out+at-128,o->out+at-64,64));
}

/* The fixture already passed lookup_prepare. Walk its original ASCII
   bytes again, without the decoded token or payload arrays. */
static unsigned read_digits(const uint8_t *p, unsigned n) {
  unsigned value = 0, i;
  for (i = 0; i < n; i++) {
    int d = p[i] >= '0' && p[i] <= '9' ? p[i]-'0' : p[i]-'a'+10;
    MUST(d >= 0 && d < 16);
    value = 16*value+(unsigned)d;
  }
  return value;
}

static unsigned select_wire(const LookupTable *t, const StarkClaim *claim,
                            const uint8_t *id, unsigned *selected) {
  size_t pos = 9;
  unsigned j, row = 0, matches = 0;
  while (pos < t->size && t->wire[pos] != '|') pos++;
  MUST(pos+5 <= t->size);
  MUST(read_digits(t->wire+pos+1,2) == t->n && read_digits(t->wire+pos+3,2) == t->bound);
  pos += 5;
  for (j = 0; j < t->n; j++) {
    unsigned token, size, i;
    uint8_t encoded[2], digest[96];
    MUST(pos+6 <= t->size);
    token = read_digits(t->wire+pos,4);
    size = read_digits(t->wire+pos+4,2);
    pos += 6;
    MUST(size <= 63 && pos+2*size <= t->size);
    encoded[0] = (uint8_t)(token/256);
    encoded[1] = (uint8_t)token;
    reference_hash(digest,3,id,96,encoded,2);
    if (!memcmp(digest,claim->input.bytes,96)) {
      matches++;
      *selected = token;
      row = j;
      MUST(size == claim->output.length);
      for (i = 0; i < size; i++)
        MUST(read_digits(t->wire+pos+2*i,2) == claim->output.bytes[i]);
    }
    pos += 2*size;
  }
  MUST(matches == 1 && pos == t->size);
  return row;
}

static void oracle(const StarkTarget *target, const StarkClaim *claim, StarkProof *proof, int change) {
  const LookupTable *t = target->program.table;
  unsigned token = 0, row;
  Oracle *o = calloc(1,sizeof *o);
  MUST(o != NULL);
  o->out = proof->bytes;
  memset(o->out,0,28168);
  memcpy(o->out,"PTS\1\1\1\6\1",8);
  reference_hash(o->out+8,1,target->program.key,32,t->wire,t->size);
  reference_hash(o->out+104,2,target->weights,target->nw,target->certificate,target->nc);
  row = select_wire(t,claim,o->out+8,&token);
  memcpy(o->out+200,claim->input.bytes,96);
  o->out[296] = claim->output.length;
  memcpy(o->out+297,claim->output.bytes,claim->output.length);
  ref_domain(o);
  ref_matrix(o,row,token,&claim->output,change);
  ref_quotient(o,token,change);
  ref_layers(o,change);
  free(o);
}

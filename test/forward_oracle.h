/* Reconstruct a packed proof using direct Lagrange sums, the integer
   fixture calculation and the independent S9 permutation. Share field
   arithmetic only. All offsets and column numbers here are literal. */
#include "stark_hash_oracle.h"

enum { GOLD, ALTER_ROW, ALTER_ODD, ALTER_Q, ALTER_HIGH, ALTER_PAIR, ALTER_END };
enum { ODD = 81640, QUOTIENT = 1382120, ROOT = 1390312, FOLDS = 1391176 };

typedef struct {
  Fp x[128], weight[64], row[128][635];
  Fq quotient[128], word[128];
} Reference;

static Fq challenge(unsigned k) {
  uint8_t bytes[96*9+3], hash[96];
  unsigned i, j, cut = 96*k;
  Fq out;
  memcpy(bytes,replay.bytes+ROOT,cut);
  bytes[cut] = (uint8_t)k;
  for (i = 0; i < 2; i++) {
    bytes[cut+1] = (uint8_t)i;
    for (j = 0; j < 128; j++) {
      bytes[cut+2] = (uint8_t)j;
      reference_hash(hash,6,replay.bytes,360,bytes,cut+3);
      hash[0] &= 15;
      if (fp_read(i ? &out.b : &out.a,hash)) break;
    }
    MUST(j < 128);
  }
  return out;
}

static void tree(Reference *o, unsigned k, unsigned count) {
  uint8_t nodes[128][96], buf[635*32], key[4] = {0};
  unsigned i, j;
  key[0] = (uint8_t)(16+k);
  for (i = 0; i < count; i++) {
    key[2] = (uint8_t)i;
    if (!k) {
      for (j = 0; j < 635; j++) fp_write(buf+32*j,o->row[i][j]);
    } else {
      Fq v = k == 1 ? o->quotient[i] : o->word[i];
      fp_write(buf,v.a);
      fp_write(buf+32,v.b);
    }
    reference_hash(nodes[i],4,key,3,buf,k ? 64 : sizeof buf);
  }
  key[2] = 0;
  while (count > 1) {
    key[1]++;
    count /= 2;
    for (i = 0; i < count; i++) {
      key[3] = (uint8_t)i;
      memcpy(buf,nodes[2*i],96);
      memcpy(buf+96,nodes[2*i+1],96);
      reference_hash(nodes[i],5,key,4,buf,192);
    }
  }
  memcpy(replay.bytes+ROOT+96*k,nodes[0],96);
}

static void points(Reference *o, unsigned length, int change) {
  Fp g = fp_uint(3), root = fp_uint(1), inv = fp_uint(1);
  unsigned i, j, p;
  uint8_t *odd = replay.bytes+ODD;
  for (i = 0; i < 245; i++) {
    if (i == 185 || i == 189 || i == 244) root = fp_mul(root,g);
    g = fp_mul(g,g);
  }
  o->x[0] = fp_uint(1);
  for (i = 1; i < 128; i++) o->x[i] = fp_mul(o->x[i-1],root);
  for (j = 0; j < 6; j++) inv = fp_mul(inv,fp_half());
  for (i = 0; i < 64; i++) {
    Fp sum = fp_uint(0);
    for (j = 0; j < 64; j++) sum = fp_add(sum,o->x[((2*i+1)*j)%128]);
    o->weight[i] = fp_mul(sum,inv);
  }
  if (change == ALTER_ROW) replay.bytes[360+2*212+1] ^= 1;
  for (p = 0; p <= length; p++) {
    for (j = 0; j < 635; j++) {
      unsigned v = be(replay.bytes+360+1270*p+2*j,2);
      Fp a = j != 2 && v >= 32768 ? fp_sub(fp_uint(0),fp_uint(65536-v)) : fp_uint(v);
      o->row[2*p][j] = a;
      if (v) for (i = 0; i < 64; i++) {
        Fp *s = &o->row[2*i+1][j];
        *s = fp_add(*s,fp_mul(a,o->weight[(64+i-p)%64]));
      }
    }
  }
  if (change == ALTER_ODD) o->row[127][634] = fp_add(o->row[127][634],fp_uint(1));
  for (i = 1; i < 128; i += 2)
    for (j = 0; j < 635; j++, odd += 32) fp_write(odd,o->row[i][j]);
  tree(o,0,128);
}

static Fq mix(Fq acc, Fq alpha, Fp r) {
  Fq z = fq_mul(acc,alpha);
  z.a = fp_add(z.a,r);
  return z;
}

static Fp dot(const Fp *v, unsigned n) {
  Fp sum = fp_uint(0);
  while (n) { n--; sum = fp_add(sum,fp_mul(v[n],v[n])); }
  return sum;
}

/* Every linear equation vanishes identically for a valid opening.
   Evaluate the quadratic suffix independently on the odd coset. */
static Fq division(Reference *o, unsigned i, Fq alpha) {
  Fp *a = o->row[i], *b = o->row[(i+2)%128];
  Fp first = o->weight[i/2], live = a[5], more, sum, one = fp_uint(1);
  Fq q = {0};
  unsigned j;
  live = fp_sub(live,a[1]);
  more = fp_sub(live,a[4]);
  q = mix(q,alpha,fp_mul(more,fp_sub(b[2],a[3])));
  q = mix(q,alpha,fp_mul(more,fp_sub(fp_sub(b[1],a[1]),one)));
  for (j = 0; j < 2; j++) q = mix(q,alpha,fp_mul(first,fp_sub(a[43+j],a[41+j])));
  for (j = 0; j < 2; j++) q = mix(q,alpha,fp_mul(more,fp_sub(b[43+j],a[43+j])));
  for (j = 0; j < 2; j++) q = mix(q,alpha,fp_mul(fp_sub(one,live),a[43+j]));
  q = mix(q,alpha,fp_sub(a[22],dot(a+6,16)));
  for (j = 0; j < 2; j++)
    q = mix(q,alpha,fp_sub(fp_mul(fp_uint(8),a[45+j]),fp_mul(a[40],a[41+2*j])));
  sum = dot(a+49,16);
  q = mix(q,alpha,fp_sub(a[65],sum));
  for (j = 0; j < 64; j++) {
    q = mix(q,alpha,fp_sub(fp_mul(fp_uint(6),a[212+j]),fp_mul(a[84+j],a[148+j])));
    q = mix(q,alpha,fp_sub(a[276+j],fp_mul(a[83],a[212+j])));
  }
  q = mix(q,alpha,fp_sub(a[349],fp_add(sum,dot(a+340,9))));
  for (j = 0; j < 9; j++)
    q = mix(q,alpha,fp_sub(fp_mul(fp_uint(3),a[367+j]),
                           fp_mul(fp_sub(fp_uint(4),a[350]),a[340+j])));
  return fq_scale(q,fp_sub(fp_uint(0),fp_half()));
}

static void quotient(Reference *o, int change) {
  Fq alpha = challenge(1);
  unsigned i, j;
  for (i = 1; i < 128; i += 2) o->quotient[i] = division(o,i,alpha);
  for (i = 0; i < 128; i += 2)
    for (j = 1; j < 128; j += 2)
      o->quotient[i] = fq_add(o->quotient[i],
        fq_scale(o->quotient[j],o->weight[((i+128-j)%128)/2]));
  for (i = 0; i < 128; i++) {
    Fq *q = o->quotient+i;
    if (change == ALTER_Q) q->a = fp_add(q->a,fp_uint(1));
    if (change == ALTER_HIGH) q->b = fp_add(q->b,o->x[(63*i)%128]);
    fp_write(replay.bytes+QUOTIENT+64*i,q->a);
    fp_write(replay.bytes+QUOTIENT+64*i+32,q->b);
  }
  tree(o,1,128);
}

static void layers(Reference *o, int change) {
  Fq beta = challenge(2), power = beta;
  unsigned i, j, k, count = 128;
  uint8_t *cut = replay.bytes+FOLDS;
  memcpy(o->word,o->quotient,sizeof o->word);
  for (j = 0; j < 635; j++) {
    for (i = 0; i < 128; i++)
      o->word[i] = fq_add(o->word[i],fq_scale(power,o->row[i][j]));
    power = fq_mul(power,beta);
  }
  tree(o,2,128);
  for (k = 3; k < 9; k++) {
    Fq coin = challenge(k);
    unsigned stride = 128/count;
    count /= 2;
    for (i = 0; i < count; i++, cut += 64) {
      Fq a = o->word[i], b = o->word[i+count];
      Fp d = fp_mul(o->x[(128-stride*i)%128],fp_half());
      Fq even = fq_scale(fq_add(a,b),fp_half()), odd = fq_scale(fq_sub(a,b),d);
      Fq z = fq_add(even,fq_mul(odd,coin));
      if ((change == ALTER_PAIR && k == 4 && i == 29) ||
          (change == ALTER_END && k == 8 && i == 1)) z.b = fp_add(z.b,fp_uint(1));
      o->word[i] = z;
      fp_write(cut,z.a);
      fp_write(cut+32,z.b);
    }
    tree(o,k,count);
  }
  MUST(cut == replay.bytes+1399240);
  if (change == GOLD) MUST(fq_equal(o->word[0],o->word[1]));
}

/* The fixture image is larger than the S9 hash test buffer. Use its
   independent permutation with a length-framed message on the heap. */
static void images(uint8_t *out, const ForwardRoute *r) {
  uint64_t state[25] = {0};
  size_t n = r->base.size, m = r->file.size, end, total, i, j;
  uint8_t *data;
  MUST(n <= 8192 && m <= 1048576);
  end = 13+n+m;
  total = 96*(end/96+1);
  data = calloc(1,total);
  MUST(data != NULL);
  memcpy(data,"PTS\1\7",5);
  ref_size(data+5,n);
  memcpy(data+9,r->base.data,n);
  ref_size(data+9+n,m);
  memcpy(data+13+n,r->file.data,m);
  data[end] = 1;
  data[total-1] |= 128;
  for (i = 0; i < total; i += 96) {
    for (j = 0; j < 96; j++) state[j/8] ^= (uint64_t)data[i+j]<<(8*(j%8));
    reference_permute(state);
  }
  for (j = 0; j < 96; j++) out[j] = (uint8_t)(state[j/8]>>(8*(j%8)));
  free(data);
}

static void reconstruct(const StarkTarget *t, unsigned j, const ForwardRoute *route, int change) {
  const LookupTable *table = t->program.table;
  const LookupRecord *r = table->records+j;
  uint8_t *p = replay.bytes, token[2];
  Reference *o = calloc(1,sizeof *o);
  MUST(o != NULL);
  /* Standalone route 1, no external container and no source slot. */
  memcpy(p,"PTF\1\0\1\0\0",8);
  reference_hash(p+8,1,t->program.key,32,table->wire,table->size);
  reference_hash(p+104,2,t->weights,t->nw,t->certificate,t->nc);
  if (route) {
    uint8_t digest[96], pair[96];
    memcpy(p+4,"\4\377\40\0",4);
    images(digest,route);
    memcpy(pair,p+104,96);
    reference_hash(p+104,8,pair,96,digest,96);
  }
  token[0] = (uint8_t)(r->token >> 8);
  token[1] = (uint8_t)r->token;
  reference_hash(p+200,3,p+8,96,token,2);
  p[296] = r->payload.length;
  memcpy(p+297,r->payload.bytes,r->payload.length);
  points(o,r->payload.length,change);
  quotient(o,change);
  layers(o,change);
  free(o);
  if (change == GOLD) {
    size_t i;
    for (i = 0; i < 1399240 && replay.bytes[i] == proof.bytes[i]; i++) {}
    if (i != 1399240) fprintf(stderr,"first different PTF byte %zu\n",i);
    MUST(i == 1399240);
    rebuilt++;
  }
}

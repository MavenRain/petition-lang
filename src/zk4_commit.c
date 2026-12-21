/* PTZ4. The offer is public verifier randomness. A binding proof counts
   seeds for a fixed generator, with no distributional claim about it. */
#include "zk4_internal.h"

static const uint8_t magic[8] = {'P','T','Z',4,'O',1,0,0};

/* One rate block of KECCAK[704]. Byte 8 starts the seed. Pad after
   byte 87. The proof circuit leaves only words 1 through 10 free. */
void z4_initial(uint64_t state[25], Z4Purpose purpose) {
  unsigned length = purpose == Z4_POINT ? Z4_PAD : ZK4_ID;
  uint8_t head[8] = {'P','T','Z',4,(uint8_t)purpose,ZK4_SEED,
                     (uint8_t)(length>>8),(uint8_t)length};
  unsigned i;
  memset(state,0,25*sizeof *state);
  for (i = 0; i < 8; i++) state[0] |= (uint64_t)head[i] << (8*i);
  state[11] = 1;
  state[Z4_WORDS-1] = UINT64_C(1)<<63;
}

void z4_expand(uint8_t *out, Z4Purpose purpose, const uint8_t seed[ZK4_SEED]) {
  uint64_t a[25];
  unsigned n = purpose == Z4_POINT ? Z4_PAD : ZK4_ID;
  unsigned i, at;
  z4_initial(a,purpose);
  for (i = 0; i < ZK4_SEED; i++) a[1+i/8] |= (uint64_t)seed[i]<<(8*(i%8));
  for (at = 0; at < n; at += Z4_RATE) {
    sp_permute(a);
    for (i = 0; i < Z4_RATE; i++) out[at+i] = (uint8_t)(a[i/8]>>(8*(i%8)));
  }
  zk_forget(a,sizeof a);
}

void z4_seal(uint8_t id[ZK4_ID], Z4Purpose purpose, const uint8_t *shift,
             const uint8_t *seed) {
  unsigned i;
  z4_expand(id,purpose,seed);
  for (i = 0; i < ZK4_ID; i++) id[i] ^= shift[i];
}

int z4_offer_matches(const RomProgram *p, const Zk4Offer *offer) {
  StarkDigest id;
  if (!offer || memcmp(offer->header,magic,sizeof magic)) return 0;
  sp_identify(&id,p);
  return !memcmp(offer->program,id.bytes,sizeof id.bytes);
}

ZkError zk4_offer(const RomProgram *p, Zk4Offer *offer) {
  StarkDigest id;
  if (!offer) return ZK_OFFER;
  memset(offer,0,sizeof *offer);
  if (!sp_prepared(p)) return ZK_TARGET;
  if (!z_entropy(offer->input,sizeof offer->input) ||
      !z_entropy(offer->output,sizeof offer->output)) {
    memset(offer,0,sizeof *offer);
    return ZK_RANDOM;
  }
  sp_identify(&id,p);
  memcpy(offer->header,magic,sizeof magic);
  memcpy(offer->program,id.bytes,sizeof id.bytes);
  return ZK_OK;
}

/* Always use the first occurrence of a value, including an empty one. */
int z4_value_row(const LookupTable *table, const LookupOutput *value, unsigned *out) {
  const LookupOutput *v = NULL;
  unsigned i = 0;
  if (!out) return 0;
  *out = LOOKUP_ROWS;
  if (!table || !value) return 0;
  for (i = 0; i < table->n; i++) {
    v = &table->records[i].payload;
    if (*out == LOOKUP_ROWS && v->length == value->length &&
        !memcmp(v->bytes,value->bytes,v->length)) *out = i;
  }
  zk_forget(&i,sizeof i);
  zk_forget(&v,sizeof v);
  return *out < LOOKUP_ROWS;
}

ZkError zk4_open_output(const RomProgram *p, const Zk4Offer *offer, const Zk4OutputId *id,
                        const Zk4OutputOpening *opening, LookupOutput *output) {
  LookupOutput value;
  Zk4OutputId check;
  ZkError e = ZK_OPENING;
  unsigned i = 0, row = LOOKUP_ROWS;
  memset(&value,0,sizeof value);
  memset(&check,0,sizeof check);
  if (output) zk_forget(output,sizeof *output);
  if (!sp_prepared(p)) return ZK_TARGET;
  if (!z4_offer_matches(p,offer)) return ZK_OFFER;
  if (!opening || !output || !id) return e;
  if (opening->bytes[0] <= p->table->bound) {
    for (i = opening->bytes[0]+1; i < 64 && !opening->bytes[i]; i++) ;
    if (i == 64) {
      value.length = opening->bytes[0];
      memcpy(value.bytes,opening->bytes+1,value.length);
      if (z4_value_row(p->table,&value,&row)) {
        z4_seal(check.bytes,Z4_RESULT,offer->output[row],opening->bytes+64);
        if (!memcmp(check.bytes,id->bytes,ZK4_ID)) {
          *output = value;
          e = ZK_OK;
        }
      }
    }
  }
  zk_forget(&i,sizeof i);
  zk_forget(&row,sizeof row);
  zk_forget(&value,sizeof value);
  zk_forget(&check,sizeof check);
  return e;
}

/* The key is one uniform field element per antidiagonal. Reuse it for
   every point within this pass. Any nonzero difference has a last
   nonzero coordinate, giving one new pivot for every check. */
int z4_key(Z4Key *key, const uint8_t *bytes, unsigned cols) {
  ZCoins stream;
  if (cols > Z4_MAX_COLS || !cols) return 0;
  z_stream(&stream,bytes,Z4_KEY_BYTES);
  return z_sample(&stream,key->h,cols+Z4_CHECKS-1);
}

int z4_record(uint8_t *out, const Z4Key *key, const ZPoint *point, unsigned cols,
              const uint8_t *seed) {
  Zp v[Z4_MAX_COLS+Z4_CHECKS];
  uint8_t pad[Z4_PAD];
  ZCoins s;
  unsigned i, j;
  int ok;
  if (cols > Z4_MAX_COLS || !cols) return 0;
  z4_expand(pad,Z4_POINT,seed);
  z_stream(&s,pad,sizeof pad);
  ok = z_sample(&s,v,cols+Z4_CHECKS);
  if (ok) {
    for (i = 0; i < cols; i++) v[i] = zp_add(v[i],point->v[i]);
    for (j = 0; j < Z4_CHECKS; j++) {
      Zp sum = v[cols+j];
      for (i = 0; i < cols; i++) sum = zp_add(sum,zp_mul(key->h[i+j],point->v[i]));
      v[cols+j] = sum;
    }
    z_write(out,v,cols+Z4_CHECKS);
  }
  zk_forget(pad,sizeof pad);
  zk_forget(v,sizeof v);
  zk_forget(&s,sizeof s);
  return ok;
}

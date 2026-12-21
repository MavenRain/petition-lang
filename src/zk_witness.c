/* Private side only. Build the bit columns with word operations, then
   compare the last round with the independent sponge in stark_hash.c. */
#include "zk4_internal.h"

static void commitment(const RomProgram *p, const ZkOpening *secret, ZkCommitment *out) {
  StarkDigest id, hash;
  uint8_t block[67];
  sp_identify(&id,p);
  block[0] = secret->bytes[0];
  block[1] = secret->bytes[1];
  block[2] = 0;
  memcpy(block+3,secret->bytes+2,64);
  sp_hash(&hash,Z_TOKEN,id.bytes,sizeof id.bytes,block,sizeof block);
  memcpy(out->bytes,hash.bytes,sizeof out->bytes);
  zk_forget(block,sizeof block);
}

ZkError zk_commit(const RomProgram *p, unsigned token, ZkOpening *secret, ZkCommitment *out) {
  LookupState state;
  ZkError e = ZK_OK;
  if (secret) zk_forget(secret,sizeof *secret);
  if (out) memset(out,0,sizeof *out);
  if (!sp_prepared(p)) e = ZK_TARGET;
  else if (!secret || !out) e = ZK_INPUT;
  else {
    int found = lookup_select(p->table,&token,1,&state) == LK_OK;
    zk_forget(&state,sizeof state);
    if (!found) e = ZK_INPUT;
    else {
      secret->bytes[0] = (uint8_t)(token>>8);
      secret->bytes[1] = (uint8_t)token;
      if (!z_entropy(secret->bytes+2,64)) {
        zk_forget(secret,sizeof *secret);
        e = ZK_RANDOM;
      } else commitment(p,secret,out);
    }
  }
  zk_forget(&token,sizeof token);
  return e;
}

static ZkError commit_result(const RomProgram *program, const LookupOutput *row,
                             ZkOutputOpening *opening, ZkOutputCommitment *output) {
  StarkDigest id, value;
  if (row->length > program->table->bound) return ZK_TARGET;
  if (!z_entropy(opening->bytes+64,64)) {
    zk_forget(opening,sizeof *opening);
    return ZK_RANDOM;
  }
  memset(opening->bytes,0,64);
  opening->bytes[0] = row->length;
  memcpy(opening->bytes+1,row->bytes,row->length);
  sp_identify(&id,program);
  z_value(&value,&id,row);
  z_blind(output,&value,opening->bytes+64);
  zk_forget(&value,sizeof value);
  return ZK_OK;
}

ZkError z_claim(ZStatement *s, const ForwardTarget *target, const ZkOpening *secret,
                LookupAddress *address, ZClaim *claim, ZkOutputOpening *opening) {
  StarkTarget pair;
  LookupState state;
  unsigned token = 0;
  ZkError result;
  memset(&state,0,sizeof state);
  result = z_target(&pair,target);
  if (result == ZK_OK && !claim) result = ZK_INPUT;
  if (result == ZK_OK && claim->suite != Z_LEGACY && claim->suite != Z_PTZ3)
    result = ZK_HEADER;
  if (result == ZK_OK && claim->mode != Z_PUBLIC &&
      claim->mode != Z_COMMITTED && claim->mode != Z_PREDICATE) result = ZK_HEADER;
  if (result == ZK_OK && claim->mode == Z_PREDICATE &&
      !z_policy(NULL,&claim->as.predicate)) result = ZK_PREDICATE;
  if (result == ZK_OK && claim->mode == Z_COMMITTED && !opening) result = ZK_OPENING;
  if (result == ZK_OK && (!secret || !address)) result = ZK_INPUT;
  if (result == ZK_OK) {
    result = ZK_INPUT;
    token = (unsigned)secret->bytes[0]*256+secret->bytes[1];
    if (lookup_select(pair.program.table,&token,1,&state) == LK_OK) {
      const LookupOutput *row = &pair.program.table->records[state.address.row].payload;
      commitment(&pair.program,secret,&claim->input);
      result = ZK_OK;
      if (claim->mode == Z_PUBLIC) claim->as.output = *row;
      if (claim->mode == Z_COMMITTED)
        result = commit_result(&pair.program,row,opening,&claim->as.commitment);
      if (result == ZK_OK) result = z_statement_checked(s,&pair,target,claim);
      if (result == ZK_OK && !s->allowed[state.address.row]) result = ZK_PREDICATE;
      if (result == ZK_OK) *address = state.address;
    }
  }
  if (result != ZK_OK) {
    if (address) zk_forget(address,sizeof *address);
    if (opening) zk_forget(opening,sizeof *opening);
    if (s) zk_forget(s,sizeof *s);
  }
  /* One exit from here. The token and its row leave the stack. */
  zk_forget(&token,sizeof token);
  zk_forget(&state,sizeof state);
  return result;
}

#define Z_ROT64(x,n) ((n) ? (((x)<<(n)) | ((x)>>(64-(n)))) : (x))

static void wires(uint64_t *w) {
  unsigned i, j;
  uint64_t c = 0;
  for (i = 0; i < 5; i++) {
    c = w[Z_A+i];
    for (j = 0; j < 4; j++) {
      c ^= w[Z_A+5*(j+1)+i];
      w[Z_C+5*j+i] = c;
    }
    w[Z_ROT+i] = Z_ROT64(c,1);
  }
  for (i = 0; i < 5; i++) w[Z_D+i] = w[Z_C+15+(i+4)%5] ^ w[Z_ROT+(i+1)%5];
  for (i = 0; i < 25; i++) {
    w[Z_T+i] = w[Z_A+i] ^ w[Z_D+i%5];
    w[Z_V+z_pi(i)] = Z_ROT64(w[Z_T+i],z_rotation[i]);
  }
  for (i = 0; i < 25; i++) {
    unsigned row = Z_V+5*(i/5);
    w[Z_U+i] = ~w[row+(i+1)%5] & w[row+(i+2)%5];
    w[Z_O+i] = w[Z_V+i] ^ w[Z_U+i];
  }
  zk_forget(&c,sizeof c);
}

/* The selector is present at round zero of the input trace only. */
static void step(ZPoint *trace, unsigned offset, uint64_t *w, unsigned t) {
  unsigned b, i, cols = offset ? Z_SELECT : Z_WIDTH;
  wires(w);
  for (b = 0; b < 64; b++)
    for (i = 0; i < cols; i++) trace[64*b+t].v[offset+i] = (unsigned)(w[i] >> b)&1;
  memcpy(w+Z_A,w+Z_O,25*sizeof *w);
  w[Z_A] ^= z_round[t%24];
  w[Z_SELECT] = 0;
}

static int rounds(ZPoint *trace, unsigned offset, uint64_t *w,
                  const uint8_t *nonce, const uint64_t *stop) {
  unsigned i, t;
  for (i = 0; i < 64; i++) w[Z_A+2+i/8] ^= (uint64_t)nonce[i]<<(8*(i%8));
  for (t = 0; t < 24; t++) step(trace,offset,w,t);
  for (i = 0; i < 12; i++) if (w[Z_O+i] != stop[i]) return 0;
  return 1;
}

int z_witness(ZPoint *trace, const ZStatement *s, const ZkOpening *secret,
              LookupAddress address, const ZkOutputOpening *result) {
  uint64_t w[Z_WIDTH];
  int ok;
  memcpy(w+Z_A,s->start,sizeof s->start);
  w[Z_A+1] ^= (uint64_t)secret->bytes[0]<<40 | (uint64_t)secret->bytes[1]<<48;
  w[Z_SELECT] = UINT64_C(1)<<address.row;
  ok = rounds(trace,0,w,secret->bytes+2,s->stop);
  if (ok && s->layout.width == Z_WIDE) {
    memcpy(w+Z_A,s->prefixes[address.row],sizeof s->start);
    ok = result && rounds(trace,Z_WIDTH,w,result->bytes+64,s->result);
  }
  zk_forget(w,sizeof w);
  zk_forget(&address,sizeof address);
  return ok;
}

static int live_trace(ZPoint *trace, unsigned offset, const Z4Stops *stops,
                      unsigned row, const uint8_t *seed) {
  uint64_t w[Z_WIDTH], diff = 0;
  unsigned i, t;
  int ok;
  memcpy(w,stops->initial,sizeof stops->initial);
  w[Z_SELECT] = UINT64_C(1)<<row;
  for (i = 0; i < ZK4_SEED; i++) w[1+i/8] |= (uint64_t)seed[i]<<(8*(i%8));
  for (t = 0; t < Z4_ROUNDS; t++) {
    step(trace,offset,w,t);
    if (t%24 == 23)
      for (i = 0; i < Z4_WORDS; i++) diff |= w[Z_O+i]^stops->block[row][t/24][i];
  }
  ok = !diff;
  zk_forget(w,sizeof w);
  zk_forget(&diff,sizeof diff);
  zk_forget(&row,sizeof row);
  return ok;
}

int z4_witness(ZPoint *trace, const ZStatement *s, const Zk4Opening *input,
               unsigned row, const Zk4OutputOpening *result) {
  int ok = trace && s && input && s->layout.suite == Z_PTZ4 && s->live &&
           row < LOOKUP_ROWS && s->allowed[row] &&
           live_trace(trace,0,&s->live->input,row,input->bytes+2) &&
           (s->layout.width == Z_WIDTH ||
            (result && live_trace(trace,Z_WIDTH,&s->live->output,row,result->bytes+64)));
  zk_forget(&row,sizeof row);
  return ok;
}

/* Private side only. Build the bit columns with word operations, then
   compare the last round with the independent sponge in stark_hash.c. */
#include "zk_internal.h"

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
  int found;
  if (!sp_prepared(p)) return ZK_TARGET;
  if (!secret || !out) return ZK_INPUT;
  found = lookup_select(p->table,&token,1,&state) == LK_OK;
  zk_forget(&state,sizeof state);
  if (found) {
    secret->bytes[0] = (uint8_t)(token>>8);
    secret->bytes[1] = (uint8_t)token;
  }
  zk_forget(&token,sizeof token);
  if (!found) return ZK_INPUT;
  if (!z_entropy(secret->bytes+2,64)) {
    zk_forget(secret,sizeof *secret);
    return ZK_RANDOM;
  }
  commitment(p,secret,out);
  return ZK_OK;
}

ZkError z_claim(ZStatement *s, const ForwardTarget *target, const ZkOpening *secret,
                LookupAddress *address) {
  StarkTarget pair;
  ZkClaim claim;
  LookupState state;
  unsigned token;
  ZkError result = ZK_INPUT;
  ForwardError e = fw_select(&pair,target);
  if (e == FW_ROUTE) return ZK_ROUTE;
  if (e != FW_OK || !sp_prepared(&pair.program)) return ZK_TARGET;
  if (!secret) return ZK_INPUT;
  token = (unsigned)secret->bytes[0]*256+secret->bytes[1];
  if (lookup_select(pair.program.table,&token,1,&state) == LK_OK) {
    *address = state.address;
    claim.output = pair.program.table->records[address->row].payload;
    commitment(&pair.program,secret,&claim.input);
    result = z_statement(s,target,&claim);
  }
  /* One exit from here. The token and its row leave the stack. */
  zk_forget(&token,sizeof token);
  zk_forget(&state,sizeof state);
  return result;
}

static uint64_t rot(uint64_t x, unsigned n) {
  return n ? (x<<n) | (x>>(64-n)) : x;
}

static void wires(uint64_t *w) {
  unsigned i, j;
  for (i = 0; i < 5; i++) {
    uint64_t c = w[Z_A+i];
    for (j = 0; j < 4; j++) {
      c ^= w[Z_A+5*(j+1)+i];
      w[Z_C+5*j+i] = c;
    }
    w[Z_ROT+i] = rot(c,1);
  }
  for (i = 0; i < 5; i++) w[Z_D+i] = w[Z_C+15+(i+4)%5] ^ w[Z_ROT+(i+1)%5];
  for (i = 0; i < 25; i++) {
    w[Z_T+i] = w[Z_A+i] ^ w[Z_D+i%5];
    w[Z_V+z_pi(i)] = rot(w[Z_T+i],z_rotation[i]);
  }
  for (i = 0; i < 25; i++) {
    unsigned row = Z_V+5*(i/5);
    w[Z_U+i] = ~w[row+(i+1)%5] & w[row+(i+2)%5];
    w[Z_O+i] = w[Z_V+i] ^ w[Z_U+i];
  }
}

int z_witness(ZPoint *trace, const ZStatement *s, const ZkOpening *secret, LookupAddress address) {
  uint64_t w[Z_WIDTH];
  unsigned b, i, t;
  int ok = 1;
  memcpy(w+Z_A,s->start,sizeof s->start);
  w[Z_A+1] ^= (uint64_t)secret->bytes[0]<<40 | (uint64_t)secret->bytes[1]<<48;
  for (i = 0; i < 64; i++) w[Z_A+2+i/8] ^= (uint64_t)secret->bytes[2+i]<<(8*(i%8));
  w[Z_SELECT] = UINT64_C(1)<<address.row;
  for (t = 0; t < 24; t++) {
    wires(w);
    for (b = 0; b < 64; b++)
      for (i = 0; i < Z_WIDTH; i++) trace[64*b+t].v[i] = z_bit(w[i],b);
    memcpy(w+Z_A,w+Z_O,25*sizeof *w);
    w[Z_A] ^= z_round[t];
    w[Z_SELECT] = 0;
  }
  for (i = 0; i < 12; i++) if (w[Z_O+i] != s->stop[i]) ok = 0;
  zk_forget(w,sizeof w);
  zk_forget(&address,sizeof address);
  return ok;
}

/* Bind the length and all padded bytes to the program. Equal values in
   different rows give the same first digest. Never publish that digest. */
#include "zk_internal.h"

void z_value(StarkDigest *out, const StarkDigest *id, const LookupOutput *output) {
  uint8_t record[64] = {0};
  record[0] = output->length;
  memcpy(record+1,output->bytes,output->length);
  sp_hash(out,Z_VALUE,id->bytes,STARK_DIGEST,record,sizeof record);
  zk_forget(record,sizeof record);
}

void z_blind(ZkOutputCommitment *out, const StarkDigest *value, const uint8_t *nonce) {
  StarkDigest hash;
  uint8_t blind[67] = {0};
  memcpy(blind+3,nonce,64);
  sp_hash(&hash,Z_BLIND,value->bytes,STARK_DIGEST,blind,sizeof blind);
  memcpy(out->bytes,hash.bytes,STARK_DIGEST);
  zk_forget(&hash,sizeof hash);
  zk_forget(blind,sizeof blind);
}

/* A recipient can open the result without the input, the proof or the
   prover link. Checking execution separately still requires the proof. */
ZkError zk_open_output(const RomProgram *p, const ZkOutputCommitment *expected,
                      const ZkOutputOpening *opening, LookupOutput *output) {
  StarkDigest id, value;
  ZkOutputCommitment computed;
  LookupOutput row = {0};
  unsigned i = 0, n = 0, found = 0;
  ZkError e = ZK_OPENING;
  memset(&value,0,sizeof value);
  memset(&computed,0,sizeof computed);
  if (!output) return ZK_OPENING;
  memset(output,0,sizeof *output);
  if (!sp_prepared(p)) return ZK_TARGET;
  if (!expected || !opening) return ZK_OPENING;
  n = opening->bytes[0];
  if (n <= p->table->bound) {
    for (i = n+1; i < 64 && !opening->bytes[i]; i++) ;
    if (i == 64) {
      row.length = (uint8_t)n;
      memcpy(row.bytes,opening->bytes+1,n);
      for (i = 0; i < p->table->n; i++) {
        const LookupOutput *r = &p->table->records[i].payload;
        if (r->length == n && !memcmp(row.bytes,r->bytes,n)) found = 1;
      }
      sp_identify(&id,p);
      z_value(&value,&id,&row);
      z_blind(&computed,&value,opening->bytes+64);
      if (found && !memcmp(computed.bytes,expected->bytes,STARK_DIGEST)) {
        *output = row;
        e = ZK_OK;
      }
    }
  }
  zk_forget(&value,sizeof value);
  zk_forget(&computed,sizeof computed);
  zk_forget(&row,sizeof row);
  zk_forget(&n,sizeof n);
  zk_forget(&i,sizeof i);
  zk_forget(&found,sizeof found);
  return e;
}

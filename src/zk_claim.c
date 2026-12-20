/* Resolve the public relation without ever looking up a digest among
   the tokens. The checked S7 reader runs every allowed execution. */
#include "zk_internal.h"

static const struct { const char *name, *cause; } reasons[] = {
  {"ZK_OK","accepted"},
  {"ZK_SIZE","use exactly 4751720 PTZ1 bytes"},
  {"ZK_TARGET","check the program, complete weights and certificate"},
  {"ZK_ROUTE","match the base, file, complete request, ID and slot"},
  {"ZK_INPUT","check the private input or public PTZ1 commitment"},
  {"ZK_OUTPUT","supply an exact reachable output in lower case hex"},
  {"ZK_HEADER","match PTZ1, the target, commitment and output"},
  {"ZK_FIELD","use canonical PTZ1 field elements"},
  {"ZK_ROOT","check the salted openings against the committed blocks"},
  {"ZK_FOLD","check the blinded FRI batch"},
  {"ZK_SUM","the constraint sum must vanish on the trace domain"},
  {"ZK_AIR","check the private execution equations"},
  {"ZK_RANDOM","system randomness failed"},
  {"ZK_MEMORY","cannot allocate the bounded PTZ1 workspace"},
  {"ZK_BUDGET","domain check or challenge sampling failed"}
};

static unsigned reason(ZkError e) {
  return (unsigned)e < sizeof reasons/sizeof *reasons ? (unsigned)e : ZK_BUDGET;
}
const char *zk_code(ZkError e) { return reasons[reason(e)].name; }
const char *zk_cause(ZkError e) { return reasons[reason(e)].cause; }

/* The first rate block of sp_hash(Z_TOKEN,program,opening) is public.
   Absorb it, then add the public bytes, lengths and padding of block
   two. The token at 13..14 and the nonce at 16..79 enter in the AIR. */
static void boundaries(ZStatement *s) {
  uint8_t frame[192] = {'P','T','S',1,Z_TOKEN};
  unsigned i;
  z_store(frame+5,STARK_DIGEST);
  memcpy(frame+9,s->header+8,STARK_DIGEST);
  z_store(frame+105,67);
  frame[176] = 1;
  frame[191] = 128;
  for (i = 0; i < 96; i++) s->start[i/8] |= (uint64_t)frame[i] << (8*(i%8));
  sp_permute(s->start);
  for (i = 0; i < 96; i++) {
    s->start[i/8] ^= (uint64_t)frame[96+i] << (8*(i%8));
    s->stop[i/8] |= (uint64_t)s->header[200+i] << (8*(i%8));
  }
  s->stop[0] ^= z_round[23]; /* The last output column precedes iota. */
}

ZkError z_statement(ZStatement *s, const ForwardTarget *target, const ZkClaim *claim) {
  StarkTarget pair;
  StarkDigest id, binding;
  const LookupTable *t;
  uint8_t *p = s->header;
  unsigned i, matches = 0;
  ForwardError e = fw_checked_route(&pair,target);
  if (e == FW_ROUTE) return ZK_ROUTE;
  if (e != FW_OK || !sp_prepared(&pair.program) || !pair.weights || !pair.certificate ||
      rom_check(&pair.program,pair.weights,pair.nw,pair.certificate,pair.nc) != ROM_OK)
    return ZK_TARGET;
  if (!claim) return ZK_INPUT;
  t = pair.program.table;
  if (claim->output.length > t->bound) return ZK_OUTPUT;
  memset(s,0,sizeof *s);
  for (i = 0; i < t->n; i++) {
    const LookupOutput *row = &t->records[i].payload;
    s->token[i] = t->records[i].token;
    s->allowed[i] = row->length == claim->output.length &&
                    !memcmp(row->bytes,claim->output.bytes,row->length);
    matches += s->allowed[i];
  }
  if (!matches) return ZK_OUTPUT;
  sp_identify(&id,&pair.program);
  sp_hash(&binding,SP_CERTIFICATE,pair.weights,pair.nw,pair.certificate,pair.nc);
  memcpy(p,"PTZ\1\0\1\0\0",8);
  memcpy(p+8,id.bytes,STARK_DIGEST);
  memcpy(p+104,binding.bytes,STARK_DIGEST);
  memcpy(p+200,claim->input.bytes,STARK_DIGEST);
  p[296] = claim->output.length;
  memcpy(p+297,claim->output.bytes,claim->output.length);
  if (fw_bind_route(p,target) != FW_OK) return ZK_ROUTE;
  boundaries(s);
  return ZK_OK;
}

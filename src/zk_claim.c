/* Resolve the public relation without ever looking up a digest among
   the tokens. The checked S7 reader runs every allowed execution. */
#include "zk_internal.h"

static const struct { const char *name, *cause; } reasons[] = {
  {"ZK_OK","accepted"},
  {"ZK_SIZE","use the exact proof size for the requested disclosure"},
  {"ZK_TARGET","check the program, complete weights and certificate"},
  {"ZK_ROUTE","match the base, file, complete request, ID and slot"},
  {"ZK_INPUT","check the private input or input commitment"},
  {"ZK_OUTPUT","supply an exact reachable output in lower case hex"},
  {"ZK_HEADER","match the proof version, mode, target and expected claim"},
  {"ZK_FIELD","use canonical proof field elements"},
  {"ZK_ROOT","check the salted openings against the committed blocks"},
  {"ZK_FOLD","check the blinded FRI batch"},
  {"ZK_SUM","the constraint sum must vanish on the trace domain"},
  {"ZK_AIR","check the private execution equations"},
  {"ZK_RANDOM","system randomness failed"},
  {"ZK_MEMORY","cannot allocate the bounded proof workspace"},
  {"ZK_BUDGET","domain check or challenge sampling failed"},
  {"ZK_PREDICATE","supply a valid condition satisfied by the result"},
  {"ZK_OPENING","check the program, output commitment and private result opening"}
};

static unsigned reason(ZkError e) {
  return (unsigned)e < sizeof reasons/sizeof *reasons ? (unsigned)e : ZK_BUDGET;
}
const char *zk_code(ZkError e) { return reasons[reason(e)].name; }
const char *zk_cause(ZkError e) { return reasons[reason(e)].cause; }

/* Both commitments absorb 96 bytes and then 67 bytes. Compute the
   public part before the final permutation. For the output, prepare
   one possible state per public row, without disclosing which is used. */
static void initial(uint64_t start[25], uint8_t tag, const StarkDigest *id) {
  uint8_t frame[192] = {'P','T','S',1};
  unsigned i;
  frame[4] = tag;
  z_store(frame+5,STARK_DIGEST);
  memcpy(frame+9,id->bytes,STARK_DIGEST);
  z_store(frame+105,67);
  frame[176] = 1;
  frame[191] = 128;
  for (i = 0; i < 96; i++) start[i/8] |= (uint64_t)frame[i] << (8*(i%8));
  sp_permute(start);
  for (i = 0; i < 96; i++) start[i/8] ^= (uint64_t)frame[96+i] << (8*(i%8));
}

static void final_state(uint64_t stop[12], const uint8_t *digest) {
  unsigned i;
  for (i = 0; i < 96; i++) stop[i/8] |= (uint64_t)digest[i] << (8*(i%8));
  stop[0] ^= z_round[23]; /* The last output column precedes iota. */
}

ZkError z_target(StarkTarget *pair, const ForwardTarget *target) {
  ForwardError e = fw_checked_route(pair,target);
  if (e == FW_ROUTE) return ZK_ROUTE;
  if (e != FW_OK || !sp_prepared(&pair->program) || !pair->weights || !pair->certificate ||
      rom_check(&pair->program,pair->weights,pair->nw,pair->certificate,pair->nc) != ROM_OK)
    return ZK_TARGET;
  return ZK_OK;
}

ZkError z_statement_checked(ZStatement *s, const StarkTarget *pair,
                            const ForwardTarget *target, const ZClaim *claim) {
  StarkDigest id, binding, policy;
  const LookupTable *t;
  uint8_t *p = s->header;
  unsigned i, matches = 0;
  if (!claim) return ZK_INPUT;
  t = pair->program.table;
  if (claim->mode == Z_PUBLIC && claim->as.output.length > t->bound) return ZK_OUTPUT;
  if (claim->mode == Z_PREDICATE && !z_policy(&policy,&claim->as.predicate)) return ZK_PREDICATE;
  memset(s,0,sizeof *s);
  s->layout = z_layout(claim->mode);
  sp_identify(&id,&pair->program);
  for (i = 0; i < t->n; i++) {
    const LookupOutput *row = &t->records[i].payload;
    s->token[i] = t->records[i].token;
    if (row->length > t->bound) return ZK_TARGET;
    switch (claim->mode) {
      case Z_PUBLIC:
        s->allowed[i] = row->length == claim->as.output.length &&
                        !memcmp(row->bytes,claim->as.output.bytes,row->length);
        break;
      case Z_COMMITTED: {
        StarkDigest value;
        z_value(&value,&id,row);
        initial(s->prefixes[i],Z_BLIND,&value);
        s->allowed[i] = 1;
        break;
      }
      case Z_PREDICATE:
        s->allowed[i] = (uint8_t)z_matches(&claim->as.predicate,row);
        break;
      default: return ZK_HEADER;
    }
    matches += s->allowed[i];
  }
  if (!matches) return claim->mode == Z_PREDICATE ? ZK_PREDICATE : ZK_OUTPUT;
  sp_hash(&binding,SP_CERTIFICATE,pair->weights,pair->nw,pair->certificate,pair->nc);
  memcpy(p,"PTZ\1\0\1\0\0",8);
  memcpy(p+8,id.bytes,STARK_DIGEST);
  memcpy(p+104,binding.bytes,STARK_DIGEST);
  memcpy(p+200,claim->input.bytes,STARK_DIGEST);
  if (claim->mode == Z_PUBLIC) {
    p[296] = claim->as.output.length;
    memcpy(p+297,claim->as.output.bytes,claim->as.output.length);
  } else {
    p[3] = 2;
    p[296] = (uint8_t)claim->mode;
    if (claim->mode == Z_COMMITTED) {
      memcpy(p+304,claim->as.commitment.bytes,STARK_DIGEST);
      final_state(s->result,p+304);
    } else memcpy(p+304,policy.bytes,STARK_DIGEST);
  }
  if (fw_bind_route(p,target) != FW_OK) return ZK_ROUTE;
  initial(s->start,Z_TOKEN,&id);
  final_state(s->stop,p+200);
  return ZK_OK;
}

ZkError z_statement(ZStatement *s, const ForwardTarget *target, const ZClaim *claim) {
  StarkTarget pair;
  ZkError e = z_target(&pair,target);
  if (e != ZK_OK) return e;
  return z_statement_checked(s,&pair,target,claim);
}

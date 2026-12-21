/* Derive the constraints from the verifier's immutable target, offer,
   and exact claim. No field in the peer's header selects an equation. */
#include "zk4_internal.h"

static void stops(Z4Stops *s, unsigned i, const uint8_t *shift, const uint8_t *id) {
  unsigned j, b;
  for (b = 0; b < 2; b++) {
    uint64_t *w = s->block[i][b];
    for (j = 0; j < Z4_RATE; j++) {
      unsigned k = b*Z4_RATE+j;
      w[j/8] |= (uint64_t)(shift[k]^id[k])<<(8*(j%8));
    }
    w[0] ^= z_round[23]; /* O holds the state just before iota. */
  }
}

ZkError z4_statement(ZStatement *s, struct Z4Boundary *bounds, const ForwardTarget *target,
                     const Zk4Offer *offer, const Zk4Claim *claim) {
  StarkTarget pair;
  StarkDigest binding;
  Z4Header *h = &bounds->header;
  unsigned i, matches = 0;
  const LookupTable *t;
  ZkError e = z_target(&pair,target);
  if (e != ZK_OK) return e;
  if (!claim) return ZK_INPUT;
  if (!z4_offer_matches(&pair.program,offer)) return ZK_OFFER;
  memset(s,0,sizeof *s);
  memset(bounds,0,sizeof *bounds);
  bounds->program = pair.program;
  t = pair.program.table;
  s->live = bounds;
  s->layout.suite = Z_PTZ4;
  s->layout.width = claim->mode == ZK4_COMMITTED ? Z_WIDE : Z_WIDTH;
  s->layout.lanes = Z4_LANES;
  s->layout.cols = s->layout.width+2*Z4_LANES;
  s->layout.queries = Z4_Q;
  s->layout.salt = ZK4_SEED;
  memcpy(h->target,"PTZ\4\0\1\0\0",8);
  memcpy(h->target+8,offer->program,STARK_DIGEST);
  sp_hash(&binding,SP_CERTIFICATE,pair.weights,pair.nw,pair.certificate,pair.nc);
  memcpy(h->target+104,binding.bytes,STARK_DIGEST);
  if (fw_bind_route(h->target,target) != FW_OK) return ZK_ROUTE;
  sp_hash(&binding,Z4_OFFER,offer,sizeof *offer,NULL,0);
  memcpy(h->offer,binding.bytes,STARK_DIGEST);
  h->mode[0] = (uint8_t)claim->mode;
  memcpy(h->input,claim->input.bytes,ZK4_ID);
  z4_initial(bounds->input.initial,Z4_INPUT);
  switch (claim->mode) {
    case ZK4_PUBLIC:
      if (claim->as.output.length > t->bound) return ZK_OUTPUT;
      h->claim[0] = claim->as.output.length;
      memcpy(h->claim+1,claim->as.output.bytes,h->claim[0]);
      break;
    case ZK4_COMMITTED:
      memcpy(h->claim,claim->as.commitment.bytes,ZK4_ID);
      z4_initial(bounds->output.initial,Z4_RESULT);
      break;
    case ZK4_PREDICATE:
      if (!z_policy(&binding,&claim->as.predicate)) return ZK_PREDICATE;
      memcpy(h->claim,binding.bytes,STARK_DIGEST);
      break;
    default: return ZK_HEADER;
  }
  for (i = 0; i < t->n; i++) {
    const LookupOutput *row = &t->records[i].payload;
    if (row->length > t->bound) return ZK_TARGET;
    s->token[i] = t->records[i].token;
    stops(&bounds->input,i,offer->input[i],h->input);
    switch (claim->mode) {
      case ZK4_PUBLIC:
        s->allowed[i] = row->length == h->claim[0] && !memcmp(row->bytes,h->claim+1,row->length);
        break;
      case ZK4_COMMITTED: {
        unsigned j = LOOKUP_ROWS;
        if (!z4_value_row(t,row,&j)) return ZK_TARGET;
        stops(&bounds->output,i,offer->output[j],h->claim);
        s->allowed[i] = 1;
        break;
      }
      case ZK4_PREDICATE:
        s->allowed[i] = (uint8_t)z_matches(&claim->as.predicate,row);
        break;
    }
    matches += s->allowed[i];
  }
  if (!matches) return claim->mode == ZK4_PREDICATE ? ZK_PREDICATE : ZK_OUTPUT;
  return ZK_OK;
}

int z4_channel(const Zk4Channel *c) {
  return c && c->send && c->receive;
}

void z4_indices(unsigned *index, const ZFinal *coins) {
  unsigned i;
  for (i = 0; i < Z4_Q; i++)
    index[i] = i*Z4_GROUP+(coins->bytes[i]&(Z4_GROUP-1));
}

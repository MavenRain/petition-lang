/* The verifier receives an expected statement outside the proof.
   The header alone cannot select a program, input or output. */
#include "stark_internal.h"
#include <string.h>

static const struct { const char *code, *reason; } diagnostics[] = {
  {"SP_OK", "accepted"},
  {"SP_SIZE", "use exactly 28168 proof bytes"},
  {"SP_TARGET", "supply a checked program and its exact PTW and PTC"},
  {"SP_INPUT", "use one checked input with a unique commitment"},
  {"SP_OUTPUT", "supply the exact output bytes in lower case hex"},
  {"SP_HEADER", "check the protocol, machine, program, target, input and output"},
  {"SP_FIELD", "use a canonical field value below the prime"},
  {"SP_AIR", "check the start, row, position, feedback, symbol, stop and padding"},
  {"SP_DEGREE", "check the polynomial degree of each complete opening"},
  {"SP_ROOT", "check the root of each ordered tree"},
  {"SP_QUOTIENT", "use the exact composition quotient on the other coset"},
  {"SP_FOLD", "check both members of each FRI pair and the next layer"},
  {"SP_FINAL", "the last FRI layer must be constant"},
  {"SP_BUDGET", "challenge sampling or the domain check failed"},
  {"SP_MEMORY", "cannot allocate the proof workspace"}
};

const char *stark_code(StarkError e) {
  return diagnostics[e].code;
}

const char *stark_cause(StarkError e) {
  return diagnostics[e].reason;
}

int sp_prepared(const RomProgram *p) {
  const LookupTable *t = p ? p->table : NULL;
  return t && t->size && t->size <= LOOKUP_FRAME && t->n && t->n <= LOOKUP_ROWS &&
         t->bound <= LOOKUP_BOUND;
}

void sp_identify(StarkDigest *id, const RomProgram *p) {
  sp_hash(id,SP_PROGRAM,p->key,sizeof p->key,p->table->wire,p->table->size);
}

static void commit(StarkDigest *out, const StarkDigest *id, unsigned token) {
  uint8_t encoded[2];
  encoded[0] = (uint8_t)(token>>8);
  encoded[1] = (uint8_t)token;
  sp_hash(out,SP_TOKEN,id->bytes,STARK_DIGEST,encoded,2);
}

/* The table has at most 32 tokens. Refuse an ambiguous digest.
   This deterministic commitment does not hide the address. */
static int resolve(const LookupTable *t, const StarkDigest *id, const StarkDigest *wanted,
                   LookupAddress *address) {
  unsigned i, matches = 0;
  for (i = 0; i < t->n; i++) {
    StarkDigest candidate;
    commit(&candidate,id,t->records[i].token);
    if (!memcmp(candidate.bytes,wanted->bytes,STARK_DIGEST)) {
      address->row = (uint8_t)i;
      address->token = t->records[i].token;
      matches++;
    }
  }
  return matches == 1;
}

StarkError stark_input(const RomProgram *p, unsigned token, StarkDigest *out) {
  StarkDigest id;
  LookupState initial;
  LookupAddress selected;
  if (!sp_prepared(p)) return SP_TARGET;
  if (!out || lookup_select(p->table,&token,1,&initial) != LK_OK) return SP_INPUT;
  sp_identify(&id,p);
  commit(out,&id,token);
  if (!resolve(p->table,&id,out,&selected) || selected.row != initial.address.row) return SP_INPUT;
  return SP_OK;
}

StarkError sp_statement(SpStatement *s, const StarkTarget *target, const StarkClaim *expected) {
  static const uint8_t profile[] = {'P','T','S',1,LOOKUP_VERSION,LOOKUP_DECODING,SP_ROUNDS,1};
  StarkDigest id, binding;
  const LookupTable *t;
  const LookupOutput *row;
  if (!target || !sp_prepared(&target->program) ||
      rom_check(&target->program,target->weights,target->nw,
                target->certificate,target->nc) != ROM_OK) return SP_TARGET;
  t = target->program.table;
  sp_identify(&id,&target->program);
  if (!expected || !resolve(t,&id,&expected->input,&s->address)) return SP_INPUT;
  row = &t->records[s->address.row].payload;
  if (row->length > t->bound || row->length != expected->output.length ||
      memcmp(row->bytes,expected->output.bytes,row->length)) return SP_OUTPUT;
  s->output = *row;
  sp_hash(&binding,SP_CERTIFICATE,target->weights,target->nw,target->certificate,target->nc);
  memset(s->header,0,sizeof s->header);
  memcpy(s->header,profile,sizeof profile);
  memcpy(s->header+8,id.bytes,STARK_DIGEST);
  memcpy(s->header+104,binding.bytes,STARK_DIGEST);
  memcpy(s->header+200,expected->input.bytes,STARK_DIGEST);
  s->header[296] = row->length;
  memcpy(s->header+297,row->bytes,row->length);
  return SP_OK;
}

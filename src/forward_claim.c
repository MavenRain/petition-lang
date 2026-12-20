/* PTF1 reuses the S9 commitment to the table and token. The first
   eight bytes and the routed binding are specific to this relation. */
#include "forward_internal.h"

static const struct { const char *name, *cause; } reasons[] = {
  {"FW_OK","accepted"},
  {"FW_SIZE","use exactly 1399240 PTF1 bytes"},
  {"FW_TARGET","supply the checked program and the complete profile 1 pair"},
  {"FW_ROUTE","match the base, file, complete request, ID and slot"},
  {"FW_INPUT","use one token with a unique commitment"},
  {"FW_OUTPUT","use the exact byte string in lower case hex"},
  {"FW_HEADER","match the format, route, program, weights, input and output"},
  {"FW_FIELD","use canonical field coordinates"},
  {"FW_AIR","check every integer operation, prediction, stop and padding word"},
  {"FW_DEGREE","check all trace and quotient degrees"},
  {"FW_ROOT","check the ordered commitment against all openings"},
  {"FW_QUOTIENT","check the composition on the odd coset"},
  {"FW_FOLD","check every FRI pair"},
  {"FW_FINAL","require a constant at the last fold"},
  {"FW_BUDGET","domain check or challenge sampling failed"},
  {"FW_MEMORY","cannot allocate the fixed forward proof workspace"}
};

const char *forward_code(ForwardError e) { return reasons[e].name; }
const char *forward_cause(ForwardError e) { return reasons[e].cause; }

static const GgufRoute *selected(const ForwardRoute *r) {
  const GgufRequest *req = r->request;
  unsigned i;
  if (!req || req->count > GGUF_ROUTES || !r->id || r->id > UINT8_MAX) return NULL;
  for (i = 0; i < req->count; i++)
    if (req->entries[i].id == r->id) return req->entries+i;
  return NULL;
}

/* Selection itself has no authority. The statement below checks the
   complete request, including every other route and its coefficients. */
ForwardError fw_select(StarkTarget *pair, const ForwardTarget *target) {
  const GgufRoute *r;
  if (!target) return FW_TARGET;
  if (target->kind == FORWARD_PACKED) {
    *pair = target->as.packed;
    return FW_OK;
  }
  if (target->kind != FORWARD_GGUF) return FW_TARGET;
  r = selected(&target->as.gguf);
  if (!r) return FW_ROUTE;
  pair->program = r->program;
  pair->weights = r->weights.data;
  pair->nw = r->weights.size;
  pair->certificate = r->certificate.data;
  pair->nc = r->certificate.size;
  return FW_OK;
}

ForwardError fw_checked_route(StarkTarget *pair, const ForwardTarget *target) {
  ForwardError e = fw_select(pair,target);
  if (e != FW_OK) return e;
  if (target->kind == FORWARD_GGUF) {
    const ForwardRoute *r = &target->as.gguf;
    GgufError error;
    if (!r->base.data || !r->file.data ||
        !gguf_verify(r->base,r->file,r->request,&error)) return FW_ROUTE;
  }
  return FW_OK;
}

/* PTF1 and PTZ1 share the route fields and certificate binding. */
ForwardError fw_bind_route(uint8_t *p, const ForwardTarget *target) {
  if (target->kind == FORWARD_GGUF) {
    const ForwardRoute *r = &target->as.gguf;
    const GgufRoute *entry = selected(r);
    StarkDigest files, binding;
    if (!entry) return FW_ROUTE;
    p[4] = (uint8_t)r->request->count;
    p[5] = (uint8_t)entry->id;
    rom_put(p+6,entry->slot);
    sp_hash(&files,FW_FILES,r->base.data,r->base.size,r->file.data,r->file.size);
    sp_hash(&binding,FW_BIND,p+104,STARK_DIGEST,files.bytes,STARK_DIGEST);
    memcpy(p+104,binding.bytes,STARK_DIGEST);
  }
  return FW_OK;
}

ForwardError fw_statement(FwStatement *s, const ForwardTarget *target, const StarkClaim *claim) {
  StarkTarget pair;
  StarkError status;
  ForwardError e = fw_checked_route(&pair,target);
  if (e != FW_OK) return e;
  status = sp_statement(&s->public,&pair,claim);
  if (status == SP_INPUT) return FW_INPUT;
  if (status == SP_OUTPUT) return FW_OUTPUT;
  if (status != SP_OK ||
      rom_read_body(pair.program.table,pair.weights,pair.nw,&s->block) != ROM_OK)
    return FW_TARGET;
  memcpy(s->public.header,"PTF\1\0\1\0\0",8);
  return fw_bind_route(s->public.header,target);
}

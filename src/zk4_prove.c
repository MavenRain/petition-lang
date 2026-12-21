/* PTZ4 prover. Each pass draws an independent encoding and point seeds.
   Neither private opening is ever sent to the verifier. */
#include "zk4_internal.h"
#include "zk_work.h"

static unsigned position(const RomProgram *program, unsigned token) {
  LookupState state;
  unsigned row = LOOKUP_ROWS;
  if (lookup_select(program->table,&token,1,&state) == LK_OK) row = state.address.row;
  zk_forget(&state,sizeof state);
  zk_forget(&token,sizeof token);
  return row;
}

static unsigned selected(const RomProgram *program, const Zk4Opening *opening) {
  return position(program,256u*opening->bytes[0]+opening->bytes[1]);
}

ZkError zk4_commit(const RomProgram *p, const Zk4Offer *offer, unsigned token,
                   Zk4Opening *opening, Zk4InputId *id) {
  unsigned row = LOOKUP_ROWS;
  ZkError e = ZK_OK;
  if (opening) zk_forget(opening,sizeof *opening);
  if (id) memset(id,0,sizeof *id);
  if (!sp_prepared(p)) e = ZK_TARGET;
  else if (!z4_offer_matches(p,offer)) e = ZK_OFFER;
  else if (!opening || !id || token > 65535 || (row = position(p,token)) >= LOOKUP_ROWS)
    e = ZK_INPUT;
  else if (!z_entropy(opening->bytes+2,ZK4_SEED)) {
    zk_forget(opening,sizeof *opening);
    e = ZK_RANDOM;
  } else {
    opening->bytes[0] = (uint8_t)(token>>8);
    opening->bytes[1] = (uint8_t)token;
    z4_seal(id->bytes,Z4_INPUT,offer->input[row],opening->bytes+2);
  }
  zk_forget(&row,sizeof row);
  zk_forget(&token,sizeof token);
  return e;
}

ZkError zk4_commit_output(const RomProgram *p, const Zk4Offer *offer,
                          const Zk4Opening *input, Zk4OutputOpening *opening,
                          Zk4OutputId *id) {
  unsigned row = LOOKUP_ROWS, label = LOOKUP_ROWS;
  ZkError e = ZK_OK;
  if (opening) zk_forget(opening,sizeof *opening);
  if (id) memset(id,0,sizeof *id);
  if (!sp_prepared(p)) e = ZK_TARGET;
  else if (!z4_offer_matches(p,offer)) e = ZK_OFFER;
  else if (!opening || !id) e = ZK_OPENING;
  else if (!input || (row = selected(p,input)) >= LOOKUP_ROWS) e = ZK_INPUT;
  else {
    const LookupOutput *v = &p->table->records[row].payload;
    if (v->length > p->table->bound || !z4_value_row(p->table,v,&label))
      e = ZK_TARGET;
    else if (!z_entropy(opening->bytes+64,ZK4_SEED)) {
      zk_forget(opening,sizeof *opening);
      e = ZK_RANDOM;
    } else {
      opening->bytes[0] = v->length;
      memcpy(opening->bytes+1,v->bytes,v->length);
      z4_seal(id->bytes,Z4_RESULT,offer->output[label],opening->bytes+64);
    }
  }
  zk_forget(&row,sizeof row);
  zk_forget(&label,sizeof label);
  return e;
}

typedef struct {
  ZProver p;
  Z4Key key;
  uint8_t key_bytes[Z4_KEY_BYTES], replies[Z4_REPLY];
  uint8_t batch[Z4_GROUP*Z4_RECORD];
} LiveProver;

static ZkError send_points(LiveProver *work, const Zk4Channel *c) {
  ZProver *p = &work->p;
  unsigned i, cols = p->shape.cols;
  z4_indices(p->index,&p->response);
  for (i = 0; i < Z4_Q; i++) {
    unsigned j = p->index[i];
    memcpy(work->batch,p->salt+j*ZK4_SEED,ZK4_SEED);
    z_write(work->batch+ZK4_SEED,p->point[j].v,cols);
    if (c->send(c->context,work->batch,ZK4_SEED+4*cols) != 1) return ZK_CHANNEL;
  }
  return ZK_OK;
}

static ZkError prove_pass(LiveProver *work, const Zk4Channel *c, const ZStatement *s) {
  ZProver *p = &work->p;
  unsigned i, j, cols = p->shape.cols, size = 4*(cols+Z4_CHECKS);
  ZkError e;
  if (c->receive(c->context,work->key_bytes,Z4_KEY_BYTES) != 1) return ZK_CHANNEL;
  if (!z4_key(&work->key,work->key_bytes,cols)) return ZK_BUDGET;
  if (!z_encode(p)) return ZK_RANDOM;
  for (i = 0; i < Z_N; i += Z4_GROUP) {
    for (j = 0; j < Z4_GROUP; j++)
      if (!z4_record(work->batch+j*size,&work->key,p->point+i+j,cols,
                     p->salt+(i+j)*ZK4_SEED)) return ZK_BUDGET;
    if (c->send(c->context,work->batch,Z4_GROUP*size) != 1) return ZK_CHANNEL;
  }
  if (c->receive(c->context,p->seed.bytes,Z4_FIRST) != 1) return ZK_CHANNEL;
  e = z_replies(p,s,work->replies);
  if (e != ZK_OK) return e;
  if (c->send(c->context,work->replies,Z4_REPLY) != 1 ||
      c->receive(c->context,p->response.bytes,Z4_FINAL) != 1) return ZK_CHANNEL;
  return send_points(work,c);
}

static ZkError openings(const ZStatement *s, const Zk4Offer *offer, const Zk4Claim *claim,
                        const Zk4Opening *input, const Zk4OutputOpening *result,
                        unsigned *row) {
  const RomProgram *program = &s->live->program;
  Zk4InputId id;
  ZkError e = ZK_OK;
  if (!input || (*row = selected(program,input)) >= LOOKUP_ROWS) return ZK_INPUT;
  z4_seal(id.bytes,Z4_INPUT,offer->input[*row],input->bytes+2);
  if (memcmp(id.bytes,claim->input.bytes,ZK4_ID)) e = ZK_INPUT;
  zk_forget(&id,sizeof id);
  if (e != ZK_OK) return e;
  if (!s->allowed[*row]) return claim->mode == ZK4_PUBLIC ? ZK_OUTPUT : ZK_PREDICATE;
  if (claim->mode == ZK4_COMMITTED) {
    LookupOutput value;
    const LookupOutput *actual = &program->table->records[*row].payload;
    e = zk4_open_output(program,offer,&claim->as.commitment,result,&value);
    if (e == ZK_OK && (value.length != actual->length ||
        memcmp(value.bytes,actual->bytes,value.length))) e = ZK_OPENING;
    zk_forget(&value,sizeof value);
  } else if (result) e = ZK_OPENING;
  return e;
}

ZkError zk4_prove(const ForwardTarget *target, const Zk4Offer *offer,
                  const Zk4Claim *claim, const Zk4Opening *input,
                  const Zk4OutputOpening *result, const Zk4Channel *c) {
  ZStatement s;
  struct Z4Boundary bounds;
  LiveProver *work = NULL;
  unsigned pass, row = LOOKUP_ROWS;
  ZkError e;
  if (!z4_channel(c)) return ZK_CHANNEL;
  e = z4_statement(&s,&bounds,target,offer,claim);
  if (e == ZK_OK) e = openings(&s,offer,claim,input,result,&row);
  if (e == ZK_OK) {
    work = malloc(sizeof *work);
    if (!work) e = ZK_MEMORY;
  }
  if (work) {
    work->p.shape = s.layout;
    if (!z_domain(&work->p.domain)) e = ZK_BUDGET;
    for (pass = 0; pass < Z4_PASSES && e == ZK_OK; pass++) {
      if (!z4_witness(work->p.point,&s,input,row,result)) e = ZK_AIR;
      else if (!pass && c->send(c->context,(const uint8_t *)&bounds.header,
                               sizeof bounds.header) != 1) e = ZK_CHANNEL;
      else e = prove_pass(work,c,&s);
    }
    zk_forget(work,sizeof *work);
    free(work);
  }
  zk_forget(&row,sizeof row);
  return e;
}

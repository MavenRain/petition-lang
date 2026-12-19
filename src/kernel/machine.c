/* Finite observations of one issue snapshot. The index of a field
   contains the address, the whole table and the checked collection. */
#include "kernel/links.h"
#include "gguf_codec.h"

static const struct { const char *name; unsigned width; } fields[] = {
  {"IssueTable", LOOKUP_FRAME}, {"Address", 3}, {"Rom", ROM_WEIGHT_LIMIT},
  {"GgufBlock", ROM_WEIGHT_LIMIT}, {"Position", 1},
  {"Octet", 1}, {"Stop", 1}, {"Symbol", 2}, {"State", 4},
  {"Output", LOOKUP_BOUND+1}, {"Trace", TRACE_LIMIT}
};

static int field_number(const char *name) {
  unsigned i;
  for (i = 0; i < sizeof fields / sizeof *fields; i++)
    if (!strcmp(name, fields[i].name)) return (int)i;
  return -1;
}

const char *lookup_name(LookupKind kind) {
  return fields[kind].name;
}

int lookup_head(const char *name) {
  return field_number(name) >= 0;
}

int lookup_reserved(const char *name) {
  static const char *const names[] = {
    "tableOf", "address", "position", "octet", "stopAt", "dataSymbol",
    "stopSymbol", "byteOf", "stopOf", "SELECT", "COUNT", "EMIT", "halted",
    "payload", "outputAt", "runTrace", "recordTrace", "readTrace",
    "outputOf", "finalOf", "stepAt", "moveLookup", "romOf", "romTrace",
    "storeBlock", "loadBlock"
  };
  unsigned i;
  for (i = 0; i < sizeof names / sizeof *names; i++)
    if (!strcmp(name, names[i])) return 1;
  return 0;
}

static void require_ok(Kernel *k, LookupError e) {
  if (e != LK_OK) refuse(k, lookup_code(e), lookup_cause(e));
}

static Cell *need(Kernel *k, const Term *site, LookupKind kind) {
  Cell *x = expect(k, site, LINK);
  k->site = site;
  if (x->type->link_kind != L_LOOKUP || x->type->lookup.kind != kind)
    refuse(k, "K_TYPE", "expected another lookup judgment");
  return x;
}

static Type *indexed(Kernel *k, LookupKind kind, Cell *base) {
  Type *t;
  word_basis(k);
  t = type_of(k, LINK, base, NULL);
  t->link_kind = L_LOOKUP;
  t->lookup.kind = kind;
  t->bytes = fields[kind].width;
  t->leaves = 1;
  return t;
}

static Type *table_type(Kernel *k, Form f) {
  Cell *c = expect(k, f.arg[0], LINK);
  unsigned n, bound;
  Type *t;
  k->site = f.arg[0];
  if (c->type->link_kind != L_ISSUES) refuse(k, "K_TYPE", "use an Issues collection");
  if (c->link->form != CONCRETE || !c->link->repo)
    refuse(k, "K_BOUND", "use a concrete checked repository for a snapshot");
  n = literal(k, f.arg[1], LOOKUP_ROWS);
  if (!n) refuse(k, "K_BOUND", "a snapshot needs at least one record");
  bound = literal(k, f.arg[2], LOOKUP_BOUND);
  t = indexed(k, Q_TABLE, c);
  t->lookup.rows = (uint8_t)n;
  t->lookup.bound = (uint8_t)bound;
  return t;
}

static Type *block_type(Kernel *k, Cell *table, const Term *site) {
  unsigned r = literal(k,site,255);
  Type *t;
  if (!r) refuse(k,"K_BOUND","choose a route from 1 through 255");
  t = indexed(k,Q_GGUF,table);
  t->lookup.route = (uint8_t)r;
  return t;
}

Type *lookup_type(Kernel *k, Form f) {
  int kind = field_number(f.name);
  Cell *index;
  if (kind < 0 || f.count != (kind == Q_TABLE ? 3u : kind == Q_GGUF ? 2u : 1u))
    refuse(k, "K_ARITY", "supply the exact lookup indices");
  if (kind == Q_TABLE) return table_type(k, f);
  if (kind == Q_GGUF) return block_type(k,need(k,f.arg[0],Q_TABLE),f.arg[1]);
  index = need(k, f.arg[0], kind == Q_ADDRESS || kind == Q_ROM ? Q_TABLE : Q_ADDRESS);
  return indexed(k, (LookupKind)kind, index);
}

static int same_address(LookupAddress a, LookupAddress b) {
  return a.token == b.token && a.row == b.row;
}

int lookup_equal(Kernel *k, LookupKind kind, const LookupValue *a, const LookupValue *b) {
  switch (kind) {
  case Q_TABLE:
    if (a->table == b->table) return 1;
    charge(k, (unsigned)a->table->size);
    return a->table->size == b->table->size &&
           !memcmp(a->table->wire, b->table->wire, a->table->size);
  case Q_ADDRESS: return same_address(a->address, b->address);
  /* Conversion has checked the complete table index. The two
     coefficient observations partition the packed body. Equality
     in reverse order is equivalent to equality in stored order. */
  case Q_ROM: case Q_GGUF:
    if (a->rom == b->rom) return 1;
    charge(k,(unsigned)a->rom->size);
    return a->rom->size == b->rom->size &&
           !memcmp(a->rom->body,b->rom->body,a->rom->size);
  case Q_POSITION: return a->position == b->position;
  case Q_OCTET: return a->octet == b->octet;
  case Q_STOP: return 1;
  case Q_SYMBOL: return a->symbol == b->symbol;
  case Q_STATE:
    return same_address(a->state.address, b->state.address) &&
           a->state.position == b->state.position && a->state.input == b->state.input &&
           a->state.halt == b->state.halt;
  case Q_OUTPUT:
    charge(k, a->output->length+1u);
    return a->output->length == b->output->length &&
           !memcmp(a->output->bytes, b->output->bytes, a->output->length);
  case Q_TRACE:
    charge(k, (unsigned)a->trace->size);
    return a->trace->size == b->trace->size &&
           !memcmp(a->trace->bytes, b->trace->bytes, a->trace->size);
  }
  return 0;
}

static ByteSlice quoted(Kernel *k, const Term *arg) {
  k->site = arg;
  if (arg->kind != TERM_BYTES) refuse(k, "K_FORM", "supply a quoted byte slice");
  return arg->literal;
}

/* All scratch space has a fixed size. Only a validated frame can
   allocate an immutable snapshot in the guest arena. */
static Cell *table_literal(Kernel *k, Form f) {
  Type *t = table_type(k, f);
  unsigned n = t->lookup.rows, b = t->lookup.bound;
  ByteSlice s = quoted(k, f.arg[3]);
  LookupBudget limits = {1, LOOKUP_BOUND+1, LOOKUP_BOUND+1, TRACE_LIMIT};
  LookupTable checked, *saved;
  LinkValue *v;
  if (s.size > LOOKUP_FRAME) require_ok(k, LK_TABLE);
  charge(k, 4*(unsigned)s.size + 512 + n*(4*n + 40*(b+1) + 512));
  require_ok(k, lookup_prepare(&checked, t->left->link->repo, n, b, s.data, s.size, limits));
  saved = allocate(k, sizeof *saved);
  *saved = checked;
  v = allocate(k, sizeof *v);
  v->lookup.table = saved;
  return link_wrap(k, t, v);
}

/* The premise a : Address t was checked by lookup_select or by
   enumeration of the distinct map in the address proof context. */
static const LookupTable *snapshot(const Cell *a) {
  return a->type->left->link->lookup.table;
}

static const LookupOutput *record_of(const Cell *a) {
  return &snapshot(a)->records[a->link->lookup.address.row].payload;
}

static Cell *observation(Kernel *k, LookupKind kind, Cell *index, LookupValue value) {
  LinkValue *v = allocate(k, sizeof *v);
  v->lookup = value;
  return link_wrap(k, indexed(k, kind, index), v);
}

static Cell *rom_of(Kernel *k, Form f) {
  Cell *index = need(k, f.arg[0], Q_TABLE);
  const LookupTable *t = index->link->lookup.table;
  unsigned h = t->n*(t->bound+1);
  RomObservations *result;
  RomError e;
  LookupValue value;
  /* H <= 2048. Reserve all hidden groups before lowering, even if
     every row happens to be empty. */
  charge(k, 4096 + 64*h + h*((h+63)/64));
  result = allocate(k, sizeof *result);
  e = rom_observe(t,result);
  if (e != ROM_OK) refuse(k,rom_code(e),rom_cause(e));
  value.rom = result;
  return observation(k,Q_ROM,index,value);
}

static Cell *store_block(Kernel *k, Form f) {
  Cell *m = need(k,f.arg[0],Q_ROM);
  Type *type = block_type(k,m->type->left,f.arg[1]);
  const LookupTable *t = m->type->left->link->lookup.table;
  unsigned p = t->bound+1u, h = t->n*p;
  LinkValue *v;
  RomObservations *body;
  RomError e;
  charge(k,4096+64*h+h*((h+63)/64)+2*DENSE_GROUPS(t->n,p));
  body = allocate(k,sizeof *body);
  e = dense_observe(t,m->link->lookup.rom,body);
  if (e != ROM_OK) refuse(k,rom_code(e),rom_cause(e));
  v = allocate(k,sizeof *v);
  v->lookup.rom = body;
  return link_wrap(k,type,v);
}

static Cell *load_block(Kernel *k, Form f) {
  Cell *b = need(k,f.arg[0],Q_GGUF);
  return observation(k,Q_ROM,b->type->left,b->link->lookup);
}

static Cell *rom_trace(Kernel *k, Form f) {
  Cell *m = need(k, f.arg[0], Q_ROM);
  Cell *a = need(k, f.arg[1], Q_ADDRESS);
  LookupValue value;
  if (!convert(k,m->type->left,a->type->left))
    refuse(k,"K_TYPE","use an address at the exact layer table");
  value.trace = &m->link->lookup.rom->traces[a->link->lookup.address.row];
  charge(k,(unsigned)value.trace->size);
  return observation(k,Q_TRACE,a,value);
}

static Cell *step_value(Kernel *k, Cell *a, LookupStep step) {
  Type *symbol = indexed(k, Q_SYMBOL, a);
  Type *state = indexed(k, Q_STATE, a);
  Type *type = link_product(k, k->site, symbol, state);
  LinkValue *x = allocate(k, sizeof *x);
  LinkValue *y = allocate(k, sizeof *y);
  LinkValue *v = allocate(k, sizeof *v);
  x->lookup.symbol = step.symbol;
  y->lookup.state = step.state;
  v->first = x;
  v->second = y;
  return link_wrap(k, type, v);
}

static Cell *token_address(Kernel *k, Form f) {
  Cell *t = need(k, f.arg[0], Q_TABLE);
  unsigned token = literal(k, f.arg[1], UINT16_MAX);
  LookupState initial;
  LookupValue value;
  charge(k, t->type->lookup.rows);
  require_ok(k, lookup_select(t->link->lookup.table, &token, 1, &initial));
  value.address = initial.address;
  return observation(k, Q_ADDRESS, t, value);
}

static Cell *endpoint_state(Kernel *k, Form f) {
  Cell *a = need(k, f.arg[0], Q_ADDRESS);
  LookupAddress addr = a->link->lookup.address;
  LookupValue value;
  if (is(f, "SELECT", 1)) {
    unsigned token = addr.token;
    charge(k, snapshot(a)->n);
    require_ok(k, lookup_select(snapshot(a), &token, 1, &value.state));
  } else {
    const LookupOutput *w = record_of(a);
    value.state.address = addr;
    value.state.position = w->length;
    value.state.halt = 1;
    value.state.input = w->length ? w->bytes[w->length-1] : addr.token;
  }
  return observation(k, Q_STATE, a, value);
}

static Cell *operate(Kernel *k, Form f) {
  Cell *s = need(k, f.arg[0], Q_STATE);
  Cell *a = s->type->left;
  const LookupState *state = &s->link->lookup.state;
  LookupStep step;
  charge(k, 1);
  if (is(f, "COUNT", 1)) {
    unsigned pos;
    LookupValue value;
    require_ok(k, lookup_count(snapshot(a), state, &pos));
    value.position = (uint8_t)pos;
    return observation(k, Q_POSITION, a, value);
  }
  require_ok(k, lookup_emit(snapshot(a), state, &step));
  return step_value(k, a, step);
}

static Cell *scalar(Kernel *k, Form f) {
  Cell *a = need(k, f.arg[0], Q_ADDRESS);
  LookupValue value = {0};
  if (is(f, "position", 2)) {
    unsigned p = literal(k, f.arg[1], LOOKUP_BOUND);
    if (p > record_of(a)->length) require_ok(k, LK_POSITION);
    value.position = (uint8_t)p;
    return observation(k, Q_POSITION, a, value);
  }
  if (is(f, "octet", 2)) {
    value.octet = (uint8_t)literal(k, f.arg[1], UINT8_MAX);
    return observation(k, Q_OCTET, a, value);
  }
  return observation(k, Q_STOP, a, value);
}

static Cell *alternative(Kernel *k, Form f) {
  Cell *x;
  LookupValue value = {0};
  if (is(f, "dataSymbol", 1) || is(f, "stopSymbol", 1)) {
    int data = is(f, "dataSymbol", 1);
    x = need(k, f.arg[0], data ? Q_OCTET : Q_STOP);
    value.symbol = data ? x->link->lookup.octet : LOOKUP_STOP;
    return observation(k, Q_SYMBOL, x->type->left, value);
  }
  x = need(k, f.arg[0], Q_SYMBOL);
  if (is(f, "byteOf", 1)) {
    if (x->link->lookup.symbol >= LOOKUP_STOP) refuse(k, "K_TYPE", "expected a byte symbol");
    value.octet = (uint8_t)x->link->lookup.symbol;
    return observation(k, Q_OCTET, x->type->left, value);
  }
  if (x->link->lookup.symbol != LOOKUP_STOP) refuse(k, "K_TYPE", "expected a stop symbol");
  return observation(k, Q_STOP, x->type->left, value);
}

static Cell *payload(Kernel *k, Form f) {
  Cell *a = need(k, f.arg[0], Q_ADDRESS);
  unsigned length = record_of(a)->length;
  ByteSlice s = quoted(k, f.arg[1]);
  LookupValue value;
  LookupOutput w = {0}, *saved;
  charge(k, 4*length+1);
  if (s.size != 2*length || !lookup_hex(s.data, s.size, w.bytes, length))
    require_ok(k, LK_OUTPUT);
  w.length = (uint8_t)length;
  saved = allocate(k, sizeof *saved);
  *saved = w;
  value.output = saved;
  return observation(k, Q_OUTPUT, a, value);
}

static Cell *trace(Kernel *k, Form f) {
  Cell *a = need(k, f.arg[0], Q_ADDRESS);
  const LookupTable *t = snapshot(a);
  LookupAddress addr = a->link->lookup.address;
  LookupTrace h, *saved;
  LookupValue value;
  charge(k, 4*t->n + 40*(t->bound+1) + 512);
  if (is(f, "runTrace", 1)) {
    require_ok(k, lookup_run(t, addr, &h));
  } else if (is(f, "recordTrace", 1)) {
    require_ok(k, lookup_reference(t, addr, &h));
    require_ok(k, lookup_check(t, addr, h.bytes, h.size));
  } else {
    ByteSlice s = quoted(k, f.arg[1]);
    h.size = lookup_trace_size(t->bound);
    if (s.size != 2*h.size) require_ok(k, LK_TRACE_SIZE);
    charge(k, 2*(unsigned)s.size);
    if (!lookup_hex(s.data, s.size, h.bytes, h.size)) require_ok(k, LK_TRACE_INIT);
    require_ok(k, lookup_check(t, addr, h.bytes, h.size));
  }
  saved = allocate(k, sizeof *saved);
  saved->size = h.size;
  memcpy(saved->bytes, h.bytes, h.size);
  value.trace = saved;
  return observation(k, Q_TRACE, a, value);
}

static unsigned position_at(Kernel *k, Cell *a, const Term *site) {
  Type *t = indexed(k, Q_POSITION, a);
  Cell *p = check_cell(k, site, t);
  return p->link->lookup.position;
}

static Cell *output_at(Kernel *k, Form f) {
  Cell *o = need(k, f.arg[0], Q_OUTPUT);
  Cell *a = o->type->left;
  const LookupOutput *w = o->link->lookup.output;
  unsigned pos = position_at(k, a, f.arg[1]);
  LookupValue value;
  value.symbol = pos == w->length ? LOOKUP_STOP : w->bytes[pos];
  return observation(k, Q_SYMBOL, a, value);
}

/* Only a verified trace can reach these projections. The dependent
   position bounds the row offset. At stop the input is unchanged. */
static Cell *projection(Kernel *k, Form f) {
  Cell *h = need(k, f.arg[0], Q_TRACE);
  Cell *a = h->type->left;
  const uint8_t *p = h->link->lookup.trace->bytes;
  unsigned length = record_of(a)->length, pos;
  const uint8_t *row;
  LookupStep step;
  LookupValue value;
  if (is(f, "outputOf", 1)) {
    LookupOutput *w;
    charge(k, length+1);
    w = allocate(k, sizeof *w);
    w->length = (uint8_t)length;
    memcpy(w->bytes, p+TRACE_START, length);
    value.output = w;
    return observation(k, Q_OUTPUT, a, value);
  }
  pos = is(f, "finalOf", 1) ? length : position_at(k, a, f.arg[1]);
  row = p + TRACE_START + snapshot(a)->bound + TRACE_STRIDE*pos;
  step.symbol = (uint16_t)(256u*row[4] + row[5]);
  step.state.address = a->link->lookup.address;
  step.state.halt = row[6];
  step.state.position = (uint8_t)(row[1] + !step.state.halt);
  step.state.input = step.state.halt ? (uint16_t)(256u*row[2] + row[3]) : step.symbol;
  if (is(f, "stepAt", 2)) return step_value(k, a, step);
  value.state = step.state;
  return observation(k, Q_STATE, a, value);
}

static Type *move_fields(Kernel *k, Type *t, Cell *from, Cell *to) {
  Type *out;
  if (t->link_kind == L_PROD) {
    Type *a = move_fields(k, t->first, from, to);
    Type *b = move_fields(k, t->second, from, to);
    return link_product(k, k->site, a, b);
  }
  if (t->link_kind != L_LOOKUP || !convert(k, t->left, from))
    refuse(k, "K_TRANSPORT", "each lookup field must have the source index");
  out = indexed(k, t->lookup.kind, to);
  out->lookup = t->lookup;
  return out;
}

static Cell *move_lookup(Kernel *k, Form f) {
  Cell *p = expect(k, f.arg[0], PATH);
  Sub u = section(k, k->dims, dimension(k, f.arg[1]));
  Sub v = section(k, k->dims, dimension(k, f.arg[2]));
  Cell *x = expect(k, f.arg[3], LINK);
  Cell *from, *to;
  k->site = f.arg[3];
  if (p->type->family->sort != LINK)
    refuse(k, "K_TRANSPORT", "moveLookup needs a discrete index path");
  from = subst(k, p->line, &u);
  to = subst(k, p->line, &v);
  if (!convert(k, from, to)) refuse(k, "K_TRANSPORT", "lookup indices must agree");
  return link_wrap(k, move_fields(k, x->type, from, to), x->link);
}

Cell *lookup_term(Kernel *k, Form f) {
  if (is(f, "tableOf", 4)) return table_literal(k, f);
  if (is(f, "address", 2)) return token_address(k, f);
  if (is(f, "romOf", 1)) return rom_of(k, f);
  if (is(f, "storeBlock", 2)) return store_block(k,f);
  if (is(f, "loadBlock", 1)) return load_block(k,f);
  if (is(f, "romTrace", 2)) return rom_trace(k, f);
  if (!strcmp(f.name, "SELECT") && f.count != 1) require_ok(k, LK_INPUT);
  if (is(f, "SELECT", 1) || is(f, "halted", 1)) return endpoint_state(k, f);
  if (is(f, "COUNT", 1) || is(f, "EMIT", 1)) return operate(k, f);
  if (is(f, "position", 2) || is(f, "octet", 2) || is(f, "stopAt", 1)) return scalar(k, f);
  if (is(f, "dataSymbol", 1) || is(f, "stopSymbol", 1) ||
      is(f, "byteOf", 1) || is(f, "stopOf", 1)) return alternative(k, f);
  if (is(f, "payload", 2)) return payload(k, f);
  if (is(f, "outputAt", 2)) return output_at(k, f);
  if (is(f, "runTrace", 1) || is(f, "recordTrace", 1) || is(f, "readTrace", 2))
    return trace(k, f);
  if (is(f, "outputOf", 1) || is(f, "finalOf", 1) || is(f, "stepAt", 2))
    return projection(k, f);
  if (is(f, "moveLookup", 4)) return move_lookup(k, f);
  if (lookup_reserved(f.name)) refuse(k, "K_ARITY", "supply the exact lookup arguments");
  return NULL;
}

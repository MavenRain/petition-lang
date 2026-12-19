/* Formation, indexing and conversion data for the finite judgments. */
#include "kernel/finite.h"

static const struct {
  const char *name;
  FiniteKind kind;
  unsigned arity;
} heads[] = {
  {"View", VIEW, 1}, {"CellQ", CELL_Q, 1}, {"DualQ", DUAL_Q, 1},
  {"Arrow", ARROW, 2}, {"Step", STEP, 2}, {"Probe", PROBE, 2},
  {"Lift", LIFT, 2}, {"Monoid", MONOID, 1}, {"Member", MEMBER, 1},
  {"Action", ACTION, 2}
};

static int head_number(const char *name) {
  unsigned i;
  for (i = 0; i < sizeof heads / sizeof *heads; i++)
    if (!strcmp(name, heads[i].name)) return (int)i;
  return -1;
}

const char *finite_name(FiniteKind kind) {
  return heads[kind].name;
}

int finite_head(const char *name) {
  return head_number(name) >= 0;
}

int finite_reserved(const char *name) {
  static const char *const words[] = {
    "views", "row", "rows", "classOf", "dualOf", "cellPair", "dualPair",
    "reindex", "turnCell", "frontOf", "rearOf", "descend", "applyLift",
    "arrowOf", "atArrow", "afterArrow", "steps", "useStep", "unitStep",
    "thenStep", "pureStep", "cellUnit", "bindCell", "mapCell", "probeOf",
    "readWith", "baseProbe", "counit", "extendCell", "thenProbe", "mapDual",
    "asProbe", "asStep", "monoidOf", "unitOf", "member", "times", "twist",
    "actionOf", "advance", "retreat", "On", "Together", "together"
  };
  unsigned i;
  for (i = 0; i < sizeof words / sizeof *words; i++)
    if (!strcmp(name, words[i])) return 1;
  return finite_head(name);
}

Cell *require_kind(Kernel *k, const Term *t, FiniteKind kind) {
  Cell *x = expect(k, t, FINITE);
  if (x->type->kind != kind) {
    k->site = t;
    refuse(k, "K_TYPE", "expected a different finite judgment");
  }
  return x;
}

Cell *require_class(Kernel *k, const Term *t) {
  Cell *x = expect(k, t, FINITE);
  if (x->type->kind != CELL_Q && x->type->kind != DUAL_Q) {
    k->site = t;
    refuse(k, "K_TYPE", "expected a cell or dual class");
  }
  return x;
}

void require_index(Kernel *k, const Term *site, Cell *actual, Cell *expected) {
  k->site = site;
  if (!convert(k, actual, expected))
    refuse(k, "K_TYPE", "the finite indices differ, supply checked transport");
}

static void binary_fibre(Kernel *k, Cell *a) {
  unsigned v;
  for (v = 0; v < (1u << a->dims); v++) {
    Fiber f = a->at[v].fiber;
    if (f.trunc || f.size != 2)
      refuse(k, "K_VIEW", "use a basic two-point fibre");
  }
}

static unsigned monoid_size(Kernel *k, Cell *g) {
  unsigned v;
  Fiber f = g->at[0].fiber;
  if (f.trunc || !f.size || f.size > ELEMENTS)
    refuse(k, "K_BOUND", "use a basic monoid carrier of size 1 through 6");
  for (v = 1; v < (1u << g->dims); v++)
    if (!same_code(f, g->at[v].fiber) || !same_map(across(g, 0, v), identity()))
      refuse(k, "K_SECTION", "use a constant carrier for the multiplication table");
  return f.size;
}

/* The left and right arguments of each type are checked before this call.
   Charges for a finite table include every stored entry at every vertex. */
Type *table_type(Kernel *k, FiniteKind kind, Cell *a, Cell *b) {
  Type *t = type_of(k, FINITE, a, b);
  unsigned n;
  t->kind = kind;
  switch (kind) {
  case VIEW:
    binary_fibre(k, a);
    t->bytes = POSITIONS;
    break;
  case CELL_Q: case DUAL_Q: case MEMBER:
    t->bytes = 1;
    break;
  case ARROW: case STEP:
    binary_fibre(k, a);
    if (kind == ARROW) binary_fibre(k, b);
    t->bytes = 2;
    break;
  case PROBE: case LIFT:
    if (kind == PROBE) binary_fibre(k, b);
    t->bytes = CLASSES;
    break;
  case MONOID:
    n = monoid_size(k, a);
    t->bytes = 1 + n*n + n;
    break;
  case ACTION:
    t->bytes = 2 * CLASSES * monoid_size(k, a->type->left);
    break;
  }
  return t;
}

Type *finite_type(Kernel *k, Form f) {
  int i = head_number(f.name);
  FiniteKind kind;
  Cell *a, *b = NULL;
  if (i < 0 || f.count != heads[i].arity)
    refuse(k, "K_ARITY", "supply the exact finite type indices");
  kind = heads[i].kind;
  if (kind == MEMBER || kind == ACTION)
    a = require_kind(k, f.arg[0], MONOID);
  else if (kind == CELL_Q || kind == DUAL_Q || kind == PROBE || kind == LIFT)
    a = require_kind(k, f.arg[0], VIEW);
  else
    a = expect(k, f.arg[0], U_SMALL);
  if (f.count == 2)
    b = kind == ARROW || kind == PROBE ? expect(k, f.arg[1], U_SMALL)
                                      : require_kind(k, f.arg[1], VIEW);
  return table_type(k, kind, a, b);
}

Cell *new_table(Kernel *k, Type *t) {
  Cell *x = cell(k, t, k->dims);
  unsigned v, n = 1u << k->dims;
  uint8_t *data;
  charge(k, n * t->bytes);
  data = allocate(k, n * t->bytes);
  for (v = 0; v < n; v++) x->at[v].table = data + v * t->bytes;
  return x;
}

Cell *diagram(Kernel *k, FiniteKind kind, Cell *a, Cell *b) {
  return new_table(k, table_type(k, kind, a, b));
}

unsigned position(Kernel *k, const Term *t, unsigned size) {
  k->site = t;
  if (t->kind != TERM_NAT) refuse(k, "K_BOUND", "supply a literal finite position");
  if (t->nat >= size) refuse(k, "K_INDEX", "position outside the declared carrier");
  return (unsigned)t->nat;
}

static Form shape(Kernel *k, const Term *t, const char *name, unsigned n) {
  Form f = form(k, t);
  if (!is(f, name, n)) refuse(k, "K_TABLE", "supply every table entry exactly once");
  return f;
}

Form rows(Kernel *k, const Term *t, unsigned n) {
  return shape(k, t, "rows", n);
}

void read_row(Kernel *k, const Term *t, unsigned n, unsigned bound, uint8_t *out) {
  Form f = shape(k, t, "row", n);
  unsigned i;
  charge(k, n);
  for (i = 0; i < n; i++) {
    k->site = f.arg[i];
    if (f.arg[i]->kind != TERM_NAT)
      refuse(k, "K_BOUND", "a table entry must be a bounded literal");
    if (f.arg[i]->nat >= bound)
      refuse(k, "K_TABLE", "table entry outside the declared result type");
    out[i] = (uint8_t)f.arg[i]->nat;
  }
}

/* To eliminate a class, first check all positions in each inverse image.
   A target view makes agreement a comparison of both output observations. */
void descend_row(Kernel *k, const Term *t, const uint8_t *source, const uint8_t *target,
                 uint8_t *out) {
  unsigned i, seen = 0;
  uint8_t raw[POSITIONS];
  read_row(k, t, POSITIONS, target ? POSITIONS : 2, raw);
  charge(k, POSITIONS);
  for (i = 0; i < POSITIONS; i++) {
    unsigned x = source[i];
    uint8_t y = target ? target[raw[i]] : raw[i];
    if ((seen & (1u << x)) && out[x] != y) {
      Form f = form(k, t);
      k->site = f.arg[i];
      refuse(k, "K_DESCENT", "equivalent positions give different results");
    }
    out[x] = y;
    seen |= 1u << x;
  }
  if (seen != 15) refuse(k, "K_VIEW", "missing observation pair");
}

/* Act on both readings by the same checked bijection. In the dual this
   preserves the direction, since a bijection preserves equality. */
static uint8_t carry(Perm p, uint8_t x) {
  return observation_pair(p.at[x >> 1], p.at[x & 1]);
}

static Cell *reindex(Kernel *k, Form f) {
  Cell *p = expect(k, f.arg[0], PATH);
  Sub from = section(k, k->dims, dimension(k, f.arg[1]));
  Sub to = section(k, k->dims, dimension(k, f.arg[2]));
  Cell *x = expect(k, f.arg[3], FINITE);
  Cell *view, *moved, *y;
  FiniteKind kind = x->type->kind;
  unsigned i, v;
  k->site = f.arg[3];
  if (kind != CELL_Q && kind != DUAL_Q && kind != VIEW)
    refuse(k, "K_TRANSPORT", "transport a presentation or a class");
  view = kind == VIEW ? x : x->type->left;
  if (p->type->family->sort != U_SMALL ||
      !convert(k, view->type->left, subst(k, p->line, &from)))
    refuse(k, "K_TRANSPORT", "use the source fibre of the universe path");
  moved = diagram(k, VIEW, subst(k, p->line, &to), NULL);
  y = kind == VIEW ? moved : diagram(k, kind, moved, NULL);
  for (v = 0; v < (1u << k->dims); v++) {
    Perm action = across(p->line, from.index[v], to.index[v]);
    for (i = 0; i < POSITIONS; i++)
      moved->at[v].table[i] = carry(action, view->at[v].table[i]);
    if (kind != VIEW) y->at[v].table[0] = carry(action, x->at[v].table[0]);
  }
  return y;
}

/* Check the square from vertex zero to v. The raw positions are fixed.
   The source and the result of a function can have different transports. */
static int commutes(Type *t, unsigned v, const uint8_t *base, const uint8_t *row) {
  Perm a, b;
  unsigned i;
  switch (t->kind) {
  case VIEW:
    a = across(t->left, 0, v);
    for (i = 0; i < POSITIONS; i++)
      if (carry(a, base[i]) != row[i]) return 0;
    return 1;
  case CELL_Q: case DUAL_Q:
    return carry(across(t->left->type->left, 0, v), base[0]) == row[0];
  case ARROW: case STEP:
    a = across(t->left, 0, v);
    b = across(t->kind == ARROW ? t->right : t->right->type->left, 0, v);
    for (i = 0; i < 2; i++)
      if (row[a.at[i]] != (t->kind == ARROW ? b.at[base[i]] : carry(b, base[i]))) return 0;
    return 1;
  case PROBE: case LIFT:
    a = across(t->left->type->left, 0, v);
    b = across(t->kind == PROBE ? t->right : t->right->type->left, 0, v);
    for (i = 0; i < CLASSES; i++)
      if (row[carry(a, (uint8_t)i)] !=
          (t->kind == PROBE ? b.at[base[i]] : carry(b, base[i]))) return 0;
    return 1;
  case MONOID: case MEMBER:
    return !memcmp(row, base, t->bytes);
  case ACTION:
    a = across(t->right->type->left, 0, v);
    for (i = 0; i < t->bytes; i += CLASSES) {
      unsigned j;
      for (j = 0; j < CLASSES; j++)
        if (row[i + carry(a, (uint8_t)j)] != carry(a, base[i+j])) return 0;
    }
    return 1;
  }
  return 0;
}

Cell *finite_term(Kernel *k, Form f) {
  const Term *site = k->site;
  unsigned v;
  Cell *x = is(f, "reindex", 4) ? reindex(k, f) : cell_operation(k, f);
  if (!x) x = action_operation(k, f);
  if (!x) return NULL;
  k->site = site;
  if (x->type->sort == EL) {
    check_section(k, x);
  } else {
    for (v = 1; v < (1u << k->dims); v++) {
      charge(k, x->type->bytes);
      if (!commutes(x->type, v, x->at[0].table, x->at[v].table))
        refuse(k, "K_SECTION", "the table does not commute with fibre transport");
    }
  }
  return x;
}

/* Finite cubes in the groupoid of labelled sets and bijections. */
#include "kernel/internal.h"

unsigned size_of(Fiber f) {
  return f.trunc ? (f.size != 0) : f.size;
}

int same_code(Fiber a, Fiber b) {
  return a.label == b.label && a.size == b.size && a.trunc == b.trunc;
}

Perm identity(void) {
  Perm p;
  unsigned i;
  for (i = 0; i < WIDTH; i++) p.at[i] = (uint8_t)i;
  return p;
}

Perm compose(Perm after, Perm before) {
  Perm p;
  unsigned i;
  for (i = 0; i < WIDTH; i++) p.at[i] = after.at[before.at[i]];
  return p;
}

Perm inverse(Perm p) {
  Perm q;
  unsigned i;
  for (i = 0; i < WIDTH; i++) q.at[p.at[i]] = (uint8_t)i;
  return q;
}

int same_map(Perm a, Perm b) {
  return !memcmp(a.at, b.at, WIDTH);
}

Perm across(const Cell *a, unsigned u, unsigned v) {
  return compose(a->at[v].map, inverse(a->at[u].map));
}

Type *type_of(Kernel *k, Sort sort, Cell *left, Cell *right) {
  Type *t = allocate(k, sizeof *t);
  t->sort = sort;
  t->left = left;
  t->right = right;
  return t;
}

Cell *cell(Kernel *k, Type *type, unsigned dims) {
  Cell *x;
  unsigned i;
  if (dims > DIMENSIONS) refuse(k, "K_BOUND", "too many equality dimensions");
  charge(k, 1u << dims);
  x = allocate(k, sizeof *x + (1u << dims) * sizeof(Point));
  x->type = type;
  x->dims = dims;
  for (i = 0; i < (1u << dims); i++) x->at[i].map = identity();
  return x;
}

/* index[v] gives the old vertex at the new vertex v. */
Sub weaken(Kernel *k, unsigned from, unsigned to) {
  Sub s;
  unsigned i;
  if (to > DIMENSIONS || from > to) refuse(k, "K_BOUND", "invalid dimension extension");
  s.from = from;
  s.to = to;
  for (i = 0; i < (1u << to); i++) s.index[i] = i & ((1u << from) - 1u);
  return s;
}

Sub section(Kernel *k, unsigned dims, uint32_t r) {
  Sub s;
  unsigned v;
  if (dims >= DIMENSIONS) refuse(k, "K_BOUND", "no space for the bound dimension");
  s.from = dims + 1;
  s.to = dims;
  for (v = 0; v < (1u << dims); v++) s.index[v] = v | (((r >> v) & 1u) << dims);
  return s;
}

static Sub lift(Kernel *k, const Sub *s) {
  Sub result;
  unsigned v;
  if (s->from >= DIMENSIONS || s->to >= DIMENSIONS)
    refuse(k, "K_BOUND", "substitution under a path exceeds the dimension limit");
  result.from = s->from + 1;
  result.to = s->to + 1;
  for (v = 0; v < (1u << s->to); v++) {
    result.index[v] = s->index[v];
    result.index[v | (1u << s->to)] = s->index[v] | (1u << s->from);
  }
  return result;
}

Type *subst_type(Kernel *k, Type *t, const Sub *s) {
  Type *u;
  if (t->sort == U_SMALL || t->sort == U_LARGE) return t;
  u = type_of(k, t->sort, NULL, NULL);
  u->kind = t->kind;
  u->bytes = t->bytes;
  if (t->sort == LINK) {
    u->link_kind = t->link_kind;
    u->lookup = t->lookup;
    u->leaves = t->leaves;
    if (t->first) u->first = subst_type(k, t->first, s);
    if (t->second) u->second = subst_type(k, t->second, s);
  }
  if (t->left) u->left = subst(k, t->left, s);
  if (t->right) u->right = subst(k, t->right, s);
  if (t->family) {
    Sub extended = lift(k, s);
    u->dependent = t->dependent;
    u->family = subst_type(k, t->family, &extended);
  }
  return u;
}

Cell *subst(Kernel *k, Cell *x, const Sub *s) {
  Cell *y;
  unsigned v;
  if (x->dims != s->from) refuse(k, "K_SCOPE", "wrong source for substitution");
  y = cell(k, subst_type(k, x->type, s), s->to);
  y->link = x->link;
  if (x->line) {
    Sub extended = lift(k, s);
    y->line = subst(k, x->line, &extended);
  }
  for (v = 0; v < (1u << s->to); v++) {
    if (s->index[v] >= (1u << x->dims)) refuse(k, "K_SCOPE", "vertex out of scope");
    y->at[v] = x->at[s->index[v]];
  }
  return y;
}

int convert_type(Kernel *k, Type *a, Type *b) {
  if (a == b) return 1;
  charge(k, 1);
  if (a->sort != b->sort) return 0;
  if (a->sort == FINITE && (a->kind != b->kind || a->bytes != b->bytes)) return 0;
  if (a->sort == LINK) {
    if (a->link_kind != b->link_kind || a->bytes != b->bytes) return 0;
    if (a->link_kind == L_LOOKUP &&
        (a->lookup.kind != b->lookup.kind || a->lookup.rows != b->lookup.rows ||
         a->lookup.bound != b->lookup.bound || a->lookup.route != b->lookup.route)) return 0;
    if (a->first && !convert_type(k, a->first, b->first)) return 0;
    if (a->second && !convert_type(k, a->second, b->second)) return 0;
  }
  if (a->left && !convert(k, a->left, b->left)) return 0;
  if (a->right && !convert(k, a->right, b->right)) return 0;
  return !a->family || convert_type(k, a->family, b->family);
}

int convert(Kernel *k, Cell *a, Cell *b) {
  unsigned v;
  if (a == b) return 1;
  if (a->dims != b->dims || !convert_type(k, a->type, b->type)) return 0;
  charge(k, 1u << a->dims);
  for (v = 0; v < (1u << a->dims); v++) {
    switch (a->type->sort) {
    case U_SMALL:
      if (!same_code(a->at[v].fiber, b->at[v].fiber) ||
          !same_map(across(a, 0, v), across(b, 0, v))) return 0;
      break;
    case EL:
      if (a->at[v].element != b->at[v].element) return 0;
      break;
    case EQUIV:
      if (!same_map(a->at[v].map, b->at[v].map)) return 0;
      break;
    case PATH:
      return convert(k, a->line, b->line);
    case U_LARGE:
      /* U 0 is the only code at the top level. */
      break;
    case FINITE:
      charge(k, a->type->bytes);
      if (memcmp(a->at[v].table, b->at[v].table, a->type->bytes)) return 0;
      break;
    case LINK:
      return link_equal(k, a->type, a->link, b->link);
    case ADDRESS_LAW:
    case LINK_LAW:
    case CASE_LAW:
    case TWIST_LAW:
      return 0;
    }
  }
  return 1;
}

/* The action along every edge is determined by the maps out of vertex 0. */
void check_section(Kernel *k, Cell *x) {
  const Cell *a = x->type->left;
  unsigned v;
  for (v = 0; v < (1u << x->dims); v++) {
    if (x->at[v].element >= size_of(a->at[v].fiber))
      refuse(k, "K_INDEX", "the point lies outside this fibre");
    if (x->at[v].element != across(a, 0, v).at[x->at[0].element])
      refuse(k, "K_SECTION", "the points do not follow the family transport");
  }
}

/* A pointwise inverse exists exactly when each table is a permutation.
   Check that the square with each transport out of vertex 0 commutes. */
void check_equiv(Kernel *k, Cell *e) {
  const Cell *a = e->type->left, *b = e->type->right;
  unsigned i, v;
  for (v = 0; v < (1u << e->dims); v++) {
    Perm p = e->at[v].map;
    unsigned seen = 0, n = size_of(a->at[v].fiber);
    if (n != size_of(b->at[v].fiber)) refuse(k, "K_EQUIV", "the fibres differ in size");
    for (i = 0; i < n; i++) {
      unsigned y = p.at[i];
      if (y >= n || (seen & (1u << y))) refuse(k, "K_EQUIV", "the map is not a bijection");
      seen |= 1u << y;
    }
    if (!same_map(compose(across(b, 0, v), e->at[0].map), compose(p, across(a, 0, v))))
      refuse(k, "K_EQUIV", "the map does not commute with transport");
  }
}

/* Partial systems in the finite universe. */
#include "kernel/internal.h"

typedef struct {
  Cell *base, *code;
  Perm to_base[VERTICES];
  unsigned char defined[VERTICES];
} Glue;

static int on(const Face *f, unsigned u, unsigned v) {
  return (f->row[u] >> v) & 1u;
}

/* Compare transport on the parts where both presentations apply.
   An endpoint comparison alone would identify distinct universe paths. */
static void agree(Kernel *k, Face *face, Cell *a, Cell *b, unsigned offset) {
  unsigned u, v, n = 1u << k->dims;
  charge(k, n * n);
  for (u = 0; u < n; u++) {
    if (!on(face, u, u)) continue;
    if (!same_code(a->at[u].fiber, b->at[u + offset].fiber))
      refuse(k, "K_FACE", "incompatible fibre codes on a face");
    for (v = 0; v < n; v++)
      if (on(face, u, v) && !same_map(across(a, u, v), across(b, u + offset, v + offset)))
        refuse(k, "K_FACE", "incompatible transports along a face");
  }
}

static Glue *start_glue(Kernel *k, Cell *base) {
  unsigned v;
  Glue *g = allocate(k, sizeof *g);
  g->base = base;
  g->code = cell(k, base->type, base->dims);
  for (v = 0; v < (1u << base->dims); v++) {
    g->code->at[v] = base->at[v];
    g->to_base[v] = identity();
  }
  return g;
}

/* At a covered vertex the identification with the base is the given
   equivalence. This determines both mixed edges and the inverse map. */
static void patch(Kernel *k, Glue *g, unsigned v, Fiber code, Perm to_base) {
  if (g->defined[v] && (!same_code(g->code->at[v].fiber, code) ||
                       !same_map(g->to_base[v], to_base)))
    refuse(k, "K_FACE", "incompatible Glue data on an overlap");
  g->defined[v] = 1;
  g->to_base[v] = to_base;
  g->code->at[v].fiber = code;
  g->code->at[v].map = compose(inverse(to_base), g->base->at[v].map);
}

/* ua e = <i> Glue B [i = 0 -> (A,e)]. */
Cell *make_ua(Kernel *k, Cell *e) {
  Sub s = weaken(k, k->dims, k->dims + 1);
  Cell *a = e->type->left, *b = e->type->right;
  Glue *g = start_glue(k, subst(k, b, &s));
  Type *path = type_of(k, PATH, a, b);
  unsigned v;
  for (v = 0; v < (1u << k->dims); v++)
    patch(k, g, v, a->at[v].fiber, e->at[v].map);
  path->family = g->code->type;
  return make_path(k, path, g->code);
}

static Glue *read_glue(Kernel *k, Form f) {
  Glue *g;
  Form p;
  unsigned v;
  if (!is(f, "Glue", 2)) refuse(k, "K_FORM", "supply the Glue presentation");
  g = start_glue(k, expect(k, f.arg[0], U_SMALL));
  for (p = form(k, f.arg[1]); !is(p, "empty", 0); p = form(k, p.arg[3])) {
    Face *phi;
    Cell *a, *e;
    if (!is(p, "patch", 4)) refuse(k, "K_FACE", "expected a Glue patch");
    phi = face(k, p.arg[0]);
    a = expect(k, p.arg[1], U_SMALL);
    e = expect(k, p.arg[2], EQUIV);
    agree(k, phi, a, e->type->left, 0);
    agree(k, phi, g->base, e->type->right, 0);
    for (v = 0; v < (1u << k->dims); v++)
      if (on(phi, v, v)) patch(k, g, v, a->at[v].fiber, e->at[v].map);
    agree(k, phi, a, g->code, 0);
  }
  return g;
}

static Cell *glue_point(Kernel *k, Form f) {
  int intro = is(f, "glue", 2);
  Glue *g = read_glue(k, form(k, f.arg[0]));
  Cell *from = intro ? g->base : g->code, *to = intro ? g->code : g->base;
  Cell *x = check_cell(k, f.arg[1], type_of(k, EL, from, NULL));
  Cell *y = cell(k, type_of(k, EL, to, NULL), k->dims);
  unsigned v;
  for (v = 0; v < (1u << k->dims); v++) {
    Perm e = g->to_base[v];
    if (intro) e = inverse(e);
    y->at[v].element = e.at[x->at[v].element];
  }
  check_section(k, y);
  return y;
}

/* For a point in a discrete fibre there is exactly one possible lift.
   A universe tube also specifies vertical bijections. The frame at each
   top vertex is this bijection after the corresponding bottom frame.
   Extend uncovered universe vertices by identity. */
static Cell *fill(Kernel *k, Form f) {
  unsigned n = 1u << k->dims, v;
  unsigned char covered[VERTICES] = {0};
  Sub zero = section(k, k->dims, 0), result;
  Type *family;
  Cell *bottom, *box;
  Form side;
  extend(k, f.arg[0]);
  family = read_type(k, f.arg[0]->right);
  k->dims--;
  if (family->sort != U_SMALL && family->sort != EL)
    refuse(k, "K_FILL", "fill needs a universe or a family of finite fibres");
  bottom = check_cell(k, f.arg[1], subst_type(k, family, &zero));
  box = cell(k, family, k->dims + 1);
  for (v = 0; v < n; v++) {
    box->at[v] = bottom->at[v];
    box->at[v + n] = bottom->at[v];
    if (family->sort == EL)
      box->at[v + n].element = across(family->left, v, v + n).at[bottom->at[v].element];
  }
  for (side = form(k, f.arg[2]); !is(side, "empty", 0); side = form(k, side.arg[2])) {
    Face *phi;
    Cell *tube;
    if (!is(side, "side", 3)) refuse(k, "K_FACE", "expected a tube and its face");
    phi = face(k, side.arg[0]);
    extend(k, side.arg[1]);
    tube = expect(k, side.arg[1]->right, family->sort);
    k->dims--;
    if (family->sort == U_SMALL) {
      agree(k, phi, bottom, tube, 0);
    } else {
      agree(k, phi, family->left, tube->type->left, 0);
    }
    for (v = 0; v < n; v++) {
      if (!on(phi, v, v)) continue;
      if (family->sort == U_SMALL) {
        Perm vertical = across(tube, v, v + n);
        if (covered[v] && (!same_code(box->at[v + n].fiber, tube->at[v + n].fiber) ||
                           !same_map(across(box, v, v + n), vertical)))
          refuse(k, "K_FACE", "the tubes disagree on an overlap");
        box->at[v + n].fiber = tube->at[v + n].fiber;
        box->at[v + n].map = compose(vertical, bottom->at[v].map);
      } else {
        Cell *a = family->left, *b = tube->type->left;
        if (!same_code(a->at[v + n].fiber, b->at[v + n].fiber) ||
            !same_map(across(a, v, v + n), across(b, v, v + n)) ||
            tube->at[v].element != box->at[v].element ||
            tube->at[v + n].element != box->at[v + n].element)
          refuse(k, "K_FACE", "the tube is incompatible with the family or cap");
      }
      covered[v] = 1;
    }
  }
  if (family->sort == EL) check_section(k, box);
  result = section(k, k->dims, dimension(k, f.arg[3]));
  return subst(k, box, &result);
}

Cell *system_term(Kernel *k, Form f) {
  if (is(f, "Glue", 2)) return read_glue(k, f)->code;
  if (is(f, "glue", 2) || is(f, "unglue", 2)) return glue_point(k, f);
  if (is(f, "fill", 4)) return fill(k, f);
  refuse(k, "K_FORM", "unknown kernel operation or wrong number of operands");
  return NULL;
}

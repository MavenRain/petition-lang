/* Bidirectional judgments for the proof profile. */
#include "kernel/internal.h"

Cell *expect(Kernel *k, const Term *t, Sort sort) {
  Cell *x = infer_cell(k, t);
  if (x->type->sort != sort) {
    k->site = t;
    refuse(k, "K_TYPE", "the term has the wrong kernel sort");
  }
  return x;
}

static Cell *lookup(Kernel *k, const char *name) {
  const Local *local;
  unsigned i;
  Cell *x = NULL;
  for (local = k->locals; local; local = local->prev) {
    if (!strcmp(name, local->name)) {
      x = local->value;
      break;
    }
  }
  if (!x) {
    for (i = 0; i < k->m->def_count; i++) {
      charge(k, 1);
      if (!strcmp(name, k->m->defs[i].name)) {
        x = k->defs[i];
        break;
      }
    }
  }
  if (!x) {
    size_t j;
    for (j = (size_t)(k->decl - k->decls->items); j < k->decls->count; j++)
      if (!strcmp(name, k->decls->items[j].name))
        refuse(k, "REFUSE_REC", "use only earlier checked definitions");
    refuse(k, "K_SCOPE", "unbound kernel variable");
  }
  if (x->type->sort == TWIST_LAW) refuse(k, "K_DIMENSION", "an execution law is not an equality term");
  if (x->type->sort == CASE_LAW)
    refuse(k, "K_TYPE", "a finite list of path checks is not a term");
  if (x->type->sort == LINK_LAW || x->type->sort == ADDRESS_LAW)
    refuse(k, "K_TYPE", "a structural law cannot supply program data");
  if (x->dims != k->dims) {
    Sub s = weaken(k, x->dims, k->dims);
    return subst(k, x, &s);
  }
  return x;
}

static Type *path_type(Kernel *k, Form f) {
  Type *family, *type, *at;
  Sub zero = section(k, k->dims, 0);
  Sub one = section(k, k->dims, UINT32_MAX);
  if (is(f, "PathP", 3)) {
    extend(k, f.arg[0]);
    family = read_type(k, f.arg[0]->right);
    k->dims--;
  } else {
    Sub s = weaken(k, k->dims, k->dims + 1);
    family = subst_type(k, read_type(k, f.arg[0]), &s);
  }
  if (family->sort == U_LARGE) refuse(k, "K_UNIVERSE", "no paths in the upper classifier");
  type = type_of(k, PATH, NULL, NULL);
  type->dependent = is(f, "PathP", 3);
  type->family = family;
  at = subst_type(k, family, &zero);
  type->left = check_cell(k, f.arg[1], at);
  at = subst_type(k, family, &one);
  type->right = check_cell(k, f.arg[2], at);
  return type;
}

Type *read_type(Kernel *k, const Term *t) {
  Form f = form(k, t);
  Cell *a, *b;
  if (is(f, "U", 1)) {
    if (f.arg[0]->kind != TERM_NAT || f.arg[0]->nat > 1)
      refuse(k, "K_UNIVERSE", "the universe level must be 0 or 1");
    return type_of(k, f.arg[0]->nat ? U_LARGE : U_SMALL, NULL, NULL);
  }
  if (is(f, "El", 1))
    return type_of(k, EL, expect(k, f.arg[0], U_SMALL), NULL);
  if (is(f, "Equiv", 2)) {
    a = expect(k, f.arg[0], U_SMALL);
    b = expect(k, f.arg[1], U_SMALL);
    return type_of(k, EQUIV, a, b);
  }
  if (is(f, "Path", 3) || is(f, "PathP", 3)) return path_type(k, f);
  if (link_head(f.name)) return link_type(k, f);
  if (finite_head(f.name)) return finite_type(k, f);
  refuse(k, "K_FORM", "a proof file needs a kernel type at each declaration");
  return NULL;
}

Cell *make_path(Kernel *k, Type *type, Cell *line) {
  Sub zero = section(k, k->dims, 0);
  Sub one = section(k, k->dims, UINT32_MAX);
  Cell *p;
  if (!convert_type(k, line->type, type->family))
    refuse(k, "K_TYPE", "the line is outside the required family");
  if (!convert(k, subst(k, line, &zero), type->left))
    refuse(k, "K_ENDPOINT", "the line at 0 differs from its left endpoint");
  if (!convert(k, subst(k, line, &one), type->right))
    refuse(k, "K_ENDPOINT", "the line at 1 differs from its right endpoint");
  p = cell(k, type, k->dims);
  p->line = line;
  return p;
}

Cell *check_cell(Kernel *k, const Term *t, Type *expected) {
  Form f = form(k, t);
  Cell *x;
  if (expected->sort == PATH && (is(f, "line", 1) || is(f, "refl", 0))) {
    if (f.count) {
      extend(k, f.arg[0]);
      x = check_cell(k, f.arg[0]->right, expected->family);
      k->dims--;
    } else {
      Sub s = weaken(k, k->dims, k->dims + 1);
      x = subst(k, expected->left, &s);
    }
    k->site = t;
    return make_path(k, expected, x);
  }
  x = infer_cell(k, t);
  if (!convert_type(k, x->type, expected)) {
    k->site = t;
    if (x->type->sort == U_LARGE || expected->sort == U_LARGE)
      refuse(k, "K_UNIVERSE", "universe levels are exact");
    refuse(k, "K_TYPE", "the inferred type does not match the declared type or index");
  }
  return x;
}

static Cell *isomorphism(Kernel *k, Form f) {
  Cell *a = expect(k, f.arg[0], U_SMALL);
  Cell *b = expect(k, f.arg[1], U_SMALL);
  Cell *e = cell(k, type_of(k, EQUIV, a, b), k->dims);
  Perm action = identity();
  unsigned i, v;
  if (f.count - 2 != size_of(a->at[0].fiber))
    refuse(k, "K_EQUIV", "supply exactly one image per point");
  for (i = 2; i < f.count; i++) {
    if (f.arg[i]->kind != TERM_NAT || f.arg[i]->nat >= WIDTH)
      refuse(k, "K_EQUIV", "image out of range");
    action.at[i - 2] = (uint8_t)f.arg[i]->nat;
  }
  for (v = 0; v < (1u << k->dims); v++) e->at[v].map = action;
  check_equiv(k, e);
  return e;
}

static Cell *path_equiv(Kernel *k, Cell *p) {
  unsigned v, n = 1u << k->dims;
  Cell *e;
  if (p->type->family->sort != U_SMALL)
    refuse(k, "K_EQUIV", "pathEquiv needs a path in U 0");
  e = cell(k, type_of(k, EQUIV, p->type->left, p->type->right), k->dims);
  for (v = 0; v < n; v++) e->at[v].map = across(p->line, v, v + n);
  check_equiv(k, e);
  return e;
}

static Cell *transport(Kernel *k, Form f) {
  Cell *p = expect(k, f.arg[0], PATH);
  Sub from = section(k, k->dims, dimension(k, f.arg[1]));
  Sub to = section(k, k->dims, dimension(k, f.arg[2]));
  Cell *x = infer_cell(k, f.arg[3]);
  Cell *b, *y;
  unsigned v;
  if (p->type->family->sort != U_SMALL || x->type->sort != EL ||
      !convert(k, x->type->left, subst(k, p->line, &from)))
    refuse(k, "K_TRANSPORT", "expected a universe path and a point in its source fibre");
  b = subst(k, p->line, &to);
  y = cell(k, type_of(k, EL, b, NULL), k->dims);
  for (v = 0; v < (1u << k->dims); v++) {
    Perm action = across(p->line, from.index[v], to.index[v]);
    y->at[v].element = action.at[x->at[v].element];
  }
  check_section(k, y);
  return y;
}

static Cell *truncated(Kernel *k, Cell *a) {
  unsigned v;
  Cell *b = cell(k, a->type, k->dims);
  for (v = 0; v < (1u << k->dims); v++) {
    Fiber f = a->at[v].fiber;
    if (f.trunc == WIDTH) refuse(k, "K_BOUND", "too many local truncations");
    f.trunc++;
    b->at[v].fiber = f;
  }
  return b;
}

/* A map out of a squash must be defined on every possible witness.
   Check the whole result, including its index, for independence. */
static Cell *eliminate(Kernel *k, Form f) {
  unsigned start = f.count - 3;
  Cell *a = start ? expect(k, f.arg[0], U_SMALL) : NULL;
  Cell *b = expect(k, f.arg[start], U_SMALL);
  const Term *fn = f.arg[start + 1];
  Cell *q = expect(k, f.arg[start + 2], EL);
  Cell *result = NULL;
  unsigned v, i;
  /* Truncation forgets the transport on witnesses. The short form
     specifies a constant source. A varying source must be explicit. */
  if (!a) {
    Fiber source = q->type->left->at[0].fiber;
    if (!source.trunc) refuse(k, "K_TRUNC", "expected a local truncation");
    source.trunc--;
    a = cell(k, type_of(k, U_SMALL, NULL, NULL), k->dims);
    for (v = 0; v < (1u << k->dims); v++) a->at[v].fiber = source;
  }
  if (!convert(k, truncated(k, a), q->type->left))
    refuse(k, "K_TRUNC", "supply the exact family whose truncation contains this point");
  binder(k, fn);
  for (v = 0; v < (1u << k->dims); v++) {
    if (is(f, "recTrunc", f.count) && size_of(b->at[v].fiber) > 1)
      refuse(k, "K_TRUNC", "recTrunc needs a proposition as its target");
    if (!size_of(a->at[v].fiber) || size_of(a->at[v].fiber) != size_of(a->at[0].fiber))
      refuse(k, "K_TRUNC", "no uniform finite presentation of the source");
  }
  for (i = 0; i < size_of(a->at[0].fiber); i++) {
    Cell *x = cell(k, type_of(k, EL, a, NULL), k->dims);
    Local local = {fn->name, x, k->locals};
    Cell *value;
    for (v = 0; v < (1u << k->dims); v++)
      x->at[v].element = across(a, 0, v).at[i];
    check_section(k, x);
    k->locals = &local;
    value = check_cell(k, fn->right, type_of(k, EL, b, NULL));
    k->locals = local.prev;
    if (result && !convert(k, result, value))
      refuse(k, "K_ERASE", "different witnesses give different observations");
    result = value;
  }
  return result;
}

Cell *infer_cell(Kernel *k, const Term *t) {
  Form f = form(k, t);
  unsigned v, n = 1u << k->dims;
  Cell *x, *a;
  if (!f.count && strcmp(f.name, "SELECT")) return lookup(k, f.name);
  if (is(f, "U", 1)) {
    if (f.arg[0]->kind != TERM_NAT || f.arg[0]->nat)
      refuse(k, "K_UNIVERSE", "the upper universe has no type in this fragment");
    return cell(k, type_of(k, U_LARGE, NULL, NULL), k->dims);
  }
  if (is(f, "fiber", 2)) {
    Fiber code;
    code.label = (uint16_t)literal(k, f.arg[0], UINT16_MAX);
    code.size = (uint8_t)literal(k, f.arg[1], WIDTH);
    code.trunc = 0;
    x = cell(k, type_of(k, U_SMALL, NULL, NULL), k->dims);
    for (v = 0; v < n; v++) x->at[v].fiber = code;
    return x;
  }
  if (is(f, "point", 2)) {
    unsigned i;
    a = expect(k, f.arg[0], U_SMALL);
    i = literal(k, f.arg[1], UINT8_MAX);
    x = cell(k, type_of(k, EL, a, NULL), k->dims);
    for (v = 0; v < n; v++) {
      if (a->at[v].fiber.trunc) refuse(k, "K_TRUNC", "use squash to introduce a truncated point");
      x->at[v].element = (uint8_t)i;
    }
    check_section(k, x);
    return x;
  }
  if (f.count >= 2 && !strcmp(f.name, "iso")) return isomorphism(k, f);
  if (is(f, "ua", 1)) return make_ua(k, expect(k, f.arg[0], EQUIV));
  if (is(f, "pathEquiv", 1)) return path_equiv(k, expect(k, f.arg[0], PATH));
  if (is(f, "at", 2)) {
    Cell *p = expect(k, f.arg[0], PATH);
    Sub s = section(k, k->dims, dimension(k, f.arg[1]));
    return subst(k, p->line, &s);
  }
  if (is(f, "coe", 4)) return transport(k, f);
  if (is(f, "Trunc", 1)) return truncated(k, expect(k, f.arg[0], U_SMALL));
  if (is(f, "squash", 1)) {
    x = expect(k, f.arg[0], EL);
    a = truncated(k, x->type->left);
    x = cell(k, type_of(k, EL, a, NULL), k->dims);
    check_section(k, x);
    return x;
  }
  if (is(f, "recTrunc", 3) || is(f, "erase", 3) ||
      is(f, "recTrunc", 4) || is(f, "erase", 4)) return eliminate(k, f);
  x = lookup_term(k, f);
  if (x) return x;
  x = link_term(k, f);
  if (x) return x;
  x = finite_term(k, f);
  return x ? x : system_term(k, f);
}

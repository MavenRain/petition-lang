/* Equality dimensions are polynomials in a free bounded distributive
   lattice. A bit at vertex v is the value under that Boolean assignment. */
#include "kernel/internal.h"

Form form(Kernel *k, const Term *t) {
  Form f = {0};
  const Term *head = t;
  unsigned i;
  k->site = t;
  charge(k, 1);
  while (head->kind == TERM_APP) {
    if (f.count == ARGS) refuse(k, "K_ARITY", "too many operands");
    f.count++;
    head = head->left;
  }
  if (head->kind != TERM_VAR) refuse(k, "K_FORM", "expected a kernel name");
  f.name = head->name;
  for (i = f.count; i; i--, t = t->left) f.arg[i - 1] = t->right;
  return f;
}

int is(Form f, const char *name, unsigned arity) {
  return f.count == arity && strcmp(name, f.name) == 0;
}

unsigned literal(Kernel *k, const Term *t, unsigned max) {
  k->site = t;
  if (t->kind != TERM_NAT || t->nat > max) refuse(k, "K_BOUND", "expected a bounded literal");
  return (unsigned)t->nat;
}

void binder(Kernel *k, const Term *t) {
  k->site = t;
  if (t->kind != TERM_LAM || t->left) refuse(k, "K_BINDER", "expected one unannotated binder");
  fresh_binder(k, t);
}

void fresh_binder(Kernel *k, const Term *t) {
  const Local *b;
  unsigned i;
  k->site = t;
  if (!t->name) refuse(k, "K_BINDER", "supply a named parameter");
  if (kernel_reserved(t->name)) refuse(k, "K_SCOPE", "a binder cannot hide a kernel name");
  for (i = 0; i < k->dims; i++)
    if (!strcmp(t->name, k->dim[i])) refuse(k, "K_SCOPE", "a dimension already has this name");
  for (b = k->locals; b; b = b->prev)
    if (!strcmp(t->name, b->name)) refuse(k, "K_SCOPE", "a local already has this name");
  for (i = 0; i < k->m->def_count; i++)
    if (!strcmp(t->name, k->m->defs[i].name)) refuse(k, "K_SCOPE", "the binder hides a definition");
}

void extend(Kernel *k, const Term *t) {
  binder(k, t);
  if (k->dims == DIMENSIONS) refuse(k, "K_BOUND", "too many equality dimensions");
  k->dim[k->dims++] = t->name;
}

uint32_t dimension(Kernel *k, const Term *t) {
  unsigned i, v;
  uint32_t bits = 0;
  Form f;
  k->site = t;
  if (t->kind == TERM_NAT) return literal(k, t, 1) ? UINT32_MAX : 0;
  f = form(k, t);
  if (is(f, "meet", 2) || is(f, "join", 2)) {
    uint32_t a = dimension(k, f.arg[0]);
    uint32_t b = dimension(k, f.arg[1]);
    return is(f, "meet", 2) ? a & b : a | b;
  }
  if (f.count || is(f, "origin", 0) || is(f, "target", 0))
    refuse(k, "K_DIMENSION", "only 0, 1, equality names, meet and join are allowed here");
  for (i = 0; i < k->dims; i++) {
    if (strcmp(f.name, k->dim[i])) continue;
    for (v = 0; v < (1u << k->dims); v++)
      if ((v >> i) & 1u) bits |= UINT32_C(1) << v;
    return bits;
  }
  refuse(k, "K_SCOPE", "unbound equality dimension");
  return 0;
}

/* row[u] bit v is set if the face contains the whole subcube spanned
   by u and v. In particular a pair of endpoints does not cover an edge. */
Face *face(Kernel *k, const Term *t) {
  Form f = form(k, t);
  Face *result = allocate(k, sizeof *result);
  unsigned u, v, n = 1u << k->dims;
  charge(k, n * n);
  if (is(f, "andF", 2) || is(f, "orF", 2)) {
    Face *a = face(k, f.arg[0]);
    Face *b = face(k, f.arg[1]);
    for (u = 0; u < n; u++)
      result->row[u] = is(f, "andF", 2) ? (a->row[u] & b->row[u]) : (a->row[u] | b->row[u]);
  } else if (is(f, "all", 0)) {
    for (u = 0; u < n; u++) result->row[u] = UINT32_MAX;
  } else if (is(f, "is0", 1) || is(f, "is1", 1)) {
    uint32_t bits = dimension(k, f.arg[0]);
    for (u = 0; u < n; u++) {
      for (v = 0; v < n; v++) {
        int holds = is(f, "is0", 1) ? !((bits >> (u | v)) & 1u) : (int)((bits >> (u & v)) & 1u);
        if (holds) result->row[u] |= UINT32_C(1) << v;
      }
    }
  } else if (!is(f, "voidF", 0)) {
    refuse(k, "K_FACE", "expected an equality face");
  }
  return result;
}

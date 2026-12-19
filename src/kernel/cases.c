/* On and Together are syntax for a bounded family of Path checks.
   They do not form function or product values in the program context. */
#include "kernel/finite.h"

#define INPUTS 4u

typedef struct {
  Local left, right;
  unsigned count;
  Cell **values;
} Input;

typedef struct {
  Input items[INPUTS];
  unsigned count, size;
  CasePart *result;
} Cases;

int kernel_case_law(const Term *t) {
  const Term *h;
  if (!t || t->kind != TERM_APP || t->left->kind != TERM_APP ||
      t->left->left->kind != TERM_APP) return 0;
  h = t->left->left->left;
  if (h->kind != TERM_VAR || strcmp(h->name, "Path")) return 0;
  h = t->left->left->right;
  while (h->kind == TERM_APP) h = h->left;
  return h->kind == TERM_VAR && (!strcmp(h->name, "On") || !strcmp(h->name, "Together"));
}

/* Enumerate elements, classes or all functions with the indicated shape.
   The radix is the cardinality of the target for one table entry. */
static unsigned cardinality(Kernel *k, Type *t, unsigned *radix) {
  if (t->sort == EL) {
    Fiber f = t->left->at[0].fiber;
    if (!f.trunc && f.size) return f.size;
  }
  if (t->sort == FINITE) {
    switch (t->kind) {
    case MEMBER:
      *radix = t->left->type->left->at[0].fiber.size;
      return *radix;
    case CELL_Q: case DUAL_Q:
      *radix = CLASSES;
      return CLASSES;
    case ARROW:
      *radix = 2;
      return 4;
    case STEP:
      *radix = CLASSES;
      return 16;
    case PROBE:
      *radix = 2;
      return 16;
    case LIFT:
      *radix = CLASSES;
      return 256;
    case VIEW: case MONOID: case ACTION:
      break;
    }
  }
  refuse(k, "K_BOUND", "use a nonempty finite law domain with a known enumeration");
  return 0;
}

static void enumerate(Kernel *k, Input *slot, Type *t, unsigned radix) {
  unsigned i, j;
  slot->values = allocate(k, slot->count * sizeof *slot->values);
  for (i = 0; i < slot->count; i++) {
    Cell *x;
    if (t->sort == EL) {
      x = cell(k, t, 0);
      x->at[0].element = (uint8_t)i;
    } else {
      unsigned digits = i;
      x = new_table(k, t);
      for (j = 0; j < t->bytes; j++) {
        x->at[0].table[j] = (uint8_t)(digits % radix);
        digits /= radix;
      }
    }
    slot->values[i] = x;
  }
}

static CasePart *result(Kernel *k, const Term *type, const Term *a, const Term *b) {
  Form t = form(k, type);
  CasePart *r = allocate(k, sizeof *r);
  if (is(t, "Together", 2)) {
    Form left = form(k, a);
    Form right = form(k, b);
    if (!is(left, "together", 2) || !is(right, "together", 2))
      refuse(k, "K_FORM", "pair both observations on each side of the law");
    r->first = result(k, t.arg[0], left.arg[0], right.arg[0]);
    r->second = result(k, t.arg[1], left.arg[1], right.arg[1]);
  } else {
    r->type = read_type(k, type);
    if (r->type->sort != EL && r->type->sort != FINITE)
      refuse(k, "K_FORM", "use an exact finite result in a case law");
    r->a = a;
    r->b = b;
  }
  return r;
}

static void input_binder(Kernel *k, Local *local, Local *prev, const Term *fn) {
  k->locals = prev;
  binder(k, fn);
  local->name = fn->name;
  local->prev = prev;
  k->locals = NULL;
}

static void prepare_cases(Kernel *k, Cases *p, Form path) {
  const Term *domain = path.arg[0], *a = path.arg[1], *b = path.arg[2];
  Form t = form(k, domain);
  p->size = 1;
  while (is(t, "On", 2)) {
    Type *type;
    Input *slot;
    unsigned radix = 0;
    if (p->count == INPUTS) refuse(k, "K_BOUND", "at most four finite law inputs");
    slot = &p->items[p->count];
    type = read_type(k, t.arg[0]);
    k->site = t.arg[0];
    slot->count = cardinality(k, type, &radix);
    if (!slot->count || p->size > CASE_LIMIT / slot->count)
      refuse(k, "K_BOUND", "at most 4096 assignments per finite law");
    p->size *= slot->count;
    input_binder(k, &slot->left, p->count ? &slot[-1].left : NULL, a);
    input_binder(k, &slot->right, p->count ? &slot[-1].right : NULL, b);
    enumerate(k, slot, type, radix);
    p->count++;
    a = a->right;
    b = b->right;
    domain = t.arg[1];
    t = form(k, domain);
  }
  p->result = result(k, domain, a, b);
}

static void compare(Kernel *k, const CasePart *r, const Input *env, unsigned ordinal) {
  Cell *x, *y;
  charge(k, 1);
  if (!r->type) {
    compare(k, r->first, env, ordinal);
    compare(k, r->second, env, ordinal);
    return;
  }
  k->locals = env ? &env->left : NULL;
  x = check_cell(k, r->a, r->type);
  k->locals = env ? &env->right : NULL;
  y = check_cell(k, r->b, r->type);
  k->locals = NULL;
  if (!convert(k, x, y)) {
    char why[96];
    snprintf(why, sizeof why, "the finite path endpoints differ at assignment %u", ordinal);
    k->site = r->b;
    refuse(k, "K_LAW", why);
  }
}

Cell *case_law(Kernel *k, const Decl *d) {
  Form path = form(k, d->type);
  Cases p = {0};
  unsigned i, j;
  Cell *proof;
  if (!is(path, "Path", 3) || !is(form(k, d->body), "refl", 0))
    refuse(k, "K_FORM", "a finite path comparison requires refl");
  prepare_cases(k, &p, path);
  for (i = 0; i < p.size; i++) {
    unsigned digits = i;
    for (j = 0; j < p.count; j++) {
      Input *s = &p.items[j];
      s->left.value = s->right.value = s->values[digits % s->count];
      digits /= s->count;
    }
    compare(k, p.result, p.count ? &p.items[p.count-1] : NULL, i);
  }
  proof = cell(k, type_of(k, CASE_LAW, NULL, NULL), 0);
  proof->cases = p.size;
  proof->type->shape = p.result;
  for (j = p.count; j; j--) {
    CasePart *input = allocate(k, sizeof *input);
    input->type = p.items[j-1].values[0]->type;
    input->first = proof->type->shape;
    proof->type->shape = input;
  }
  return proof;
}

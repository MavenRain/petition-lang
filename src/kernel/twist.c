/* Execution names have two independent coordinates. No equality variable
   or face appears in this judgment. */
#include "kernel/internal.h"

typedef struct { unsigned p, n; } Twist;
typedef struct Execution Execution;
struct Execution {
  const char *name;
  Twist value;
  const Execution *prev;
};

static Twist twisted(Kernel *k, const Execution *env, const Term *t) {
  Form f = form(k, t);
  Twist x = {0, 1}, y;
  const Execution *e;
  if (is(f, "origin", 0)) return x;
  if (is(f, "target", 0)) {
    x.p = 1;
    x.n = 0;
    return x;
  }
  if (is(f, "rev", 1)) {
    y = twisted(k, env, f.arg[0]);
    x.p = y.n;
    x.n = y.p;
    return x;
  }
  if (is(f, "tmeet", 2) || is(f, "tjoin", 2)) {
    int meet = is(f, "tmeet", 2);
    x = twisted(k, env, f.arg[0]);
    y = twisted(k, env, f.arg[1]);
    x.p = meet ? (x.p & y.p) : (x.p | y.p);
    x.n = meet ? (x.n | y.n) : (x.n & y.n);
    return x;
  }
  if (is(f, "tsub", 2)) {
    Execution next;
    binder(k, f.arg[0]);
    next.name = f.arg[0]->name;
    next.value = twisted(k, env, f.arg[1]);
    next.prev = env;
    y = twisted(k, &next, f.arg[0]->right);
    return y;
  }
  for (e = env; e; e = e->prev)
    if (is(f, e->name, 0)) return e->value;
  refuse(k, "K_TWIST", "expected an execution dimension in scope");
  return x;
}

static int equal_at(Kernel *k, const Execution *left, const Execution *right,
                    const Term *a, const Term *b, unsigned depth) {
  if (a->kind == TERM_LAM || b->kind == TERM_LAM) {
    unsigned i;
    k->site = a->kind == TERM_LAM ? a : b;
    if (depth == 4) refuse(k, "K_BOUND", "at most four execution dimensions");
    binder(k, a);
    binder(k, b);
    for (i = 0; i < 4; i++) {
      Twist coordinate = {i & 1u, i >> 1};
      Execution l = {a->name, coordinate, left}, r = {b->name, coordinate, right};
      if (!equal_at(k, &l, &r, a->right, b->right, depth + 1)) return 0;
    }
    return 1;
  } else {
    Form f = form(k, a);
    Form g = form(k, b);
    Twist x, y;
    /* Substitution may have a pair of observations as its body.
       Extend only the execution environment of the indicated side. */
    if (is(f, "tsub", 2) || is(g, "tsub", 2)) {
      int on_left = is(f, "tsub", 2);
      Form sub = on_left ? f : g;
      Execution next;
      binder(k, sub.arg[0]);
      next.name = sub.arg[0]->name;
      next.prev = on_left ? left : right;
      next.value = twisted(k, next.prev, sub.arg[1]);
      if (on_left) return equal_at(k, &next, right, sub.arg[0]->right, b, depth);
      return equal_at(k, left, &next, a, sub.arg[0]->right, depth);
    }
    if (is(f, "observe", 2) && is(g, "observe", 2))
      return equal_at(k, left, right, f.arg[0], g.arg[0], depth)
          && equal_at(k, left, right, f.arg[1], g.arg[1], depth);
    x = twisted(k, left, a);
    y = twisted(k, right, b);
    return x.p == y.p && x.n == y.n;
  }
}

Cell *twist_law(Kernel *k, const Decl *d) {
  Form f = form(k, d->type);
  if (!is(f, "TwistLaw", 2) || !is(form(k, d->body), "refl", 0))
    refuse(k, "K_TWIST", "expected a TwistLaw with two observations and refl");
  if (!equal_at(k, NULL, NULL, f.arg[0], f.arg[1], 0))
    refuse(k, "K_TWIST", "execution coordinates differ for some assignment");
  return cell(k, type_of(k, TWIST_LAW, NULL, NULL), 0);
}

/* Checked multiplication and two actions on observation pairs. */
#include "kernel/finite.h"

/* A monoid row stores the unit, the square product table and the twist. */
static Cell *monoid(Kernel *k, Form f) {
  Cell *g = expect(k, f.arg[0], U_SMALL);
  Cell *out = diagram(k, MONOID, g, NULL);
  unsigned i, j, h, n = g->at[0].fiber.size;
  uint8_t *data = out->at[0].table, *p = data + 1, *star = p + n*n;
  unsigned e = position(k, f.arg[1], n);
  Form product = rows(k, f.arg[2], n);
  data[0] = (uint8_t)e;
  for (i = 0; i < n; i++) read_row(k, product.arg[i], n, n, p + n*i);
  read_row(k, f.arg[3], n, n, star);
  charge(k, 1 + n * (2 + n * (1 + n)));
  for (i = 0; i < n; i++) {
    k->site = f.arg[1];
    if (p[e*n+i] != i || p[i*n+e] != i)
      refuse(k, "K_MONOID", "the unit must act on both sides");
    k->site = product.arg[i];
    for (j = 0; j < n; j++)
      for (h = 0; h < n; h++)
        if (p[p[i*n+j]*n+h] != p[i*n+p[j*n+h]])
          refuse(k, "K_MONOID", "the product is not associative");
  }
  k->site = f.arg[3];
  if (star[e] != e) refuse(k, "K_TWIST", "the twist must fix the unit");
  for (i = 0; i < n; i++) {
    if (star[star[i]] != i) refuse(k, "K_TWIST", "the twist must be involutive");
    for (j = 0; j < n; j++)
      if (star[p[i*n+j]] != p[star[j]*n+star[i]])
        refuse(k, "K_TWIST", "the twist must reverse product order");
  }
  for (i = 1; i < (1u << k->dims); i++)
    memcpy(out->at[i].table, data, out->type->bytes);
  return out;
}

static Cell *member(Kernel *k, Form f) {
  int literal_member = is(f, "member", 2), product = is(f, "times", 2);
  int use_member = product || is(f, "twist", 1);
  Cell *a = require_kind(k, f.arg[0], use_member ? MEMBER : MONOID);
  Cell *m = use_member ? a->type->left : a;
  Cell *out = diagram(k, MEMBER, m, NULL);
  unsigned v, n = m->type->left->at[0].fiber.size;
  unsigned at = literal_member ? position(k, f.arg[1], n) : 0;
  Cell *b = product ? check_cell(k, f.arg[1], a->type) : NULL;
  for (v = 0; v < (1u << k->dims); v++) {
    const uint8_t *data = m->at[v].table;
    uint8_t x = a->at[v].table[0];
    out->at[v].table[0] = literal_member ? (uint8_t)at : !use_member ? data[0] :
                          product ? data[1 + n*x + b->at[v].table[0]] : data[1 + n*n + x];
  }
  return out;
}

static void action_laws(Kernel *k, const uint8_t *m, unsigned n, const uint8_t *data,
                        Form left, Form right) {
  unsigned i, j, e = m[0];
  const uint8_t *p = m + 1, *star = p + n*n;
  const uint8_t *l = data, *r = data + n*CLASSES;
  uint8_t q;
  charge(k, CLASSES * (2 + n * (2 + 2*n)));
  for (q = 0; q < CLASSES; q++) {
    if (l[e*CLASSES+q] != q || r[e*CLASSES+q] != q) {
      k->site = l[e*CLASSES+q] != q ? left.arg[e] : right.arg[e];
      refuse(k, "K_ACTION", "the unit must preserve each class");
    }
    for (i = 0; i < n; i++) {
      for (j = 0; j < n; j++) {
        unsigned t = p[i*n+j]*CLASSES + q;
        k->site = left.arg[i];
        if (l[t] != l[i*CLASSES+l[j*CLASSES+q]])
          refuse(k, "K_ACTION", "left action does not compose");
        k->site = right.arg[j];
        if (r[t] != r[j*CLASSES+r[i*CLASSES+q]])
          refuse(k, "K_ACTION", "right action does not compose");
      }
    }
  }
  /* J(L_m q) = R_(m*) (J q) and the converse. Each equality compares
     the forward and reverse components, including the off-diagonal cells. */
  for (q = 0; q < CLASSES; q++) {
    for (i = 0; i < n; i++) {
      k->site = right.arg[star[i]];
      if (turn(l[i*CLASSES+q]) != r[star[i]*CLASSES+turn(q)] ||
          turn(r[i*CLASSES+q]) != l[star[i]*CLASSES+turn(q)])
        refuse(k, "K_EXCHANGE", "the twist must exchange the two observations");
    }
  }
}

static Cell *action(Kernel *k, Form f) {
  Cell *m = require_kind(k, f.arg[0], MONOID);
  Cell *view = require_kind(k, f.arg[1], VIEW);
  Cell *out = diagram(k, ACTION, m, view);
  unsigned i, v, n = m->type->left->at[0].fiber.size;
  Form left = rows(k, f.arg[2], n);
  Form right = rows(k, f.arg[3], n);
  for (v = 0; v < (1u << k->dims); v++) {
    const uint8_t *table = view->at[v].table;
    uint8_t *data = out->at[v].table;
    for (i = 0; i < n; i++) {
      descend_row(k, left.arg[i], table, table, data + i*CLASSES);
      descend_row(k, right.arg[i], table, table, data + (n+i)*CLASSES);
    }
    action_laws(k, m->at[v].table, n, data, left, right);
  }
  return out;
}

static Cell *act(Kernel *k, Form f) {
  Cell *motion = require_kind(k, f.arg[0], ACTION);
  Cell *element = require_kind(k, f.arg[1], MEMBER);
  Cell *x = require_class(k, f.arg[2]);
  Cell *out;
  unsigned v, base = is(f, "advance", 3) ? 0 : motion->type->bytes / 2;
  require_index(k, f.arg[1], element->type->left, motion->type->left);
  require_index(k, f.arg[2], x->type->left, motion->type->right);
  out = new_table(k, x->type);
  for (v = 0; v < (1u << k->dims); v++) {
    unsigned offset = base + element->at[v].table[0]*CLASSES + x->at[v].table[0];
    out->at[v].table[0] = motion->at[v].table[offset];
  }
  return out;
}

Cell *action_operation(Kernel *k, Form f) {
  if (is(f, "monoidOf", 4)) return monoid(k, f);
  if (is(f, "member", 2) || is(f, "unitOf", 1) || is(f, "twist", 1) || is(f, "times", 2))
    return member(k, f);
  if (is(f, "actionOf", 4)) return action(k, f);
  if (is(f, "advance", 3) || is(f, "retreat", 3)) return act(k, f);
  return NULL;
}

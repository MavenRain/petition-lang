/* Reader cells and the product comonad, at two-point indices. */
#include "kernel/finite.h"

uint8_t observation_pair(unsigned front, unsigned rear) {
  return (uint8_t)(2 * front + rear);
}

uint8_t turn(uint8_t q) {
  return observation_pair(q & 1, q >> 1);
}

static uint8_t unit_value(unsigned a) {
  return observation_pair(a, a);
}

static uint8_t bind_value(uint8_t q, const uint8_t *f) {
  return observation_pair(f[q >> 1] >> 1, f[q & 1] & 1);
}

static void pure_step(const uint8_t *f, uint8_t *out) {
  out[0] = unit_value(f[0]);
  out[1] = unit_value(f[1]);
}

static uint8_t map_value(uint8_t q, const uint8_t *f) {
  uint8_t lifted[2];
  pure_step(f, lifted);
  return bind_value(q, lifted);
}

/* D A carries a point and the direction s, coded as (a, a xor s).
   Keep s when the observer changes the point. */
static uint8_t direction(uint8_t d) {
  return (uint8_t)((d >> 1) ^ (d & 1));
}

static uint8_t context(unsigned a, unsigned s) {
  return observation_pair(a, a ^ s);
}

static uint8_t extend_value(uint8_t d, const uint8_t *g) {
  return context(g[d], direction(d));
}

static uint8_t dual_map(uint8_t d, const uint8_t *f) {
  uint8_t g[CLASSES];
  unsigned i;
  for (i = 0; i < CLASSES; i++) g[i] = f[i >> 1];
  return extend_value(d, g);
}

static void as_probe(const uint8_t *f, uint8_t *out) {
  uint8_t i;
  for (i = 0; i < CLASSES; i++) {
    uint8_t q = f[i >> 1];
    out[i] = direction(i) ? q & 1 : q >> 1;
  }
}

static void as_step(const uint8_t *g, uint8_t *out) {
  unsigned i;
  for (i = 0; i < 2; i++)
    out[i] = observation_pair(g[context(i, 0)], g[context(i, 1)]);
}

static void then_step(const uint8_t *f, const uint8_t *g, uint8_t *out) {
  unsigned i;
  for (i = 0; i < 2; i++) out[i] = bind_value(f[i], g);
}

static void then_probe(const uint8_t *f, const uint8_t *g, uint8_t *out) {
  uint8_t i;
  for (i = 0; i < CLASSES; i++) out[i] = g[extend_value(i, f)];
}

/* Check the algebra on the common four-class carrier before use. The
   labels and order of the input rows do not enter these operations.
   Each operation takes a class value, not a raw position, so two
   positions in one class always give the same result. */
static void laws(Kernel *k) {
  const uint8_t id[2] = {0, 1};
  uint8_t unit[2], counit[4], f[16][2], g[16][4];
  uint8_t i, j, q;
  pure_step(id, unit);
  as_probe(unit, counit);
  charge(k, 16 + CLASSES + 16 * 16 * (1 + CLASSES) + 4 * 4 * CLASSES);
  for (i = 0; i < 16; i++) {
    uint8_t back[2];
    f[i][0] = i & 3;
    f[i][1] = i >> 2;
    as_probe(f[i], g[i]);
    as_step(g[i], back);
    if (memcmp(f[i], back, 2) ||
        bind_value(unit[0], f[i]) != f[i][0] || bind_value(unit[1], f[i]) != f[i][1])
      refuse(k, "K_LAW", "the unit or the arrow correspondence failed");
  }
  for (q = 0; q < CLASSES; q++)
    if (bind_value(q, unit) != q || extend_value(q, counit) != q ||
        counit[q] != q >> 1 || map_value(q, id) != q || dual_map(q, id) != q)
      refuse(k, "K_LAW", "unit, counit or map identity failed");
  for (i = 0; i < 16; i++) {
    for (j = 0; j < 16; j++) {
      uint8_t h[2], dual[4], mate[4];
      then_step(f[i], f[j], h);
      then_probe(g[i], g[j], dual);
      as_probe(h, mate);
      if (memcmp(mate, dual, CLASSES))
        refuse(k, "K_LAW", "the arrow correspondence changed composition");
      for (q = 0; q < CLASSES; q++) {
        uint8_t d = extend_value(q, g[i]);
        if (bind_value(bind_value(q, f[i]), f[j]) != bind_value(q, h) ||
            counit[d] != g[i][q] || extend_value(d, g[j]) != extend_value(q, dual))
          refuse(k, "K_LAW", "bind or coextension failed its laws");
      }
    }
  }
  for (i = 0; i < 4; i++) {
    for (j = 0; j < 4; j++) {
      uint8_t a[2] = {i & 1, i >> 1}, b[2] = {j & 1, j >> 1};
      uint8_t c[2] = {b[a[0]], b[a[1]]};
      for (q = 0; q < CLASSES; q++)
        if (map_value(map_value(q, a), b) != map_value(q, c) ||
            dual_map(dual_map(q, a), b) != dual_map(q, c))
          refuse(k, "K_LAW", "map composition failed");
    }
  }
}

/* The only bit extension used by the bounded link layouts. Check
   the same two-position classes, both decodings and the S4 laws. */
void word_basis(Kernel *k) {
  unsigned i;
  if (k->words_checked) return;
  charge(k, POSITIONS);
  for (i = 0; i < POSITIONS; i++) {
    unsigned a = i >> 2, b = (i >> 1) & 1;
    uint8_t q = observation_pair(a, b), d = context(a, b);
    if (q != i / 2 || (d >> 1) != a || direction(d) != b ||
        context(q >> 1, direction(q)) != q || turn(turn(q)) != q)
      refuse(k, "K_LAW", "the binary word presentation failed");
  }
  laws(k);
  k->words_checked = 1;
}

static Cell *views(Kernel *k, Form f) {
  Cell *a = expect(k, f.arg[0], U_SMALL);
  Cell *x = diagram(k, VIEW, a, NULL);
  uint8_t front[POSITIONS], rear[POSITIONS];
  unsigned i, v, seen[CLASSES] = {0};
  read_row(k, f.arg[1], POSITIONS, 2, front);
  read_row(k, f.arg[2], POSITIONS, 2, rear);
  k->site = f.arg[2];
  for (i = 0; i < POSITIONS; i++) {
    uint8_t q = observation_pair(front[i], rear[i]);
    x->at[0].table[i] = q;
    seen[q]++;
  }
  for (i = 0; i < CLASSES; i++)
    if (seen[i] != 2) refuse(k, "K_VIEW", "each observation pair must occur twice");
  laws(k);
  for (v = 1; v < (1u << k->dims); v++)
    memcpy(x->at[v].table, x->at[0].table, POSITIONS);
  return x;
}

static Cell *introduce(Kernel *k, Form f) {
  Cell *view = require_kind(k, f.arg[0], VIEW);
  Cell *a = view->type->left, *front = NULL, *rear = NULL;
  FiniteKind kind = is(f, "dualOf", 2) || is(f, "dualPair", 3) ? DUAL_Q : CELL_Q;
  Cell *out = diagram(k, kind, view, NULL);
  unsigned i = 0, v;
  if (f.count == 3 || is(f, "cellUnit", 2)) {
    Type *el = type_of(k, EL, a, NULL);
    front = check_cell(k, f.arg[1], el);
    rear = f.count == 3 ? check_cell(k, f.arg[2], el) : front;
  } else {
    i = position(k, f.arg[1], POSITIONS);
  }
  for (v = 0; v < (1u << k->dims); v++)
    out->at[v].table[0] = front ? observation_pair(front->at[v].element, rear->at[v].element)
                               : view->at[v].table[i];
  return out;
}

static Cell *observe_class(Kernel *k, Form f) {
  Cell *q = is(f, "counit", 1) ? require_kind(k, f.arg[0], DUAL_Q) : require_class(k, f.arg[0]);
  Cell *a = q->type->left->type->left;
  int flip = is(f, "turnCell", 1), rear = is(f, "rearOf", 1);
  Cell *out = flip ? new_table(k, q->type) : cell(k, type_of(k, EL, a, NULL), k->dims);
  unsigned v;
  for (v = 0; v < (1u << k->dims); v++) {
    uint8_t x = q->at[v].table[0];
    if (flip) out->at[v].table[0] = turn(x);
    else out->at[v].element = rear ? x & 1 : x >> 1;
  }
  return out;
}

static Cell *function_table(Kernel *k, Form f, FiniteKind kind) {
  int on_class = kind == LIFT || kind == PROBE;
  int to_class = kind == LIFT || kind == STEP;
  Cell *a = on_class ? require_kind(k, f.arg[0], VIEW) : expect(k, f.arg[0], U_SMALL);
  Cell *b = to_class ? require_kind(k, f.arg[1], VIEW) : expect(k, f.arg[1], U_SMALL);
  Cell *out = diagram(k, kind, a, b);
  unsigned v;
  for (v = 0; v < (1u << k->dims); v++) {
    uint8_t *dst = out->at[v].table;
    const uint8_t *target = to_class ? b->at[v].table : NULL;
    if (on_class) {
      descend_row(k, f.arg[2], a->at[v].table, target, dst);
    } else {
      read_row(k, f.arg[2], 2, target ? POSITIONS : 2, dst);
      if (target) {
        dst[0] = target[dst[0]];
        dst[1] = target[dst[1]];
      }
    }
  }
  return out;
}

static Cell *apply(Kernel *k, Form f, FiniteKind kind) {
  Cell *fn = require_kind(k, f.arg[0], kind);
  Cell *a = fn->type->left, *b = fn->type->right;
  Cell *x, *out;
  unsigned v;
  int on_class = kind == PROBE || kind == LIFT;
  int to_class = kind == STEP || kind == LIFT;
  if (on_class) {
    x = require_class(k, f.arg[1]);
    require_index(k, f.arg[1], x->type->left, a);
  } else {
    x = check_cell(k, f.arg[1], type_of(k, EL, a, NULL));
  }
  out = to_class ? diagram(k, kind == LIFT ? x->type->kind : CELL_Q, b, NULL)
                 : cell(k, type_of(k, EL, b, NULL), k->dims);
  for (v = 0; v < (1u << k->dims); v++) {
    unsigned i = on_class ? x->at[v].table[0] : x->at[v].element;
    uint8_t result = fn->at[v].table[i];
    if (to_class) out->at[v].table[0] = result;
    else out->at[v].element = result;
  }
  return out;
}

static Cell *compose_tables(Kernel *k, Form f, FiniteKind kind) {
  unsigned first = kind == ARROW ? 1 : 0;
  Cell *a = require_kind(k, f.arg[first], kind);
  Cell *b = require_kind(k, f.arg[1-first], kind);
  Cell *mid = a->type->right, *next = b->type->left;
  Cell *out;
  unsigned v;
  if (kind == STEP) mid = mid->type->left;
  if (kind == PROBE) next = next->type->left;
  require_index(k, f.arg[1-first], mid, next);
  out = diagram(k, kind, a->type->left, b->type->right);
  for (v = 0; v < (1u << k->dims); v++) {
    const uint8_t *x = a->at[v].table, *y = b->at[v].table;
    uint8_t *dst = out->at[v].table;
    if (kind == STEP) then_step(x, y, dst);
    else if (kind == PROBE) then_probe(x, y, dst);
    else {
      dst[0] = y[x[0]];
      dst[1] = y[x[1]];
    }
  }
  return out;
}

static Cell *unit_table(Kernel *k, Form f) {
  Cell *view = require_kind(k, f.arg[0], VIEW);
  Cell *a = view->type->left, *arrow = NULL, *out;
  unsigned v;
  int dual = is(f, "baseProbe", 1);
  if (f.count == 2) {
    arrow = require_kind(k, f.arg[1], ARROW);
    require_index(k, f.arg[1], arrow->type->right, a);
    a = arrow->type->left;
  }
  out = dual ? diagram(k, PROBE, view, a) : diagram(k, STEP, a, view);
  for (v = 0; v < (1u << k->dims); v++) {
    uint8_t *dst = out->at[v].table;
    const uint8_t id[2] = {0, 1};
    if (dual) {
      unsigned i;
      for (i = 0; i < CLASSES; i++) dst[i] = (uint8_t)(i >> 1);
    } else {
      pure_step(arrow ? arrow->at[v].table : id, dst);
    }
  }
  return out;
}

static Cell *mate(Kernel *k, Form f) {
  int to_dual = is(f, "asProbe", 2);
  Cell *view = require_kind(k, f.arg[0], VIEW);
  Cell *fn = require_kind(k, f.arg[1], to_dual ? STEP : PROBE);
  Cell *out;
  unsigned v;
  if (to_dual) {
    require_index(k, f.arg[0], view->type->left, fn->type->left);
    out = diagram(k, PROBE, view, fn->type->right->type->left);
  } else {
    require_index(k, f.arg[0], view->type->left, fn->type->right);
    out = diagram(k, STEP, fn->type->left->type->left, view);
  }
  for (v = 0; v < (1u << k->dims); v++) {
    if (to_dual) as_probe(fn->at[v].table, out->at[v].table);
    else as_step(fn->at[v].table, out->at[v].table);
  }
  return out;
}

static Cell *operate(Kernel *k, Form f) {
  int bind = is(f, "bindCell", 2), extend = is(f, "extendCell", 3);
  int dual = extend || is(f, "mapDual", 3);
  FiniteKind kind = dual ? DUAL_Q : CELL_Q;
  Cell *x = require_kind(k, f.arg[0], kind);
  Cell *src = x->type->left;
  Cell *fn = require_kind(k, f.arg[f.count-1], bind ? STEP : extend ? PROBE : ARROW);
  Cell *target = bind ? fn->type->right : require_kind(k, f.arg[1], VIEW);
  Cell *out;
  unsigned v;
  require_index(k, f.arg[0], extend ? src : src->type->left, fn->type->left);
  if (!bind) require_index(k, f.arg[1], target->type->left, fn->type->right);
  out = diagram(k, kind, target, NULL);
  for (v = 0; v < (1u << k->dims); v++) {
    uint8_t q = x->at[v].table[0];
    const uint8_t *a = fn->at[v].table;
    out->at[v].table[0] = bind ? bind_value(q, a) : extend ? extend_value(q, a)
                                : dual ? dual_map(q, a) : map_value(q, a);
  }
  return out;
}

Cell *cell_operation(Kernel *k, Form f) {
  if (is(f, "views", 3)) return views(k, f);
  if (is(f, "classOf", 2) || is(f, "dualOf", 2) || is(f, "cellUnit", 2) ||
      is(f, "cellPair", 3) || is(f, "dualPair", 3)) return introduce(k, f);
  if (is(f, "frontOf", 1) || is(f, "rearOf", 1) || is(f, "counit", 1) ||
      is(f, "turnCell", 1)) return observe_class(k, f);
  if (is(f, "descend", 3)) return function_table(k, f, LIFT);
  if (is(f, "arrowOf", 3)) return function_table(k, f, ARROW);
  if (is(f, "steps", 3)) return function_table(k, f, STEP);
  if (is(f, "probeOf", 3)) return function_table(k, f, PROBE);
  if (is(f, "applyLift", 2)) return apply(k, f, LIFT);
  if (is(f, "atArrow", 2)) return apply(k, f, ARROW);
  if (is(f, "useStep", 2)) return apply(k, f, STEP);
  if (is(f, "readWith", 2)) return apply(k, f, PROBE);
  if (is(f, "thenStep", 2)) return compose_tables(k, f, STEP);
  if (is(f, "thenProbe", 2)) return compose_tables(k, f, PROBE);
  if (is(f, "afterArrow", 2)) return compose_tables(k, f, ARROW);
  if (is(f, "unitStep", 1) || is(f, "baseProbe", 1) || is(f, "pureStep", 2))
    return unit_table(k, f);
  if (is(f, "asProbe", 2) || is(f, "asStep", 2)) return mate(k, f);
  if (is(f, "bindCell", 2) || is(f, "extendCell", 3) ||
      is(f, "mapCell", 3) || is(f, "mapDual", 3)) return operate(k, f);
  return NULL;
}

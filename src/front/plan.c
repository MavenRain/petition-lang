/* Specialize each scalar entry once. Each wire is an earlier result with
   its finite range. Retain only the checked plan for calls from the CLI. */
#include "front/plan.h"
#include "json.h"

#include <string.h>

#define PLAN_LIMIT 32768u
#define DISPLAY_BYTES 2048u

typedef enum { LITERAL, INPUT, ADD, SUB, MUL, EQUAL, LE, SELECT } Inst;

struct Wire {
  Inst op;
  int flag;
  uint64_t lo, hi;
  uint32_t index;
  const Wire *a, *b, *c;
  uint64_t value;
  Wire *next;
};

struct Plan {
  Entry entry;
  uint32_t count;
  Wire *head, *tail;
  const Wire *result;
};

static const Value *unknown(Machine *m, const char *where) {
  diag_fail(m->diag, "SAFETY_BOUND", m->def, "no checked bound for %s", where);
  return NULL;
}

static Wire *wire(Machine *m, Inst op, int flag, uint64_t lo, uint64_t hi) {
  Wire *w;
  Plan *p = m->planning;
  if (p->count == PLAN_LIMIT) {
    diag_fail(m->diag, "SAFETY_STEPS", m->def, "entry exceeds %u instructions", PLAN_LIMIT);
    return NULL;
  }
  w = arena_alloc(m->arena, sizeof *w);
  if (!w) {
    diag_fail(m->diag, "OOM", m->def, "no space for the entry plan");
    return NULL;
  }
  w->op = op;
  w->flag = flag;
  w->lo = lo;
  w->hi = hi;
  if (p->tail) p->tail->next = w;
  else p->head = w;
  p->tail = w;
  p->count++;
  return w;
}

static const Value *variable(Machine *m, Wire *w) {
  Value *v;
  if (!w) return NULL;
  v = arena_alloc(m->arena, sizeof *v);
  if (!v) {
    diag_fail(m->diag, "OOM", m->def, "no space for the symbolic input");
    return NULL;
  }
  v->kind = VAL_VAR;
  v->wire = w;
  return v;
}

static const Wire *scalar(Machine *m, const Value *v) {
  if (!v) return NULL;
  if (v->wire) return v->wire;
  if (v->kind == VAL_NAT) return wire(m, LITERAL, 0, v->nat, v->nat);
  if (val_is(v, OP_FLAG_YES)) return wire(m, LITERAL, 1, 1, 1);
  if (val_is(v, OP_FLAG_NO)) return wire(m, LITERAL, 1, 0, 0);
  unknown(m, "a scalar operand");
  return NULL;
}

static uint64_t sub(uint64_t a, uint64_t b) {
  return a < b ? 0 : a - b;
}

static const Value *overflow(Machine *m, const char *op, uint64_t a, uint64_t b) {
  diag_fail(m->diag, "EVAL_OVERFLOW", m->def, "%s can exceed 2^64-1 with upper bounds %llu and %llu",
            op, (unsigned long long)a, (unsigned long long)b);
  return NULL;
}

const Value *plan_op(Machine *m, Op op, const Value *a, const Value *b, const Value *c) {
  const Wire *x = scalar(m, a);
  const Wire *y = scalar(m, b);
  const Wire *z = c ? scalar(m, c) : NULL;
  Wire *w;
  if (!x || !y || (c && !z)) return NULL;
  if (op == OP_FLAG_IF) {
    if (!x->flag || !z || y->flag != z->flag)
      return unknown(m, "the branches of flagIf");
    w = wire(m, SELECT, y->flag, y->lo < z->lo ? y->lo : z->lo,
             y->hi > z->hi ? y->hi : z->hi);
  } else if (x->flag || y->flag) {
    return unknown(m, "a non-Nat operand");
  } else if (op == OP_NAT_ADD) {
    if (x->hi > UINT64_MAX - y->hi) return overflow(m, "natAdd", x->hi, y->hi);
    w = wire(m, ADD, 0, x->lo + y->lo, x->hi + y->hi);
  } else if (op == OP_NAT_MUL) {
    if (y->hi && x->hi > UINT64_MAX / y->hi) return overflow(m, "natMul", x->hi, y->hi);
    w = wire(m, MUL, 0, x->lo * y->lo, x->hi * y->hi);
  } else if (op == OP_NAT_SUB) {
    w = wire(m, SUB, 0, sub(x->lo, y->hi), sub(x->hi, y->lo));
  } else if (op == OP_NAT_EQ || op == OP_NAT_LE) {
    w = wire(m, op == OP_NAT_EQ ? EQUAL : LE, 1, 0, 1);
  } else {
    return unknown(m, "this operation");
  }
  if (!w) return NULL;
  w->a = x;
  w->b = y;
  w->c = z;
  return variable(m, w);
}

/* Check all prefixes through the maximum count. A run selects the right
   prefix. All prefixes execute safely even on shorter runs. */
const Value *plan_fold(Machine *m, const Value *step, const Value *initial, const Value *count) {
  const Value *acc = initial, *result = initial;
  uint64_t i;
  const Wire *w = count->wire;
  if (w->flag || w->hi > ITER_LIMIT) {
    diag_fail(m->diag, "SAFETY_ITER", m->def, "fold count can exceed %u", ITER_LIMIT);
    return NULL;
  }
  for (i = 1; i <= w->hi; i++) {
    const Value *test;
    acc = apply_value(m, step, acc);
    if (!acc) return NULL;
    test = plan_op(m, OP_NAT_LE, val_nat(m, i), count, NULL);
    if (!test) return NULL;
    result = plan_op(m, OP_FLAG_IF, test, acc, result);
    if (!result) return NULL;
  }
  return result;
}

/* Variables of other kit types cannot be supplied by the CLI. Refuse
   open eliminations whose cost or arithmetic depends on an unknown case. */
int plan_stuck(Machine *m, Op op, uint32_t inst) {
  uint32_t i;
  if (op == OP_OPTION_ELIM || op == OP_FIRST || op == OP_SECOND || op == OP_WITNESS || op == OP_PAYLOAD ||
      op == OP_PROJ || op == OP_SYMM || op == OP_TRANS || op == OP_CONG ||
      op == OP_NAT_SUB || op == OP_NAT_EQ || op == OP_NAT_LE)
    return 1;
  if (op == OP_FOLD_FAMILY && inst < m->family_count) {
    const FamilyInfo *f = &m->families[inst];
    for (i = 0; i < f->ctor_count; i++)
      if (m->ctors[f->first_ctor + i].field_count) break;
    if (i == f->ctor_count) return 1;
  }
  unknown(m, op_name(m, op, inst, 0));
  return 0;
}

static const Value *parameter(Machine *m, const Value *type, uint32_t level) {
  int flag = val_is(type, OP_FLAG);
  if (flag || val_is(type, OP_NAT)) {
    Wire *input = wire(m, INPUT, flag, 0, flag ? 1u : UINT64_MAX);
    if (!input) return NULL;
    input->index = level;
    return variable(m, input);
  }
  return val_var(m, level);
}

/* The kit printer can force a binder and conversion can inspect function
   arguments of an equality. Visit them with symbolic inputs as well.
   These wires belong to a temporary plan, never to a callable entry. */
static int audit_result(Machine *m, const Value *t, const Value *v, uint32_t depth,
                        int *law);

static int audit(Machine *m, const Value *t, const Value *v, uint32_t depth) {
  return audit_result(m,t,v,depth,NULL);
}

/* Follow only Pi codomains for the law count. A proof in a field,
   an argument or the value of a type definition is data here. */
static int audit_result(Machine *m, const Value *t, const Value *v, uint32_t depth,
                        int *law) {
  const Value *x, *body;
  uint32_t i;
  if (!t || m->diag->set) return 0;
  if (depth >= 256) return diag_fail(m->diag, "SAFETY_BOUND", m->def, "type inspection exceeds 256 levels");
  if (!m->fuel) return diag_fail(m->diag, "EVAL_FUEL", m->def, "no checking steps left");
  m->fuel--;
  if (t->kind == VAL_UNIV && v) return audit(m, v, NULL, depth + 1);
  if (t->kind == VAL_PI || t->kind == VAL_SIGMA) {
    int pack = t->kind == VAL_SIGMA && val_is(v, OP_PACK);
    if (!audit(m, t->dom, pack ? v->args[0] : NULL, depth + 1)) return 0;
    x = pack ? v->args[0] : parameter(m, t->dom, depth);
    if (!x) return 0;
    body = closure_apply(m, t, x);
    if (!body) return 0;
    if (t->kind == VAL_PI && v) {
      v = apply_value(m, v, x);
      if (!v) return 0;
    } else {
      v = pack ? v->args[1] : NULL;
    }
    return audit_result(m, body, v, depth + 1, t->kind == VAL_PI ? law : NULL);
  }
  if (val_is(t, OP_EQ)) {
    if (law) *law = 1;
    return audit(m, t->args[0], t->args[1], depth + 1)
        && audit(m, t->args[0], t->args[2], depth + 1);
  }
  if (val_is(t, OP_PROD))
    return audit(m, t->args[0], val_is(v, OP_PAIR) ? v->args[0] : NULL, depth + 1)
        && audit(m, t->args[1], val_is(v, OP_PAIR) ? v->args[1] : NULL, depth + 1);
  if (val_is(t, OP_SUM))
    return audit(m, t->args[0], val_is(v, OP_INL) ? v->args[0] : NULL, depth + 1)
        && audit(m, t->args[1], val_is(v, OP_INR) ? v->args[0] : NULL, depth + 1);
  if (val_is(t, OP_OPTION))
    return audit(m, t->args[0], val_is(v, OP_SOME) ? v->args[0] : NULL, depth + 1);
  if (val_is(t, OP_LIST)) {
    if (!audit(m, t->args[0], NULL, depth + 1)) return 0;
    while (val_is(v, OP_CONS)) {
      if (!audit(m, t->args[0], v->args[0], depth + 1)) return 0;
      v = v->args[1];
    }
  }
  if (val_is(t, OP_FAMILY)) {
    const FamilyInfo *family = &m->families[t->inst];
    const Env *env = NULL;
    for (i = 0; i < family->param_count; i++) {
      const Value *pt = eval_core(m, env, family->param_types[i]);
      if (!audit(m, pt, t->args[i], depth + 1)) return 0;
      env = env_push(m, env, t->args[i]);
      if (!env) return 0;
    }
    if (val_is(v, OP_CTOR)) {
      const CtorInfo *ctor = &m->ctors[v->inst];
      for (i = 0; i < ctor->field_count; i++) {
        const FieldInfo *field = &ctor->fields[i];
        const Value *ft = field->recursive ? t : eval_core(m, env, field->type);
        if (!audit(m, ft, v->args[family->param_count + i], depth + 1)) return 0;
      }
    }
  }
  return 1;
}

static int prepare(Machine *m, DefInfo *d, char *buf) {
  Plan *p;
  const Value *v = d->value;
  const Value *t = d->type;
  int entry;
  uint32_t level = 0;
  p = arena_alloc(m->arena, sizeof *p);
  if (!p) return diag_fail(m->diag, "OOM", d->name, "no space for a plan");
  entry = entry_of(m, t, &p->entry);
  if (m->diag->set) return 0;
  if (!entry) {
    if (!value_print(m, NULL, 0, v, buf, DISPLAY_BYTES))
      return diag_fail(m->diag, "EVAL_PRINT", d->name, "the normal form exceeds the printer limits");
    d->normal = arena_strndup(m->arena, buf, strlen(buf));
    if (!d->normal) return diag_fail(m->diag, "OOM", d->name, "no space for the checked normal form");
    m->planning = p;
    int law = 0;
    if (!audit_result(m, t, v, 0, &law) || m->diag->set) return 0;
    if (law) m->laws_discharged++;
    return 1;
  }
  m->planning = p;
  while (t && t->kind == VAL_PI) {
    const Value *x = parameter(m, t->dom, level);
    if (!x) return 0;
    t = closure_apply(m, t, x);
    v = apply_value(m, v, x);
    if (!t || !v || m->diag->set) return 0;
    level++;
  }
  p->result = scalar(m, v);
  if (!p->result || level != p->entry.param_count || p->result->flag != p->entry.result_flag)
    return diag_fail(m->diag, "SAFETY_BOUND", d->name, "no checked scalar result");
  d->plan = p;
  return 1;
}

int plan_program(Machine *m) {
  uint32_t i;
  const char *doc;
  size_t len;
  char buf[DISPLAY_BYTES];
  /* Cache all globals before introducing symbolic arguments. Domain
     functions are private. A guest use specializes them with its inputs. */
  for (i = 0; i < m->def_count; i++) {
    DefInfo *d = &m->defs[i];
    m->def = d->name;
    if (!def_value(m, i) || m->diag->set) {
      diag_at(m->diag, d->line, d->col);
      return 0;
    }
  }
  if (!prepare_kit_output(m, &doc, &len) || m->diag->set) return 0;
  for (i = 0; i < m->def_count; i++) {
    DefInfo *d = &m->defs[i];
    int ok;
    if (d->origin != ORIGIN_PROGRAM) continue;
    m->def = d->name;
    ok = prepare(m, d, buf);
    m->planning = NULL;
    if (!ok || m->diag->set) {
      diag_at(m->diag, d->line, d->col);
      return 0;
    }
  }
  m->def = NULL;
  m->document = doc;
  m->document_len = len;
  m->checked = 1;
  return 1;
}

static int parse_arg(const char *s, int flag, uint64_t *out) {
  uint64_t n = 0;
  size_t i;
  if (!*s) return 0;
  for (i = 0; s[i]; i++) {
    unsigned digit = (unsigned)(unsigned char)s[i] - (unsigned)'0';
    if (i == 20 || digit > 9u || n > (UINT64_MAX - digit) / 10u) return 0;
    n = 10u * n + digit;
  }
  if (flag && n > 1u) return 0;
  *out = n;
  return 1;
}

/* All operands point to earlier results. No allocation or normalization
   occurs after the input check. Each wire has one slot in the arena. */
static uint64_t execute(const Plan *p, const uint64_t *args) {
  Wire *w;
  for (w = p->head; w; w = w->next) {
    switch (w->op) {
    case LITERAL: w->value = w->lo; break;
    case INPUT: w->value = args[w->index]; break;
    case ADD: w->value = w->a->value + w->b->value; break;
    case SUB: w->value = sub(w->a->value, w->b->value); break;
    case MUL: w->value = w->a->value * w->b->value; break;
    case EQUAL: w->value = w->a->value == w->b->value; break;
    case LE: w->value = w->a->value <= w->b->value; break;
    case SELECT: w->value = w->a->value ? w->b->value : w->c->value; break;
    }
  }
  return p->result->value;
}

int plan_eval(Machine *m, const DefInfo *d, char *const *args, int count, FILE *out) {
  const Plan *p = d->plan;
  uint64_t input[ENTRY_PARAMS_MAX];
  uint32_t i;
  uint32_t arity = p ? p->entry.param_count : 0;
  if (!m->checked) return 1;
  if (count < 0 || (uint32_t)count != arity) {
    diag_fail(m->diag, "EVAL_ARGS", d->name, "the entry takes %u arguments, found %d", arity, count);
    return 2;
  }
  for (i = 0; i < arity; i++) {
    int flag = p->entry.param_flag[i];
    if (!parse_arg(args[i], flag, &input[i])) {
      diag_fail(m->diag, "EVAL_ARGS", d->name, "argument %u must be a %s", i + 1,
                flag ? "Flag (0 or 1)" : "Nat (0 to 2^64-1, up to 20 digits)");
      return 2;
    }
  }
  if (p)
    fprintf(out, "%llu\n", (unsigned long long)execute(p, input));
  else
    fprintf(out, "%s\n", d->normal);
  if (fflush(out) || ferror(out)) {
    diag_fail(m->diag, "IO", d->name, "cannot write the result");
    return 2;
  }
  return 0;
}

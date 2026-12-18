/* Check proof files. This target records checked normal forms only. */
#include <stdarg.h>
#include "front/check.h"
#include "kernel/internal.h"
#include "json.h"

int kernel_type_head(const Term *t) {
  const Term *head = t;
  if (!t || t->kind != TERM_APP) return 0;
  while (head->kind == TERM_APP) head = head->left;
  if (head->kind != TERM_VAR) return 0;
  return !strcmp(head->name, "U") || !strcmp(head->name, "El") ||
         !strcmp(head->name, "Equiv") || !strcmp(head->name, "Path") ||
         !strcmp(head->name, "PathP") || !strcmp(head->name, "TwistLaw");
}

int kernel_reserved(const char *name) {
  static const char *const names[] = {
    "U", "El", "fiber", "point", "Equiv", "iso", "Path", "PathP", "line", "at", "coe",
    "ua", "pathEquiv", "meet", "join", "is0", "is1", "andF", "orF", "all", "voidF",
    "empty", "side", "fill", "Glue", "glue", "unglue", "patch", "Trunc", "squash",
    "recTrunc", "erase", "TwistLaw", "origin", "target", "tmeet", "tjoin", "rev",
    "observe", "tsub", "refl"
  };
  size_t i;
  for (i = 0; i < sizeof names / sizeof names[0]; i++)
    if (!strcmp(names[i], name)) return 1;
  return 0;
}

void refuse(Kernel *k, const char *code, const char *cause) {
  diag_fail(k->m->diag, code, k->m->def, "%s", cause);
  if (k->site) diag_at(k->m->diag, k->site->line, k->site->col);
  if (k->decl) diag_at(k->m->diag, k->decl->line, k->decl->col);
  longjmp(k->stop, 1);
}

void charge(Kernel *k, unsigned amount) {
  if (k->work < amount) refuse(k, "K_BOUND", "the kernel work limit was reached");
  k->work -= amount;
}

void *allocate(Kernel *k, size_t bytes) {
  void *p;
  charge(k, 1);
  p = arena_alloc(k->m->arena, bytes);
  if (!p) refuse(k, "OOM", "no space for the kernel judgment");
  return p;
}

/* Bound all structural recursion before inspecting the rules. */
static void syntax(Kernel *k, const Term *t, unsigned depth, int check_binders) {
  if (!t) return;
  k->site = t;
  charge(k, 1);
  if (depth > K_DEPTH) refuse(k, "K_BOUND", "kernel syntax is too deep");
  syntax(k, t->left, depth + 1, check_binders);
  if (check_binders && t->kind == TERM_LAM) {
    /* Resolved indices omit spelling. Keep the source freshness rule
       even when the type need not be formed again. A lexical name
       suffices here since no cell is evaluated in this traversal. */
    Local local = {t->name, NULL, k->locals};
    binder(k, t);
    k->locals = &local;
    syntax(k, t->right, depth + 1, 1);
    k->locals = local.prev;
  } else {
    syntax(k, t->right, depth + 1, check_binders);
  }
}

typedef struct {
  Kernel *k;
  char *buf;
  size_t used, cap;
} Text;

static void put(Text *s, const char *fmt, ...) {
  va_list args;
  int n;
  va_start(args, fmt);
  n = vsnprintf(s->buf + s->used, s->cap - s->used, fmt, args);
  va_end(args);
  if (n < 0 || (size_t)n >= s->cap - s->used)
    refuse(s->k, "K_BOUND", "the kernel normal form or document is too large");
  s->used += (size_t)n;
}

static void code(Text *s, Fiber f, int atom) {
  unsigned i;
  if (atom) put(s, "(");
  for (i = 0; i < f.trunc; i++) put(s, "Trunc (");
  put(s, "fiber %u %u", (unsigned)f.label, (unsigned)f.size);
  for (i = 0; i < f.trunc; i++) put(s, ")");
  if (atom) put(s, ")");
}

static void table(Text *s, Perm p, unsigned n) {
  unsigned i;
  for (i = 0; i < n; i++) put(s, " %u", (unsigned)p.at[i]);
}

static void iso(Text *s, Fiber a, Fiber b, Perm p) {
  put(s, "iso ");
  code(s, a, 1);
  put(s, " ");
  code(s, b, 1);
  table(s, p, size_of(a));
}

static void point(Text *s, Cell *x, unsigned v) {
  Fiber f;
  switch (x->type->sort) {
  case U_LARGE:
    put(s, "U 0");
    break;
  case U_SMALL:
    code(s, x->at[v].fiber, 0);
    if (v) {
      put(s, " via");
      table(s, across(x, 0, v), size_of(x->at[v].fiber));
    }
    break;
  case EL:
    f = x->type->left->at[v].fiber;
    if (f.trunc) {
      f.trunc--;
      put(s, "squash ");
      code(s, f, 1);
    } else {
      put(s, "point ");
      code(s, f, 1);
      put(s, " %u", (unsigned)x->at[v].element);
    }
    break;
  case EQUIV:
    iso(s, x->type->left->at[v].fiber, x->type->right->at[v].fiber, x->at[v].map);
    break;
  case TWIST_LAW:
    put(s, "refl");
    break;
  case PATH:
    refuse(s->k, "K_FORM", "missing path body");
    break;
  }
}

static void display(Text *s, Cell *x) {
  unsigned v;
  if (x->line) {
    if (x->dims == 0 && x->line->type->sort == U_SMALL) {
      put(s, "ua (");
      iso(s, x->line->at[0].fiber, x->line->at[1].fiber, across(x->line, 0, 1));
      put(s, ")");
    } else {
      put(s, "line ");
      display(s, x->line);
    }
    return;
  }
  if (x->dims) put(s, "[");
  for (v = 0; v < (1u << x->dims); v++) {
    if (v) put(s, ", ");
    point(s, x, v);
  }
  if (x->dims) put(s, "]");
}

static void show_type(Text *s, Type *t) {
  charge(s->k, 1);
  switch (t->sort) {
  case U_LARGE: put(s, "U 1"); break;
  case U_SMALL: put(s, "U 0"); break;
  case EL:
    put(s, "El (");
    display(s, t->left);
    put(s, ")");
    break;
  case EQUIV:
    put(s, "Equiv (");
    display(s, t->left);
    put(s, ") (");
    display(s, t->right);
    put(s, ")");
    break;
  case PATH:
    put(s, "PathP (");
    show_type(s, t->family);
    put(s, ") (");
    display(s, t->left);
    put(s, ") (");
    display(s, t->right);
    put(s, ")");
    break;
  case TWIST_LAW: put(s, "TwistLaw"); break;
  }
}

static void definition(Kernel *k, const Decl *d, Text *doc, int comma) {
  Machine *m = k->m;
  const DefInfo *old;
  int keep;
  Cell *x;
  DefInfo *info = &m->defs[m->def_count];
  char buf[4096];
  Text normal = {k, buf, 0, sizeof buf};
  k->decl = d;
  k->site = NULL;
  m->def = d->name;
  if (d->kind == DECL_AXIOM) refuse(k, "REFUSE_AXIOM", "an axiom has no proof");
  if (d->kind != DECL_DEF) refuse(k, "REFUSE_DATA", "a program cannot declare a family");
  if (d->is_rec) refuse(k, "REFUSE_REC", "recursive definitions are refused");
  if (kernel_reserved(d->name) || name_owner(m, d->name))
    refuse(k, "REFUSE_NAME", "a core, domain or earlier name is in use");
  old = prior_definition(m, k->plan, &keep);
  syntax(k, d->type, 0, old && !keep);
  syntax(k, d->body, 0, 0);
  if (keep) {
    x = old->judgment;
  } else if (is(form(k, d->type), "TwistLaw", 2)) {
    x = twist_law(k, d);
  } else {
    Type *expected = old ? old->judgment->type : read_type(k, d->type);
    x = check_cell(k, d->body, expected);
  }
  if (k->dims || k->locals || x->dims) refuse(k, "K_SCOPE", "a local escaped its context");
  display(&normal, x);
  /* The only strings here are lexer identifiers and text from the
     fixed alphabet in display and show_type. */
  put(doc, "%s{\"name\":\"%s\",\"type\":\"", comma ? "," : "", d->name);
  show_type(doc, x->type);
  put(doc, "\",\"normal\":\"%s\"}", normal.buf);
  info->name = d->name;
  info->origin = ORIGIN_PROGRAM;
  info->line = d->line;
  info->col = d->col;
  info->normal = arena_strndup(m->arena, normal.buf, normal.used);
  if (!info->normal) refuse(k, "OOM", "no space for the kernel result");
  info->judgment = x;
  k->defs[m->def_count++] = x;
}

static void check_file(Kernel *k, size_t first) {
  size_t i;
  Machine *m = k->m;
  Text doc = {k, allocate(k, DOCUMENT_BYTES), 0, DOCUMENT_BYTES};
  k->defs = allocate(k, m->def_cap * sizeof *k->defs);
  put(&doc, "{\"petition-kernel\":1,\"judgments\":[");
  for (i = first; i < k->decls->count; i++)
    definition(k, &k->decls->items[i], &doc, i > first);
  put(&doc, "]}\n");
  m->document = doc.buf;
  m->document_len = doc.used;
  m->def = NULL;
  m->checked = 1;
}

int kernel_program(Machine *m, const DeclList *decls, size_t first) {
  return recheck_kernel(m, decls, first, NULL);
}

int recheck_kernel(Machine *m, const DeclList *decls, size_t first, Recheck *plan) {
  Kernel k;
  memset(&k, 0, sizeof k);
  k.m = m;
  k.plan = plan;
  k.work = CUBE_WORK;
  k.decls = decls;
  if (setjmp(k.stop)) return 0;
  check_file(&k, first);
  return 1;
}

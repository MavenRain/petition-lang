/* Check proof files. This target records checked normal forms only. */
#include <stdarg.h>
#include "front/check.h"
#include "kernel/links.h"
#include "json.h"

int kernel_type_head(const Term *t) {
  const Term *head;
  if (!t) return 0;
  if (kernel_link_law(t) || kernel_address_law(t)) return 1;
  /* Prod also occurs in the separate kit. Follow its first field
     iteratively before the kernel has imposed the syntax bound. */
  while (t->kind == TERM_APP && t->left->kind == TERM_APP &&
         t->left->left->kind == TERM_VAR && !strcmp(t->left->left->name, "Prod"))
    t = t->left->right;
  head = t;
  while (head->kind == TERM_APP) head = head->left;
  if (head->kind != TERM_VAR) return 0;
  if (link_head(head->name) && strcmp(head->name, "Prod")) return 1;
  if (t->kind != TERM_APP) return 0;
  return !strcmp(head->name, "U") || !strcmp(head->name, "El") ||
         !strcmp(head->name, "Equiv") || !strcmp(head->name, "Path") ||
         !strcmp(head->name, "PathP") || !strcmp(head->name, "TwistLaw") ||
         !strcmp(head->name, "On") || !strcmp(head->name, "Together") ||
         finite_head(head->name);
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
  return finite_reserved(name) || link_reserved(name);
}

int kernel_reserved_in_kit(const char *name) {
  /* The kit already uses both names in its own context. */
  return strcmp(name, "empty") && strcmp(name, "ok") && kernel_reserved(name);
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
  enum { NORMAL_TEXT, REPORT_TEXT } kind;
} Text;

static void put(Text *s, const char *fmt, ...) {
  va_list args;
  int n;
  va_start(args, fmt);
  n = vsnprintf(s->buf + s->used, s->cap - s->used, fmt, args);
  va_end(args);
  if (n < 0 || (size_t)n >= s->cap - s->used)
    refuse(s->k, "K_BOUND", s->kind == NORMAL_TEXT ?
           "the kernel normal form is too large" : "the kernel document is too large");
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

static void hex_display(Text *s, const uint8_t *bytes, size_t size) {
  size_t i;
  charge(s->k, 2*(unsigned)size);
  for (i = 0; i < size; i++) put(s, "%02x", (unsigned)bytes[i]);
}

/* The SHA-256 label is for display. Conversion uses the entire frame. */
static void lookup_display(Text *s, const Type *t, const LookupValue *v) {
  switch (t->lookup.kind) {
  case Q_TABLE:
    put(s, "table ");
    hex_display(s, v->table->label, 32);
    break;
  case Q_ADDRESS:
    put(s, "address ");
    hex_display(s, t->left->link->lookup.table->label, 32);
    put(s, " %u %u", (unsigned)v->address.row, (unsigned)v->address.token);
    break;
  case Q_ROM:
    put(s, "rom 1 ");
    hex_display(s, t->left->link->lookup.table->label, 32);
    break;
  case Q_GGUF:
    put(s, "block %u ", (unsigned)t->lookup.route);
    hex_display(s, t->left->link->lookup.table->label, 32);
    break;
  case Q_POSITION: put(s, "position %u", (unsigned)v->position); break;
  case Q_OCTET: put(s, "octet %u", (unsigned)v->octet); break;
  case Q_STOP: put(s, "stop"); break;
  case Q_SYMBOL:
    if (v->symbol == LOOKUP_STOP) put(s, "stopSymbol");
    else put(s, "dataSymbol %u", (unsigned)v->symbol);
    break;
  case Q_STATE:
    put(s, "%s %u %u %u", v->state.halt ? "halted" : "live",
        (unsigned)v->state.address.token, (unsigned)v->state.position, (unsigned)v->state.input);
    break;
  case Q_OUTPUT:
    put(s, "output");
    if (v->output->length) {
      put(s, " ");
      hex_display(s, v->output->bytes, v->output->length);
    }
    put(s, " stop");
    break;
  case Q_TRACE:
    put(s, "trace ");
    hex_display(s, v->trace->bytes, v->trace->size);
    break;
  }
}

static void link_display(Text *s, const Type *t, const LinkValue *x) {
  static const char *const terms[] = {"r", "(issuesOf r)", "(discussionsOf r)", "(pullsOf r)"};
  const Repository *repo = x->repo;
  charge(s->k, 1);
  switch (t->link_kind) {
  case L_LOOKUP:
    lookup_display(s, t, &x->lookup);
    break;
  case L_CODEBASE: case L_ISSUES: case L_DISCUSSIONS: case L_PULLS:
    if (x->form != CONCRETE) put(s, "%s", terms[x->tag]);
    else {
      unsigned char buf[LINK_LIMIT];
      size_t n = url_render(buf, sizeof buf, repo, x->tag);
      if (!n) refuse(s->k, "K_BOUND", "cannot render this link within its bound");
      charge(s->k, (unsigned)n);
      put(s, "%.*s", (int)n, (const char *)buf);
    }
    break;
  case L_OWNER: case L_REPO_NAME: {
    int owner = t->link_kind == L_OWNER;
    if (x->form != CONCRETE) put(s, "%s r", owner ? "ownerOf" : "repoNameOf");
    else {
      unsigned n = owner ? repo->owner_size : repo->name_size;
      charge(s->k, n);
      put(s, "%.*s", (int)n, (const char *)(owner ? repo->owner : repo->name));
    }
    break;
  }
  case L_TAG:
    put(s, "%s", url_suffix(x->tag)+1);
    break;
  case L_SPELLING: case L_BYTES:
    if (x->form == CONCRETE) {
      charge(s->k, (unsigned)x->bytes.size);
      put(s, "%.*s", (int)x->bytes.size, (const char *)x->bytes.data);
    } else if (t->link_kind == L_SPELLING) put(s, "a");
    else put(s, "%s %s", x->form == GENERIC_BASE ? "render" : "spell a", terms[x->tag]);
    break;
  case L_PARSED:
    if (x->error != URL_OK) put(s, "err %s", link_error(x->error));
    else {
      put(s, "ok (");
      link_display(s, t->first, x->first);
      put(s, ")");
    }
    break;
  case L_PROD:
    put(s, "pair (");
    link_display(s, t->first, x->first);
    put(s, ") (");
    link_display(s, t->second, x->second);
    put(s, ")");
    break;
  }
}

static void point(Text *s, Cell *x, unsigned v) {
  Fiber f;
  unsigned i;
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
  case CASE_LAW:
    put(s, "refl %u case%s", x->cases, x->cases == 1 ? "" : "s");
    break;
  case LINK:
    link_display(s, x->type, x->link);
    break;
  case LINK_LAW:
    put(s, "checked by structure");
    break;
  case ADDRESS_LAW:
    put(s, "refl %u address%s", x->cases, x->cases == 1 ? "" : "es");
    break;
  case FINITE: {
    Type *t = x->type;
    const uint8_t *row = x->at[v].table;
    if (t->kind == CELL_Q || t->kind == DUAL_Q || t->kind == MEMBER) {
      put(s, "%s ", t->kind == CELL_Q ? "cell" : t->kind == DUAL_Q ? "dual" : "member");
      code(s, t->left->type->left->at[v].fiber, 1);
      if (t->kind == MEMBER) put(s, " %u", (unsigned)row[0]);
      else put(s, " %u %u", (unsigned)(row[0] >> 1), (unsigned)(row[0] & 1));
    } else {
      put(s, "%s", finite_name(t->kind));
      if (t->kind == VIEW || t->kind == MONOID) {
        put(s, " ");
        code(s, t->left->at[v].fiber, 1);
      }
      for (i = 0; i < t->bytes; i++) put(s, " %u", (unsigned)row[i]);
    }
    break;
  }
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

static void show_type(Text *s, Type *t);

static void show_cases(Text *s, CasePart *p) {
  if (!p->first) {
    show_type(s, p->type);
  } else {
    put(s, "%s (", p->second ? "Together" : "On");
    if (p->second) show_cases(s, p->first);
    else show_type(s, p->type);
    put(s, ") (");
    show_cases(s, p->second ? p->second : p->first);
    put(s, ")");
  }
}

static void show_observations(Text *s, const Type *t) {
  charge(s->k, 1);
  if (t->link_kind == L_PROD) {
    put(s, "Prod (");
    show_observations(s, t->first);
    put(s, ") (");
    show_observations(s, t->second);
    put(s, ")");
  } else put(s, "%s addr", lookup_name(t->lookup.kind));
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
    put(s, "%s (", t->family->sort == LINK && !t->dependent ? "Path" : "PathP");
    show_type(s, t->family);
    put(s, ") (");
    display(s, t->left);
    put(s, ") (");
    display(s, t->right);
    put(s, ")");
    break;
  case TWIST_LAW: put(s, "TwistLaw"); break;
  case LINK:
    if (t->link_kind == L_LOOKUP) {
      int table_index = t->lookup.kind == Q_TABLE;
      put(s, "%s %s", lookup_name(t->lookup.kind), table_index ? "" : "(");
      link_display(s, t->left->type, t->left->link);
      if (table_index) put(s, " %u %u", (unsigned)t->lookup.rows, (unsigned)t->lookup.bound);
      else put(s, ")");
      if (t->lookup.kind == Q_GGUF) put(s, " %u", (unsigned)t->lookup.route);
      break;
    }
    put(s, "%s", link_name(t->link_kind));
    if (t->left) {
      put(s, " ");
      link_display(s, t->left->type, t->left->link);
    }
    if (t->first) {
      put(s, " (");
      show_type(s, t->first);
      put(s, ")");
    }
    if (t->second) {
      put(s, " (");
      show_type(s, t->second);
      put(s, ")");
    }
    break;
  case ADDRESS_LAW:
    put(s, "(addr : ");
    show_type(s, t->first);
    put(s, ") -> Path (");
    show_observations(s, t->family);
    put(s, ")");
    break;
  case LINK_LAW:
    put(s, "(r : Codebase) -> ");
    if (t->prefix == SPELL_CONTEXT) put(s, "(a : Spelling r) -> ");
    if (t->prefix == PATH_CONTEXT) put(s, "(s : Codebase) -> (p : Path Codebase r s) -> ");
    show_type(s, t->family);
    break;
  case CASE_LAW:
    put(s, "Path (");
    show_cases(s, t->shape);
    put(s, ")");
    break;
  case FINITE:
    put(s, "%s (", finite_name(t->kind));
    display(s, t->left);
    if (t->right) {
      put(s, ") (");
      display(s, t->right);
    }
    put(s, ")");
    break;
  }
}

static void definition(Kernel *k, const Decl *d, Text *doc, int comma) {
  Machine *m = k->m;
  const DefInfo *old;
  int keep;
  Cell *x;
  DefInfo *info = &m->defs[m->def_count];
  char buf[4096];
  Text normal = {k, buf, 0, sizeof buf, NORMAL_TEXT};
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
  if (old && keep) {
    x = old->judgment;
  } else if (kernel_address_law(d->type)) {
    x = address_law(k, d);
  } else if (kernel_link_law(d->type)) {
    x = link_law(k, d);
  } else if (is(form(k, d->type), "TwistLaw", 2)) {
    x = twist_law(k, d);
  } else if (kernel_case_law(d->type)) {
    x = case_law(k, d);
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
  if (x->type->sort == PATH || x->type->sort == TWIST_LAW ||
      x->type->sort == CASE_LAW || x->type->sort == LINK_LAW ||
      x->type->sort == ADDRESS_LAW) m->laws_discharged++;
}

static void check_file(Kernel *k, size_t first) {
  size_t i;
  Machine *m = k->m;
  Text doc = {k, allocate(k, DOCUMENT_BYTES), 0, DOCUMENT_BYTES, REPORT_TEXT};
  k->defs = allocate(k, m->def_cap * sizeof *k->defs);
  put(&doc, "{\"petition-kernel\":1,\"judgments\":[");
  for (i = first; i < k->decls->count; i++)
    definition(k, &k->decls->items[i], &doc, i > first);
  put(&doc, "]}\n");
  m->document = doc.buf;
  m->document_len = doc.used;
  m->kernel_work = CUBE_WORK - k->work;
  m->def = NULL;
  m->checked = 1;
}

int kernel_program(Machine *m, const DeclList *decls, size_t first) {
  return recheck_kernel(m, decls, first, NULL);
}

const LookupTable *kernel_table(const Machine *m, const char *name, int *line, int *col) {
  size_t i;
  if (!m || !m->checked || !name) return NULL;
  for (i = 0; i < m->def_count; i++) {
    const DefInfo *d = &m->defs[i];
    const Cell *x;
    if (strcmp(d->name, name)) continue;
    if (line) *line = d->line;
    if (col) *col = d->col;
    x = d->judgment;
    if (!x || x->type->sort != LINK || x->type->link_kind != L_LOOKUP ||
        x->type->lookup.kind != Q_TABLE) return NULL;
    return x->link->lookup.table;
  }
  return NULL;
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

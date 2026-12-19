/* A proof parameter is local to one law. No declaration can
   apply the law as a function or project program data from it. */
#include "kernel/links.h"

static int named(const Term *t, const char *name) {
  return t && t->kind == TERM_VAR && !strcmp(t->name, name);
}

int kernel_link_law(const Term *t) {
  return t && t->kind == TERM_PI && named(t->left, "Codebase");
}

int kernel_address_law(const Term *t) {
  return t && t->kind == TERM_PI && t->left && t->left->kind == TERM_APP &&
         named(t->left->left, "Address");
}

static void bind_local(Kernel *k, Local *local, const Term *arg, Cell *value) {
  local->name = arg->name;
  local->value = value;
  local->prev = k->locals;
  k->locals = local;
}

static int observes(Kernel *k, Type *t, Cell *a) {
  charge(k, 1);
  if (t->sort != LINK) return 0;
  if (t->link_kind == L_PROD) return observes(k, t->first, a) && observes(k, t->second, a);
  return t->link_kind == L_LOOKUP && t->lookup.kind >= Q_POSITION && convert(k, t->left, a);
}

/* Address t is a closed finite domain. Form the exact path anew
   in each case. The annotation and proof have distinct scopes. */
Cell *address_law(Kernel *k, const Decl *d) {
  const Term *t = d->type, *b = d->body;
  const LookupTable *table;
  Type *domain, *result;
  Cell *law;
  unsigned i;
  Sub s = weaken(k, 0, 1);
  fresh_binder(k, t);
  binder(k, b);
  domain = read_type(k, t->left);
  k->site = t->right;
  if (!is(form(k, t->right), "Path", 3))
    refuse(k, "K_FORM", "an address law must end in a Path at the bound address");
  table = domain->left->link->lookup.table;
  result = type_of(k, ADDRESS_LAW, NULL, NULL);
  result->first = domain;
  charge(k, table->n);
  for (i = 0; i < table->n; i++) {
    LinkValue *v = allocate(k, sizeof *v);
    Cell *a;
    Local annotation, proof;
    Type *path;
    v->lookup.address.token = table->records[i].token;
    v->lookup.address.row = (uint8_t)i;
    a = link_wrap(k, domain, v);
    bind_local(k, &annotation, t, a);
    path = read_type(k, t->right);
    k->site = t->right;
    if (!observes(k, path->family, subst(k, a, &s)))
      refuse(k, "K_FORM", "all fields must observe the bound address");
    k->locals = annotation.prev;
    bind_local(k, &proof, b, a);
    check_cell(k, b->right, path);
    k->locals = proof.prev;
    /* This shape is used only to print the checked family. */
    if (!i) result->family = path->family;
  }
  law = cell(k, result, 0);
  law->cases = table->n;
  return law;
}

static void check_grammar(Kernel *k) {
  if (k->grammar_checked) return;
  charge(k, URL_PROOF_COST);
  if (!url_prove()) refuse(k, "K_LAW", "the finite link grammar premises failed");
  k->grammar_checked = 1;
}

/* A path premise permits identifying two variables only if its
   annotation relates those exact names. Check syntax before using
   the fact that every section of Codebase is constant. */
static void check_path_parameter(Kernel *k, const Term *t, const char *r, const char *s) {
  if (t->kind == TERM_PI) {
    Form f = form(k, t->left);
    if (is(f, "Path", 3) && named(f.arg[0], "Codebase") &&
        named(f.arg[1], r) && named(f.arg[2], s)) return;
  }
  k->site = t;
  refuse(k, "K_FORM", "supply a path between the two named codebases");
}

Cell *link_law(Kernel *k, const Decl *d) {
  const Term *t = d->type;
  const Term *body = d->body;
  Local annotation[3], proof[3];
  LinkContext prefix = BASE_CONTEXT;
  Cell *r, *law;
  Type *path, *type;
  unsigned i, count = 1;
  Form f;
  fresh_binder(k, t);
  r = link_parameter(k, read_type(k, t->left), GENERIC_BASE);
  bind_local(k, &annotation[0], t, r);
  t = t->right;
  if (kernel_link_law(t)) {
    Sub s;
    Type *p;
    fresh_binder(k, t);
    check_path_parameter(k, t->right, annotation[0].name, t->name);
    bind_local(k, &annotation[1], t, r);
    t = t->right;
    fresh_binder(k, t);
    p = read_type(k, t->left);
    s = weaken(k, 0, 1);
    bind_local(k, &annotation[2], t, make_path(k, p, subst(k, r, &s)));
    t = t->right;
    prefix = PATH_CONTEXT;
    count = 3;
  } else if (t->kind == TERM_PI) {
    Type *a;
    fresh_binder(k, t);
    f = form(k, t->left);
    if (!is(f, "Spelling", 1) || !named(f.arg[0], annotation[0].name)) {
      k->site = t;
      refuse(k, "K_FORM", "a spelling must name the bound codebase");
    }
    a = read_type(k, t->left);
    bind_local(k, &annotation[1], t, link_parameter(k, a, GENERIC_SPELLING));
    t = t->right;
    prefix = SPELL_CONTEXT;
    count = 2;
  }
  f = form(k, t);
  if (!is(f, "Path", 3) && !is(f, "PathP", 3))
    refuse(k, "K_FORM", "a link law must end in Path or PathP");
  check_grammar(k);
  path = read_type(k, t);
  k->site = t;
  if (path->family->sort != LINK)
    refuse(k, "K_FORM", "use a path of derived link data");
  k->locals = NULL;
  for (i = 0; i < count; i++) {
    binder(k, body);
    bind_local(k, &proof[i], body, annotation[i].value);
    body = body->right;
  }
  check_cell(k, body, path);
  k->locals = NULL;
  type = type_of(k, LINK_LAW, NULL, NULL);
  type->family = path;
  type->prefix = prefix;
  law = cell(k, type, 0);
  return law;
}

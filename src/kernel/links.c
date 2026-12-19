/* Discrete finite link judgments. Indices live in the type. A
   product or successful alternative points to the immutable fields. */
#include "kernel/links.h"

static const struct { const char *name; unsigned arity, width; } kinds[] = {
  {"Codebase", 0, 141}, {"Issues", 1, 142}, {"Discussions", 1, 142},
  {"Pulls", 1, 142}, {"Spelling", 1, BASE_LIMIT+1}, {"LinkBytes", 0, LINK_LIMIT+1},
  {"Owner", 0, OWNER_LIMIT+1}, {"RepoName", 0, REPO_LIMIT+1}, {"CollectionTag", 0, 1},
  {"Parsed", 1, 0}, {"Prod", 2, 0}
};

static const char *const reasons[] = {
  "ok", "tooLong", "badPrefix", "badOwner", "badRepo", "badSuffix", "wrongKind", "wrongRepo"
};

const char *link_error(UrlError e) {
  return reasons[e];
}

const char *link_name(LinkKind kind) {
  return kinds[kind].name;
}

static int number(const char *name) {
  unsigned i;
  for (i = 0; i < sizeof kinds / sizeof *kinds; i++)
    if (!strcmp(kinds[i].name, name)) return (int)i;
  return -1;
}

int link_head(const char *name) {
  return number(name) >= 0 || lookup_head(name);
}

int link_reserved(const char *name) {
  static const char *const names[] = {
    "codebase", "spelling", "issuesOf", "discussionsOf", "pullsOf",
    "ownerOf", "repoNameOf", "baseOf", "tagOf", "render", "spell", "canonical",
    "parseCodebase", "parseIssues", "parseDiscussions", "parsePulls",
    "err", "orLink", "pair", "first", "second", "moveLink"
  };
  unsigned i;
  for (i = 0; i < sizeof names / sizeof *names; i++)
    if (!strcmp(name, names[i])) return 1;
  for (i = 0; i < sizeof reasons / sizeof *reasons; i++)
    if (!strcmp(name, reasons[i])) return 1;
  return link_head(name) || lookup_reserved(name);
}

static int is_link(const Type *t) {
  return t->sort == LINK && t->link_kind <= L_PULLS;
}

static Cell *need_kind(Kernel *k, const Term *t, LinkKind kind) {
  Cell *x = expect(k, t, LINK);
  k->site = t;
  if (x->type->link_kind != kind) refuse(k, "K_TYPE", "expected another link judgment");
  return x;
}

static Type *leaf(Kernel *k, LinkKind kind, Cell *base) {
  Type *t;
  word_basis(k);
  t = type_of(k, LINK, base, NULL);
  t->link_kind = kind;
  t->bytes = kinds[kind].width;
  t->leaves = 1;
  if (!t->bytes || t->bytes > LINK_LIMIT+1 || (kinds[kind].arity != (base != NULL)))
    refuse(k, "K_BOUND", "missing a fixed field bound or an index");
  return t;
}

static Type *parsed(Kernel *k, const Term *site, Type *a) {
  Type *t;
  k->site = site;
  if (!is_link(a)) refuse(k, "K_FORM", "Parsed needs a codebase or an indexed collection");
  if (a->bytes >= LINK_LIMIT+1) refuse(k, "K_BOUND", "no space for the result tag");
  t = type_of(k, LINK, NULL, NULL);
  t->link_kind = L_PARSED;
  t->first = a;
  t->leaves = 1;
  t->bytes = 1 + a->bytes;
  return t;
}

Type *link_product(Kernel *k, const Term *site, Type *a, Type *b) {
  Type *t;
  k->site = site;
  if (a->sort != LINK || b->sort != LINK)
    refuse(k, "K_FORM", "use two derived link fields");
  if (a->bytes > LINK_WIDTH || b->bytes > LINK_WIDTH || a->bytes > LINK_WIDTH - b->bytes)
    refuse(k, "K_BOUND", "a derived product exceeds 1376 bytes");
  if (a->leaves > LINK_LEAVES - b->leaves)
    refuse(k, "K_BOUND", "a link product has at most eight fields");
  t = type_of(k, LINK, NULL, NULL);
  t->link_kind = L_PROD;
  t->first = a;
  t->second = b;
  t->leaves = a->leaves + b->leaves;
  t->bytes = a->bytes + b->bytes;
  return t;
}

static Type *field(Kernel *k, const Term *site) {
  Type *t = read_type(k, site);
  k->site = site;
  if (t->sort != LINK) refuse(k, "K_FORM", "a product field must be derived link data");
  return t;
}

Type *link_type(Kernel *k, Form f) {
  const Term *site = k->site;
  int tag = number(f.name);
  Cell *base = NULL;
  if (tag < 0 && lookup_head(f.name)) return lookup_type(k, f);
  if (tag < 0 || f.count != kinds[tag].arity)
    refuse(k, "K_ARITY", "supply the exact link type indices");
  if (tag == L_PARSED) return parsed(k, f.arg[0], read_type(k, f.arg[0]));
  if (tag == L_PROD) {
    Type *a = field(k, f.arg[0]);
    Type *b = field(k, f.arg[1]);
    return link_product(k, site, a, b);
  }
  if (f.count) base = need_kind(k, f.arg[0], L_CODEBASE);
  return leaf(k, (LinkKind)tag, base);
}

/* The caller has checked the type, including the normalized index.
   Only one symbolic base and its spelling can be in scope. */
int link_equal(Kernel *k, const Type *t, const LinkValue *x, const LinkValue *y) {
  if (x == y) return 1;
  charge(k, 1);
  if (x->form != y->form) return 0;
  switch (t->link_kind) {
  case L_LOOKUP:
    return lookup_equal(k, t->lookup.kind, &x->lookup, &y->lookup);
  case L_PROD:
    return link_equal(k, t->first, x->first, y->first) &&
           link_equal(k, t->second, x->second, y->second);
  case L_PARSED:
    return x->error == y->error &&
           (x->error != URL_OK || link_equal(k, t->first, x->first, y->first));
  case L_SPELLING: case L_BYTES:
    if (x->form != CONCRETE) return x->tag == y->tag;
    charge(k, (unsigned)x->bytes.size);
    return x->bytes.size == y->bytes.size &&
           !memcmp(x->bytes.data, y->bytes.data, x->bytes.size);
  case L_ISSUES: case L_DISCUSSIONS: case L_PULLS: case L_TAG:
    return x->tag == y->tag;
  case L_CODEBASE:
    if (x->form != CONCRETE) return 1;
    charge(k, x->repo->owner_size + x->repo->name_size);
    return url_same(x->repo, y->repo);
  case L_OWNER:
    if (x->form != CONCRETE) return 1;
    charge(k, x->repo->owner_size);
    return x->repo->owner_size == y->repo->owner_size &&
           !memcmp(x->repo->owner, y->repo->owner, x->repo->owner_size);
  case L_REPO_NAME:
    if (x->form != CONCRETE) return 1;
    charge(k, x->repo->name_size);
    return x->repo->name_size == y->repo->name_size &&
           !memcmp(x->repo->name, y->repo->name, x->repo->name_size);
  }
  return 0;
}

Cell *link_wrap(Kernel *k, Type *t, const LinkValue *v) {
  Cell *x = cell(k, t, k->dims);
  x->link = v;
  return x;
}

Cell *link_parameter(Kernel *k, Type *t, LinkForm form) {
  LinkValue *v = allocate(k, sizeof *v);
  v->form = form;
  return link_wrap(k, t, v);
}

static LinkValue *known(Kernel *k, const Repository *r, UrlKind kind) {
  Repository *copy = allocate(k, sizeof *copy);
  LinkValue *v = allocate(k, sizeof *v);
  *copy = *r;
  v->repo = copy;
  v->tag = kind;
  return v;
}

static Cell *literal_link(Kernel *k, Form f) {
  Cell *base = f.count == 2 ? need_kind(k, f.arg[0], L_CODEBASE) : NULL;
  const Term *t = f.arg[f.count-1];
  Repository r;
  UrlError e;
  LinkValue *v;
  k->site = t;
  if (t->kind != TERM_BYTES) refuse(k, "K_FORM", "supply a quoted codebase spelling");
  if (t->literal.size <= BASE_LIMIT) charge(k, (unsigned)t->literal.size);
  e = url_parse(t->literal.data, t->literal.size, URL_BASE, NULL, &r);
  if (e != URL_OK) refuse(k, "K_LINK", link_error(e));
  if (base) {
    unsigned char *bytes;
    if (base->link->form != CONCRETE || !url_same(&r, base->link->repo))
      refuse(k, "K_LINK", "wrongRepo");
    v = allocate(k, sizeof *v);
    bytes = allocate(k, t->literal.size);
    memcpy(bytes, t->literal.data, t->literal.size);
    v->bytes.data = bytes;
    v->bytes.size = t->literal.size;
    return link_wrap(k, leaf(k, L_SPELLING, base), v);
  }
  return link_wrap(k, leaf(k, L_CODEBASE, NULL), known(k, &r, URL_BASE));
}

static Cell *collection(Kernel *k, Cell *r, LinkKind kind, UrlKind tag) {
  LinkValue *v = allocate(k, sizeof *v);
  v->form = r->link->form;
  v->repo = r->link->repo;
  v->tag = tag;
  return link_wrap(k, leaf(k, kind, r), v);
}

static Cell *observation(Kernel *k, Form f) {
  Cell *x = expect(k, f.arg[0], LINK);
  LinkValue *v;
  k->site = f.arg[0];
  if (is(f, "ownerOf", 1) || is(f, "repoNameOf", 1)) {
    if (x->type->link_kind != L_CODEBASE) refuse(k, "K_TYPE", "read a codebase field");
    return link_wrap(k, leaf(k, is(f, "ownerOf", 1) ? L_OWNER : L_REPO_NAME, NULL), x->link);
  }
  if (!is_link(x->type) || x->type->link_kind == L_CODEBASE)
    refuse(k, "K_TYPE", "read an indexed collection");
  if (is(f, "baseOf", 1)) return x->type->left;
  v = allocate(k, sizeof *v);
  v->tag = x->link->tag;
  return link_wrap(k, leaf(k, L_TAG, NULL), v);
}

static Cell *write_bytes(Kernel *k, Form f) {
  Cell *a = f.count == 2 ? need_kind(k, f.arg[0], L_SPELLING) : NULL;
  const Term *site = f.arg[f.count-1];
  Cell *x = expect(k, site, LINK);
  Cell *base = x->type->link_kind == L_CODEBASE ? x : x->type->left;
  LinkValue *v;
  int raw = is(f, "spell", 2);
  k->site = site;
  if (!is_link(x->type) || (a && !convert(k, base, a->type->left)))
    refuse(k, "K_TYPE", "use a link at the exact base of the spelling");
  v = allocate(k, sizeof *v);
  v->tag = x->link->tag;
  if (x->link->form != CONCRETE) {
    if (!k->grammar_checked || (a && a->link->form != GENERIC_SPELLING))
      refuse(k, "K_BOUND", "missing the proof of the link layout");
    v->form = raw ? GENERIC_SPELLING : GENERIC_BASE;
  } else {
    unsigned char frame[LINK_LIMIT], *p;
    size_t n;
    if (!a) n = url_render(frame, sizeof frame, x->link->repo, v->tag);
    else {
      ByteSlice input = a->link->bytes;
      if (input.size > BASE_LIMIT) refuse(k, "K_BOUND", "the spelling exceeds its bound");
      charge(k, (unsigned)input.size);
      n = url_spell(frame, sizeof frame, x->link->repo, v->tag, input.data, input.size,
                    raw ? URL_PRESERVE : URL_CANONICAL);
    }
    if (!n || n > LINK_LIMIT) refuse(k, "K_BOUND", "invalid link layout");
    charge(k, (unsigned)n);
    p = allocate(k, n);
    memcpy(p, frame, n);
    v->bytes.data = p;
    v->bytes.size = n;
  }
  return link_wrap(k, leaf(k, L_BYTES, NULL), v);
}

/* A symbolic frame has exactly one normalized base. A concrete
   repository need not coincide with that variable. Do not decide
   equality from a sample or use a variable as a concrete base. */
static UrlError symbolic_parse(Kernel *k, UrlKind want, Cell *base, UrlKind actual) {
  if (!k->grammar_checked) refuse(k, "K_BOUND", "missing the grammar premises");
  if (want != actual) {
    if (want == URL_BASE)
      refuse(k, "K_BOUND", "the length error varies with the repository");
    return actual == URL_BASE ? URL_BAD_SUFFIX : URL_WRONG_KIND;
  }
  if (base && base->link->form != GENERIC_BASE)
    refuse(k, "K_BOUND", "the repository comparison depends on the input");
  return URL_OK;
}

static Cell *parse(Kernel *k, Form f, LinkKind kind, UrlKind want) {
  Cell *base = f.count == 2 ? need_kind(k, f.arg[0], L_CODEBASE) : NULL;
  const Term *site = f.arg[f.count-1];
  Cell *frame = site->kind == TERM_BYTES ? NULL : need_kind(k, site, L_BYTES);
  ByteSlice bytes = frame ? frame->link->bytes : site->literal;
  int symbolic = frame && frame->link->form != CONCRETE;
  Repository r;
  UrlError e;
  LinkValue *v;
  k->site = site;
  if (symbolic) e = symbolic_parse(k, want, base, frame->link->tag);
  else {
    if (bytes.size <= (want == URL_BASE ? BASE_LIMIT : LINK_LIMIT))
      charge(k, (unsigned)bytes.size);
    e = url_parse(bytes.data, bytes.size, want, base ? base->link->repo : NULL, &r);
    if (e == URL_WRONG_REPO && base && base->link->form != CONCRETE)
      refuse(k, "K_BOUND", "the repository comparison depends on the input");
  }
  v = allocate(k, sizeof *v);
  v->error = e;
  if (e == URL_OK) {
    if (symbolic) {
      LinkValue *result = allocate(k, sizeof *result);
      result->form = GENERIC_BASE;
      result->tag = want;
      v->first = result;
    } else v->first = known(k, &r, want);
  }
  return link_wrap(k, parsed(k, site, leaf(k, kind, base)), v);
}

static Cell *result(Kernel *k, Form f) {
  LinkValue *v = allocate(k, sizeof *v);
  Type *t;
  if (is(f, "ok", 1)) {
    Cell *x = expect(k, f.arg[0], LINK);
    t = parsed(k, f.arg[0], x->type);
    v->first = x->link;
  } else {
    Form reason;
    unsigned i;
    t = parsed(k, f.arg[0], read_type(k, f.arg[0]));
    reason = form(k, f.arg[1]);
    for (i = URL_TOO_LONG; i <= URL_WRONG_REPO; i++)
      if (is(reason, reasons[i], 0)) break;
    if (i > URL_WRONG_REPO) refuse(k, "K_FORM", "supply a link error");
    v->error = (UrlError)i;
  }
  return link_wrap(k, t, v);
}

static Type *moved(Kernel *k, Type *t, Cell *from, Cell *to) {
  if (t->link_kind == L_PROD) {
    Type *a = moved(k, t->first, from, to);
    Type *b = moved(k, t->second, from, to);
    return link_product(k, k->site, a, b);
  }
  if (t->link_kind < L_ISSUES || t->link_kind > L_PULLS || !convert(k, t->left, from))
    refuse(k, "K_TRANSPORT", "use only collections at the source codebase");
  return leaf(k, t->link_kind, to);
}

static Cell *move_link(Kernel *k, Form f) {
  Cell *p = expect(k, f.arg[0], PATH);
  Sub u = section(k, k->dims, dimension(k, f.arg[1]));
  Sub v = section(k, k->dims, dimension(k, f.arg[2]));
  Cell *x = expect(k, f.arg[3], LINK);
  Cell *from, *to;
  k->site = f.arg[3];
  if (p->type->family->sort != LINK || p->type->family->link_kind != L_CODEBASE)
    refuse(k, "K_TRANSPORT", "moveLink needs a path of codebases");
  from = subst(k, p->line, &u);
  to = subst(k, p->line, &v);
  return link_wrap(k, moved(k, x->type, from, to), x->link);
}

Cell *link_term(Kernel *k, Form f) {
  const Term *site = k->site;
  if (is(f, "codebase", 1) || is(f, "spelling", 2)) return literal_link(k, f);
  if (is(f, "issuesOf", 1))
    return collection(k, need_kind(k, f.arg[0], L_CODEBASE), L_ISSUES, URL_ISSUES);
  if (is(f, "discussionsOf", 1))
    return collection(k, need_kind(k, f.arg[0], L_CODEBASE), L_DISCUSSIONS, URL_DISCUSSIONS);
  if (is(f, "pullsOf", 1))
    return collection(k, need_kind(k, f.arg[0], L_CODEBASE), L_PULLS, URL_PULLS);
  if (is(f, "baseOf", 1) || is(f, "tagOf", 1) ||
      is(f, "ownerOf", 1) || is(f, "repoNameOf", 1)) return observation(k, f);
  if (is(f, "render", 1) || is(f, "spell", 2) || is(f, "canonical", 2))
    return write_bytes(k, f);
  if (is(f, "parseCodebase", 1)) return parse(k, f, L_CODEBASE, URL_BASE);
  if (is(f, "parseIssues", 2)) return parse(k, f, L_ISSUES, URL_ISSUES);
  if (is(f, "parseDiscussions", 2)) return parse(k, f, L_DISCUSSIONS, URL_DISCUSSIONS);
  if (is(f, "parsePulls", 2)) return parse(k, f, L_PULLS, URL_PULLS);
  if (is(f, "ok", 1) || is(f, "err", 2)) return result(k, f);
  if (is(f, "orLink", 2)) {
    Cell *z = need_kind(k, f.arg[0], L_PARSED);
    Cell *fallback = check_cell(k, f.arg[1], z->type->first);
    return z->link->error == URL_OK ? link_wrap(k, z->type->first, z->link->first) : fallback;
  }
  if (is(f, "pair", 2)) {
    Cell *a = expect(k, f.arg[0], LINK);
    Cell *b = expect(k, f.arg[1], LINK);
    Type *t = link_product(k, site, a->type, b->type);
    LinkValue *v = allocate(k, sizeof *v);
    v->first = a->link;
    v->second = b->link;
    return link_wrap(k, t, v);
  }
  if (is(f, "first", 1) || is(f, "second", 1)) {
    Cell *x = need_kind(k, f.arg[0], L_PROD);
    return is(f, "first", 1) ? link_wrap(k, x->type->first, x->link->first)
                              : link_wrap(k, x->type->second, x->link->second);
  }
  if (is(f, "moveLink", 4)) return move_link(k, f);
  return NULL;
}

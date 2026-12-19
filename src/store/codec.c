/* Resolved syntax. The record has no host pointers, slots or locations. */
#include "store/internal.h"

typedef struct Scope Scope;
struct Scope {
  const char *name;
  const Scope *outer;
};

typedef struct {
  Store *s;
  Slot *slot;
  Record *r;
  int in_type;
  Ref *edge;
  size_t pos, site;
} Codec;

void fingerprint(Record *r) {
  static const char hex[] = "0123456789abcdef";
  unsigned i;
  store_digest(r->bytes.p, r->bytes.size, r->digest);
  for (i = 0; i < 32; i++) {
    r->hex[2*i] = hex[r->digest[i] >> 4];
    r->hex[2*i+1] = hex[r->digest[i] & 15];
  }
  r->hex[64] = 0;
}

int append_ref(Store *s, Record *r, int target, int in_type) {
  Ref *e = space(s, sizeof *e);
  if (!e) return 0;
  e->target = target;
  e->in_type = in_type;
  if (r->last) r->last->next = e;
  else r->first = e;
  r->last = e;
  return 1;
}

static int bound(Store *s) {
  return fault(s, "STORE_BOUND", "the resolved record exceeds a store bound");
}

static int append(Store *s, Blob *b, const void *p, size_t n) {
  if (n > RECORD_LIMIT - b->size) return bound(s);
  if (b->size + n > b->capacity) {
    size_t cap = b->capacity ? b->capacity : 64;
    unsigned char *q;
    while (cap < b->size + n) cap *= 2;
    q = space(s, cap);
    if (!q) return 0;
    if (b->size) memcpy(q, b->p, b->size);
    b->p = q;
    b->capacity = cap;
  }
  memcpy(b->p + b->size, p, n);
  b->size += n;
  return 1;
}

static void put32(unsigned char *p, uint32_t n) {
  unsigned i;
  for (i = 0; i < 4; i++) p[i] = (unsigned char)(n >> (24-8*i));
}

static uint32_t get32(const unsigned char *p) {
  return (uint32_t)p[0]<<24 | (uint32_t)p[1]<<16 | (uint32_t)p[2]<<8 | p[3];
}

static int tag(Codec *c, unsigned char code) {
  return append(c->s, &c->r->bytes, &code, 1);
}

static int variable(Codec *c, const Scope *scope, const Term *t) {
  const Scope *b;
  uint32_t i = 0;
  int id;
  size_t n;
  Store *s = c->s;
  unsigned char buf[4];
  for (b = scope; b; b = b->outer, i++) {
    if (b->name && !strcmp(b->name, t->name)) {
      put32(buf, i);
      return tag(c, 0) && append(s, &c->r->bytes, buf, 4);
    }
  }
  id = name_slot(s, t->name);
  if (id && s->slots[id].profile == c->slot->profile) {
    if (id >= c->slot->id) {
      fault(s, "REFUSE_REC", "refer only to earlier definitions");
      s->diag.line = t->line;
      s->diag.col = t->col;
      return 0;
    }
    return append_ref(s, c->r, id, c->in_type) && tag(c, 2) &&
           append(s, &c->r->bytes, s->slots[id].now.digest, 32);
  }
  /* The checker must resolve any remaining symbol in the fixed basis. */
  n = strlen(t->name);
  if (!n || n > SOURCE_MAX_BYTES) return bound(s);
  put32(buf, (uint32_t)n);
  return tag(c, 1) && append(s, &c->r->bytes, buf, 4) &&
         append(s, &c->r->bytes, t->name, n);
}

static int write_term(Codec *c, const Term *t, const Scope *scope, unsigned depth) {
  Store *s = c->s;
  unsigned char buf[12];
  Scope b;
  if (!t || depth > STORE_DEPTH || ++s->nodes[c->slot->profile] > TERM_LIMIT)
    return bound(s);
  put32(buf, (uint32_t)t->line);
  put32(buf+4, (uint32_t)t->col);
  put32(buf+8, (uint32_t)t->width);
  if (!append(s, &c->r->sites, buf, 12)) return 0;
  switch (t->kind) {
  case TERM_VAR:
    return variable(c, scope, t);
  case TERM_BYTES:
    if (c->slot->profile != KERNEL || t->literal.size > SOURCE_MAX_BYTES-2)
      return fault(s, "K_FORM", "quoted bytes need a link or lookup operation in a kernel file");
    put32(buf, (uint32_t)t->literal.size);
    return tag(c, 10) && append(s, &c->r->bytes, buf, 4) &&
           append(s, &c->r->bytes, t->literal.data, t->literal.size);
  case TERM_NAT:
  case TERM_UNIV:
    put32(buf, (uint32_t)(t->nat >> 32));
    put32(buf+4, (uint32_t)t->nat);
    return tag(c, t->kind == TERM_NAT ? 3 : 4) && append(s, &c->r->bytes, buf, 8);
  case TERM_APP:
    return tag(c, 5) && write_term(c, t->left, scope, depth+1) &&
           write_term(c, t->right, scope, depth+1);
  case TERM_LAM:
  case TERM_PI:
  case TERM_SIGMA:
    b.name = t->name;
    b.outer = scope;
    if (!tag(c, t->kind == TERM_PI ? 8 : t->kind == TERM_SIGMA ? 9 : t->left ? 7 : 6))
      return 0;
    return (!t->left || write_term(c, t->left, scope, depth+1)) &&
           write_term(c, t->right, &b, depth+1);
  }
  return invalid(s);
}

int encode(Store *s, Slot *slot) {
  Record *r = &slot->now;
  unsigned char header[RECORD_HEADER] = {'P','T','N',RECORD_VERSION};
  Codec c = {s, slot, r, 1, NULL, 0, 0};
  header[4] = (unsigned char)slot->profile;
  put32(header+5, RULES);
  if (!append(s, &r->bytes, header, sizeof header) ||
      !write_term(&c, slot->decl.type, NULL, 0)) return 0;
  r->type_end = r->bytes.size;
  put32(r->bytes.p+9, (uint32_t)(r->type_end - RECORD_HEADER));
  c.in_type = 0;
  if (!write_term(&c, slot->decl.body, NULL, 0)) return 0;
  fingerprint(r);
  return 1;
}

static const unsigned char *take(Codec *c, size_t n) {
  const unsigned char *p;
  if (n > c->r->bytes.size - c->pos) return NULL;
  p = c->r->bytes.p + c->pos;
  c->pos += n;
  return p;
}

static int read_variable(Codec *c, Term *t, const Scope *scope, unsigned tag_no) {
  const unsigned char *p;
  Store *s = c->s;
  uint32_t n;
  Ref *e;
  t->kind = TERM_VAR;
  if (tag_no == 2) {
    e = c->edge;
    p = take(c, 32);
    if (!p || !e || e->in_type != c->in_type || e->target < 1 ||
        e->target >= c->slot->id || s->slots[e->target].profile != c->slot->profile ||
        memcmp(p, s->slots[e->target].old.digest, 32)) return 0;
    c->edge = e->next;
    t->name = s->slots[e->target].decl.name;
    return 1;
  }
  p = take(c, 4);
  if (!p) return 0;
  n = get32(p);
  if (!tag_no) {
    while (scope && n) {
      scope = scope->outer;
      n--;
    }
    if (!scope) return 0;
    t->name = scope->name;
    return 1;
  }
  if (!n || n > NAME_LIMIT || !(p = take(c, n)) || memchr(p, 0, n)) return 0;
  t->name = arena_strndup(&s->arena, (const char *)p, n);
  if (!t->name) return fault(s, "OOM", "no space for a fixed symbol");
  if (c->slot->profile == KERNEL) return kernel_reserved(t->name);
  return name_owner(&s->domain, t->name) != NULL;
}

static Term *read_term(Codec *c, const Scope *scope, unsigned depth) {
  Store *s = c->s;
  const unsigned char *p;
  unsigned code, line, col, width;
  Term *t;
  char name[24];
  Scope b;
  if (depth > STORE_DEPTH || c->r->sites.size - c->site < 12 ||
      ++s->nodes[c->slot->profile] > TERM_LIMIT) return NULL;
  p = c->r->sites.p + c->site;
  c->site += 12;
  line = get32(p);
  col = get32(p+4);
  width = get32(p+8);
  if (!line || !col || !width || line > SOURCE_MAX_BYTES+1 || col > SOURCE_MAX_BYTES ||
      width > SOURCE_MAX_BYTES+1-col) return NULL;
  p = take(c, 1);
  if (!p) return NULL;
  code = *p;
  t = space(s, sizeof *t);
  if (!t) return NULL;
  t->line = (int)line;
  t->col = (int)col;
  t->width = (int)width;
  switch (code) {
  case 0:
  case 1:
  case 2:
    return read_variable(c, t, scope, code) ? t : NULL;
  case 10: {
    size_t n;
    if (c->slot->profile != KERNEL || !(p = take(c, 4))) return NULL;
    n = get32(p);
    if (n > SOURCE_MAX_BYTES-2 || width != n+2 || !(p = take(c, n)) ||
        memchr(p, '"', n)) return NULL;
    t->kind = TERM_BYTES;
    t->literal.data = p;
    t->literal.size = n;
    return t;
  }
  case 3:
  case 4:
    p = take(c, 8);
    if (!p) return NULL;
    t->kind = code == 3 ? TERM_NAT : TERM_UNIV;
    t->nat = (uint64_t)get32(p)<<32 | get32(p+4);
    return t;
  case 5:
    t->kind = TERM_APP;
    t->left = read_term(c, scope, depth+1);
    if (!t->left) return NULL;
    t->right = read_term(c, scope, depth+1);
    break;
  case 6:
  case 7:
  case 8:
  case 9:
    t->kind = code == 8 ? TERM_PI : code == 9 ? TERM_SIGMA : TERM_LAM;
    if (code != 6) {
      t->left = read_term(c, scope, depth+1);
      if (!t->left) return NULL;
    }
    snprintf(name, sizeof name, "@%u", depth);
    t->name = arena_strndup(&s->arena, name, strlen(name));
    if (!t->name) return NULL;
    b.name = t->name;
    b.outer = scope;
    t->right = read_term(c, &b, depth+1);
    break;
  default:
    return NULL;
  }
  return t->right ? t : NULL;
}

int token_width(const Slot *slot, int line, int col) {
  const Blob *sites = slot->now.sites.size ? &slot->now.sites : &slot->old.sites;
  size_t pos;
  if (line == slot->decl.line && col == slot->decl.col) return 3;
  for (pos = 0; pos+12 <= sites->size; pos += 12) {
    const unsigned char *p = sites->p + pos;
    if (get32(p) == (unsigned)line && get32(p+4) == (unsigned)col) {
      unsigned width = get32(p+8);
      if (width && width <= SOURCE_MAX_BYTES) return (int)width;
    }
  }
  return 1;
}

int decode(Store *s, Slot *slot) {
  Record *r = &slot->old;
  Codec c = {s, slot, r, 1, r->first, 0, 0};
  const unsigned char *h = take(&c, RECORD_HEADER);
  if (!h || memcmp(h, "PTN", 3) || h[3] != RECORD_VERSION || h[4] != (unsigned)slot->profile ||
      get32(h+5) != RULES || get32(h+9) >= r->bytes.size-RECORD_HEADER)
    return invalid(s);
  r->type_end = RECORD_HEADER + get32(h+9);
  slot->decl.type = read_term(&c, NULL, 0);
  if (!slot->decl.type || c.pos != r->type_end) return invalid(s);
  c.in_type = 0;
  slot->decl.body = read_term(&c, NULL, 0);
  if (!slot->decl.body || c.pos != r->bytes.size ||
      c.site != r->sites.size || c.edge) return invalid(s);
  return 1;
}

/* Equal records can mention different slots with equal content. Do not
   reuse a closure with different global ordinals in the two contexts. */
int same_type(const Slot *slot) {
  const Record *a = &slot->old, *b = &slot->now;
  Ref *x = a->first, *y = b->first;
  if (a->type_end != b->type_end || !a->type_end ||
      memcmp(a->bytes.p, b->bytes.p, a->type_end)) return 0;
  while (x && x->in_type) {
    if (!y || !y->in_type || x->target != y->target) return 0;
    x = x->next;
    y = y->next;
  }
  return !y || !y->in_type;
}

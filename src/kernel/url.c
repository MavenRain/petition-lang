/* No locale, URL decoding, lookup or C string operation on an input. */
#include <string.h>
#include "kernel/url.h"

static const unsigned char prefix[] = "https://github.com/";

const char *url_suffix(UrlKind kind) {
  switch (kind) {
  case URL_BASE: return "";
  case URL_ISSUES: return "/issues";
  case URL_DISCUSSIONS: return "/discussions";
  case URL_PULLS: return "/pulls";
  }
  return NULL;
}

unsigned char url_fold(unsigned char c) {
  return (unsigned char)(c >= 'A' && c <= 'Z' ? c + ('a' - 'A') : c);
}

static int letter_digit(unsigned char c) {
  return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9');
}

typedef enum { START, WORD, DASH, INVALID } OwnerState;
typedef enum { INITIAL, SINGLE, DOUBLE, OTHER, DOT, G, GI, GIT, DEAD } RepoState;

static OwnerState owner_step(OwnerState s, unsigned char raw) {
  if (s == INVALID) return INVALID;
  if (letter_digit(url_fold(raw))) return WORD;
  return raw == '-' && s == WORD ? DASH : INVALID;
}

/* SINGLE and DOUBLE remember whole dot segments. All three dot
   states can also begin a final .git. */
static RepoState repo_step(RepoState s, unsigned char raw) {
  unsigned char c = url_fold(raw);
  if (s == DEAD) return DEAD;
  if (c == '.') return s == INITIAL ? SINGLE : s == SINGLE ? DOUBLE : DOT;
  if (!letter_digit(c) && c != '-' && c != '_') return DEAD;
  if ((s == SINGLE || s == DOUBLE || s == DOT) && c == 'g') return G;
  if (s == G && c == 'i') return GI;
  if (s == GI && c == 't') return GIT;
  return OTHER;
}

static int repo_final(RepoState s) {
  return s == OTHER || s == DOT || s == G || s == GI;
}

static int owner_field(const unsigned char *p, size_t n, unsigned char *result) {
  OwnerState state = START;
  size_t i;
  if (!n || n > OWNER_LIMIT) return 0;
  for (i = 0; i < n; i++) {
    state = owner_step(state, p[i]);
    result[i] = url_fold(p[i]);
  }
  return state == WORD;
}

static int repo_field(const unsigned char *p, size_t n, unsigned char *result) {
  RepoState state = INITIAL;
  size_t i;
  if (!n || n > REPO_LIMIT) return 0;
  for (i = 0; i < n; i++) {
    state = repo_step(state, p[i]);
    result[i] = url_fold(p[i]);
  }
  return repo_final(state);
}

int url_same(const Repository *a, const Repository *b) {
  return a->owner_size == b->owner_size && a->name_size == b->name_size &&
         a->owner_size <= OWNER_LIMIT && a->name_size <= REPO_LIMIT &&
         !memcmp(a->owner, b->owner, a->owner_size) && !memcmp(a->name, b->name, a->name_size);
}

typedef struct { size_t slash, tail; } Cuts;
typedef struct { size_t offset, size; } Span;
typedef struct { Span owner, name, suffix; } Layout;

/* The delimiter and the end of the repository determine both
   source fields. The caller has found the separating slash. */
static Layout ranges(Cuts c, size_t n) {
  Layout l;
  l.owner.offset = PREFIX_SIZE;
  l.owner.size = c.slash - PREFIX_SIZE;
  l.name.offset = c.slash + 1;
  l.name.size = c.tail - l.name.offset;
  l.suffix.offset = c.tail;
  l.suffix.size = n - c.tail;
  return l;
}

/* Construct the ranges without inspecting any payload byte. */
static size_t layout(Layout *l, size_t a, size_t b, UrlKind kind) {
  const char *suffix = url_suffix(kind);
  Cuts c;
  size_t n;
  if (!suffix || !a || a > OWNER_LIMIT || !b || b > REPO_LIMIT) return 0;
  c.slash = PREFIX_SIZE + a;
  c.tail = c.slash + 1 + b;
  n = c.tail + strlen(suffix);
  if (c.tail > BASE_LIMIT || n > LINK_LIMIT) return 0;
  *l = ranges(c, n);
  return n;
}

static Cuts split(const unsigned char *p, size_t n) {
  Cuts c;
  c.slash = PREFIX_SIZE;
  while (c.slash < n && p[c.slash] != '/') c.slash++;
  c.tail = c.slash < n ? c.slash + 1 : n;
  while (c.tail < n && p[c.tail] != '/') c.tail++;
  return c;
}

static UrlError suffix_check(const unsigned char *p, size_t n, UrlKind want) {
  unsigned i;
  if (want == URL_BASE) return n ? URL_BAD_SUFFIX : URL_OK;
  for (i = URL_ISSUES; i <= URL_PULLS; i++) {
    const char *s = url_suffix((UrlKind)i);
    if (n == strlen(s) && !memcmp(p, s, n))
      return (UrlKind)i == want ? URL_OK : URL_WRONG_KIND;
  }
  return URL_BAD_SUFFIX;
}

UrlError url_parse(const unsigned char *p, size_t n, UrlKind want,
                   const Repository *expected, Repository *out) {
  Repository r;
  Cuts c;
  Layout l;
  UrlError e;
  if (n > (want == URL_BASE ? BASE_LIMIT : LINK_LIMIT)) return URL_TOO_LONG;
  if (!p || n < PREFIX_SIZE || memcmp(p, prefix, PREFIX_SIZE)) return URL_BAD_PREFIX;
  c = split(p, n);
  if (c.slash == n) return URL_BAD_OWNER;
  l = ranges(c, n);
  memset(&r, 0, sizeof r);
  if (!owner_field(p+l.owner.offset, l.owner.size, r.owner)) return URL_BAD_OWNER;
  if (!repo_field(p+l.name.offset, l.name.size, r.name)) return URL_BAD_REPO;
  r.owner_size = (uint8_t)l.owner.size;
  r.name_size = (uint8_t)l.name.size;
  e = suffix_check(p+l.suffix.offset, l.suffix.size, want);
  if (e != URL_OK) return e;
  if (want != URL_BASE && (!expected || !url_same(&r, expected))) return URL_WRONG_REPO;
  *out = r;
  return URL_OK;
}

static unsigned char image(unsigned char x, UrlCase mode) {
  return mode == URL_CANONICAL ? url_fold(x) : x;
}

static void write_names(unsigned char *p, Layout l, UrlKind kind, UrlCase mode,
                        const unsigned char *owner, const unsigned char *name) {
  size_t i;
  memcpy(p, prefix, PREFIX_SIZE);
  for (i = 0; i < l.owner.size; i++) p[l.owner.offset+i] = image(owner[i], mode);
  p[l.name.offset-1] = '/';
  for (i = 0; i < l.name.size; i++) p[l.name.offset+i] = image(name[i], mode);
  memcpy(p+l.suffix.offset, url_suffix(kind), l.suffix.size);
}

size_t url_render(unsigned char *p, size_t cap, const Repository *r, UrlKind kind) {
  Layout l;
  size_t n = layout(&l, r->owner_size, r->name_size, kind);
  Repository check;
  if (!n || n > cap) return 0;
  if (!owner_field(r->owner, r->owner_size, check.owner) ||
      !repo_field(r->name, r->name_size, check.name) ||
      memcmp(check.owner, r->owner, r->owner_size) ||
      memcmp(check.name, r->name, r->name_size)) return 0;
  write_names(p, l, kind, URL_PRESERVE, r->owner, r->name);
  return n;
}

size_t url_spell(unsigned char *p, size_t cap, const Repository *r, UrlKind kind,
                 const unsigned char *base, size_t size, UrlCase mode) {
  Repository actual;
  Layout l;
  size_t n;
  if (size > BASE_LIMIT || (mode != URL_PRESERVE && mode != URL_CANONICAL)) return 0;
  n = layout(&l, r->owner_size, r->name_size, kind);
  if (!n || n > cap || l.suffix.offset != size ||
      url_parse(base, size, URL_BASE, NULL, &actual) != URL_OK ||
      !url_same(r, &actual)) return 0;
  write_names(p, l, kind, mode, base+l.owner.offset, base+l.name.offset);
  return n;
}

/* The specification automata use character sets and longest suffixes.
   Compare the implementation with them on the whole transition domain.
   A whole dot segment needs its own state until the next byte. */
static int in_set(unsigned char b, const char *set) {
  return b != 0 && strchr(set, b) != NULL;
}

static int transitions(void) {
  static const char letters[] = "abcdefghijklmnopqrstuvwxyz0123456789";
  static const char *const endings[] = {"", ".", "..", "*", ".", ".g", ".gi", ".git", "!"};
  static const int final[] = {0, 0, 0, 1, 1, 1, 1, 0, 0};
  unsigned x, i, preimages[256] = {0};
  if (INVALID != 3 || DEAD != 8) return 0;
  for (x = 0; x < 256; x++) {
    unsigned char raw = (unsigned char)x;
    unsigned char c = (unsigned char)(x >= 65 && x <= 90 ? x + 32 : x);
    int letter = in_set(c, letters);
    if (url_fold(raw) != c || url_fold(c) != c || image(raw, URL_PRESERVE) != raw ||
        image(raw, URL_CANONICAL) != c) return 0;
    preimages[c]++;
    for (i = START; i <= INVALID; i++) {
      OwnerState state = (OwnerState)i;
      OwnerState next = INVALID;
      if (i != INVALID && letter) next = WORD;
      if (i == WORD && c == '-') next = DASH;
      if (owner_step(state, raw) != next || owner_step(state, c) != next ||
          (raw == '/' && next != INVALID)) return 0;
    }
    for (i = INITIAL; i <= DEAD; i++) {
      RepoState state = (RepoState)i;
      RepoState next = DEAD;
      if (i != DEAD && (letter || in_set(c, "._-"))) {
        unsigned char tail[5];
        size_t n = strlen(endings[i]);
        memcpy(tail, endings[i], n);
        tail[n++] = c;
        next = OTHER;
        if (i == INITIAL && c == '.') next = SINGLE;
        else if (i == SINGLE && c == '.') next = DOUBLE;
        else {
          size_t j;
          for (j = 1; j <= 4 && j <= n; j++)
            if (!memcmp(tail+n-j, ".git", j)) next = (RepoState)(DOT+j-1);
        }
      }
      if (repo_final(state) != final[i] || repo_step(state, raw) != next ||
          repo_step(state, c) != next || (raw == '/' && next != DEAD)) return 0;
    }
  }
  for (x = 0; x < 256; x++) {
    unsigned count = x >= 65 && x <= 90 ? 0 : x >= 97 && x <= 122 ? 2 : 1;
    if (preimages[x] != count) return 0;
  }
  return 1;
}

/* Once the byte induction excludes '/', the two cuts depend only
   on the lengths. Two base-26 coordinates distinguish all 139 field
   positions. Check the same copy ranges in both directions. */
static unsigned char coordinate(unsigned pos, unsigned row) {
  return (unsigned char)('a' + (row ? pos / 26 : pos % 26));
}

static int check_layout(unsigned a, unsigned b, UrlKind kind, const char *suffix) {
  unsigned row, i;
  size_t slash = 19+a, end = 20+a+b, total = end + strlen(suffix);
  Layout l;
  size_t size = layout(&l, a, b, kind);
  /* These are the exact ranges of both copies for every possible
     field of each length. Only image can inspect a copied byte. */
  if (!size || size != total || end > BASE_LIMIT || total > LINK_LIMIT ||
      l.owner.offset != 19 || l.owner.size != a || l.name.offset != slash+1 ||
      l.name.size != b || l.suffix.offset != end || l.suffix.size != strlen(suffix))
    return 0;
  for (row = 0; row < 2; row++) {
    Repository r = {0}, back;
    unsigned char p[LINK_LIMIT];
    size_t n;
    Cuts c;
    r.owner_size = (uint8_t)a;
    r.name_size = (uint8_t)b;
    for (i = 0; i < a; i++) r.owner[i] = coordinate(i, row);
    for (i = 0; i < b; i++) r.name[i] = coordinate(OWNER_LIMIT+i, row);
    n = url_render(p, sizeof p, &r, kind);
    if (n != total || memcmp(p, "https://github.com/", 19) || p[slash] != '/' ||
        memcmp(p+19, r.owner, a) || memcmp(p+slash+1, r.name, b) ||
        memcmp(p+end, suffix, n-end)) return 0;
    c = split(p, n);
    if (c.slash != slash || c.tail != end ||
        url_parse(p, n, kind, &r, &back) != URL_OK || !url_same(&back, &r)) return 0;
  }
  return 1;
}

int url_prove(void) {
  static const char *const tails[] = {"", "/issues", "/discussions", "/pulls"};
  unsigned a, b, kind, want;
  if (sizeof prefix-1 != PREFIX_SIZE || PREFIX_SIZE != 19 ||
      OWNER_LIMIT != 39 || REPO_LIMIT != 100 || BASE_LIMIT != 159 ||
      LINK_LIMIT != 171 || OWNER_LIMIT + REPO_LIMIT > 26*26 || !transitions()) return 0;
  for (kind = 0; kind < 4; kind++) {
    const char *s = tails[kind];
    if (strcmp(url_suffix((UrlKind)kind), s)) return 0;
    for (want = 0; want < 4; want++) {
      UrlError e = want == kind ? URL_OK : !want || !kind ? URL_BAD_SUFFIX : URL_WRONG_KIND;
      if (suffix_check((const unsigned char *)s, strlen(s), (UrlKind)want) != e) return 0;
    }
    for (a = 1; a <= OWNER_LIMIT; a++)
      for (b = 1; b <= REPO_LIMIT; b++)
        if (!check_layout(a, b, (UrlKind)kind, s)) return 0;
  }
  return 1;
}

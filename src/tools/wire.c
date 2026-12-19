#include "tools/wire.h"

typedef struct {
  char *p, *end;
  Json *nodes;
  size_t used;
} Reader;

static int same(Slice a, Slice b) {
  return a.size == b.size && !memcmp(a.data,b.data,a.size);
}

const Json *member(const Json *object, const char *key) {
  const Json *v;
  Slice name = {key,strlen(key)};
  if (!object || object->kind != OBJECT) return NULL;
  for (v = object->first; v; v = v->next) if (same(v->key,name)) return v;
  return NULL;
}

int string_is(const Json *v, const char *s) {
  Slice value = {s,strlen(s)};
  return v && v->kind == STRING && same(v->text,value);
}

static void space(Reader *r) {
  while (r->p < r->end && (*r->p == ' ' || *r->p == '\t' ||
         *r->p == '\r' || *r->p == '\n')) r->p++;
}

static int eat(Reader *r, char c) {
  if (r->p == r->end || *r->p != c) return 0;
  r->p++;
  return 1;
}

static int word(Reader *r, const char *literal) {
  size_t n = strlen(literal);
  if (n > (size_t)(r->end-r->p) || memcmp(r->p,literal,n)) return 0;
  r->p += n;
  return 1;
}

static int hex4(Reader *r, unsigned *out) {
  unsigned i, n = 0;
  if (r->end-r->p < 4) return 0;
  for (i = 0; i < 4; i++) {
    int c = *r->p++;
    n *= 16;
    if (c >= '0' && c <= '9') n += c-'0';
    else if (c >= 'a' && c <= 'f') n += c-'a'+10;
    else if (c >= 'A' && c <= 'F') n += c-'A'+10;
    else return 0;
  }
  *out = n;
  return 1;
}

static int unicode(Reader *r, char **dst) {
  unsigned u, lo;
  char *q = *dst;
  if (!hex4(r,&u)) return 0;
  if (u >= 0xd800 && u <= 0xdbff) {
    if (!word(r,"\\u") || !hex4(r,&lo) || lo < 0xdc00 || lo > 0xdfff) return 0;
    u = 0x10000 + ((u-0xd800) << 10) + lo-0xdc00;
  } else if (u >= 0xdc00 && u <= 0xdfff) return 0;
  if (u < 0x80) *q++ = (char)u;
  else {
    if (u < 0x800) *q++ = (char)(0xc0 | (u >> 6));
    else {
      if (u < 0x10000) *q++ = (char)(0xe0 | (u >> 12));
      else {
        *q++ = (char)(0xf0 | (u >> 18));
        *q++ = (char)(0x80 | ((u >> 12) & 63));
      }
      *q++ = (char)(0x80 | ((u >> 6) & 63));
    }
    *q++ = (char)(0x80 | (u & 63));
  }
  *dst = q;
  return 1;
}

static int string(Reader *r, Slice *out) {
  static const char letters[] = "\"\\/bfnrt";
  static const char codes[] = "\"\\/\b\f\n\r\t";
  char *start, *q;
  if (!eat(r,'"')) return 0;
  q = start = r->p;
  while (r->p < r->end) {
    if (eat(r,'"')) {
      out->data = start;
      out->size = (size_t)(q-start);
      return 1;
    }
    if (eat(r,'\\')) {
      if (eat(r,'u')) {
        if (!unicode(r,&q)) return 0;
      } else {
        const char *p;
        if (r->p == r->end || !*r->p) return 0;
        p = strchr(letters,*r->p++);
        if (!p) return 0;
        *q++ = codes[p-letters];
      }
    } else {
      size_t n;
      if ((unsigned char)*r->p < 32) return 0;
      n = utf8_width((const unsigned char *)r->p,(size_t)(r->end-r->p));
      if (!n) return 0;
      memmove(q,r->p,n);
      q += n;
      r->p += n;
    }
  }
  return 0;
}

static int digits(Reader *r) {
  char *start = r->p;
  while (r->p < r->end && *r->p >= '0' && *r->p <= '9') r->p++;
  return r->p != start;
}

static int number(Reader *r, Json *v) {
  char *start = r->p;
  eat(r,'-');
  if (!eat(r,'0') && !digits(r)) return 0;
  v->kind = INTEGER;
  if (eat(r,'.')) {
    v->kind = OTHER;
    if (!digits(r)) return 0;
  }
  if (eat(r,'E') || eat(r,'e')) {
    v->kind = OTHER;
    if (!eat(r,'-')) eat(r,'+');
    if (!digits(r)) return 0;
  }
  v->text.data = start;
  v->text.size = (size_t)(r->p-start);
  return 1;
}

static Json *value(Reader *r, unsigned depth);

static int children(Reader *r, Json *v, unsigned depth) {
  int object = v->kind == OBJECT;
  char close = object ? '}' : ']';
  Json **tail = &v->first;
  size_t count = 0;
  space(r);
  if (eat(r,close)) return 1;
  do {
    Slice name = {NULL,0};
    Json *item;
    space(r);
    if (object) {
      if (++count > 256 || !string(r,&name)) return 0;
      for (item = v->first; item; item = item->next)
        if (same(item->key,name)) return 0;
      space(r);
      if (!eat(r,':')) return 0;
    }
    item = value(r,depth+1);
    if (!item) return 0;
    item->key = name;
    *tail = item;
    tail = &item->next;
    space(r);
  } while (eat(r,','));
  return eat(r,close);
}

static Json *value(Reader *r, unsigned depth) {
  Json *v;
  space(r);
  if (depth > REQUEST_DEPTH || r->used == REQUEST_NODES || r->p == r->end) return NULL;
  v = &r->nodes[r->used++];
  memset(v,0,sizeof *v);
  if (*r->p == '{' || *r->p == '[') {
    v->kind = *r->p++ == '{' ? OBJECT : ARRAY;
    return children(r,v,depth) ? v : NULL;
  }
  if (*r->p == '"') {
    v->kind = STRING;
    return string(r,&v->text) ? v : NULL;
  }
  if (word(r,"true") || word(r,"false") || word(r,"null")) {
    v->kind = OTHER;
    return v;
  }
  return number(r,v) ? v : NULL;
}

Json *request_json(char *frame, size_t len, Json *nodes) {
  Reader r = {frame,frame+len,nodes,0};
  Json *v = value(&r,1);
  space(&r);
  return r.p == r.end ? v : NULL;
}

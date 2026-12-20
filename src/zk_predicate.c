/* Public conditions operate on the returned bytes, never on a row number.
   Bind the complete condition, even if two conditions accept the same rows. */
#include "zk_internal.h"

static int equal(const LookupOutput *a, const LookupOutput *b) {
  return a->length == b->length && !memcmp(a->bytes,b->bytes,a->length);
}

/* Only called after z_policy validates the caller's predicate. */
int z_matches(const ZkPredicate *p, const LookupOutput *row) {
  const LookupOutput *pattern = &p->as.pattern;
  unsigned i, n = row->length;
  switch (p->kind) {
    case ZK_EMPTY: return !n;
    case ZK_NONEMPTY: return n != 0;
    case ZK_LENGTH: return n >= p->as.length.min && n <= p->as.length.max;
    case ZK_PREFIX:
      return n >= pattern->length && !memcmp(row->bytes,pattern->bytes,pattern->length);
    case ZK_SUFFIX:
      return n >= pattern->length &&
             !memcmp(row->bytes+n-pattern->length,pattern->bytes,pattern->length);
    case ZK_CONTAINS:
      for (i = 0; i+pattern->length <= n; i++)
        if (!memcmp(row->bytes+i,pattern->bytes,pattern->length)) return 1;
      return 0;
    case ZK_ONE_OF:
      for (i = 0; i < p->as.set.count; i++)
        if (equal(row,p->as.set.values+i)) return 1;
      return 0;
  }
  return 0;
}

static void put_value(uint8_t *buf, size_t *size, const LookupOutput *v) {
  buf[(*size)++] = v->length;
  memcpy(buf+*size,v->bytes,v->length);
  *size += v->length;
}

int z_policy(StarkDigest *out, const ZkPredicate *p) {
  uint8_t kind, bytes[LOOKUP_ROWS*(1+LOOKUP_BOUND)];
  size_t n = 0;
  unsigned i, j;
  if (!p) return 0;
  switch (p->kind) {
    case ZK_EMPTY: case ZK_NONEMPTY: break;
    case ZK_LENGTH:
      if (p->as.length.min > p->as.length.max || p->as.length.max > LOOKUP_BOUND) return 0;
      bytes[n++] = p->as.length.min;
      bytes[n++] = p->as.length.max;
      break;
    case ZK_PREFIX: case ZK_SUFFIX: case ZK_CONTAINS:
      if (!p->as.pattern.length || p->as.pattern.length > LOOKUP_BOUND) return 0;
      put_value(bytes,&n,&p->as.pattern);
      break;
    case ZK_ONE_OF:
      if (!p->as.set.count || p->as.set.count > LOOKUP_ROWS) return 0;
      for (i = 0; i < p->as.set.count; i++) {
        const LookupOutput *v = p->as.set.values+i;
        if (v->length > LOOKUP_BOUND) return 0;
        for (j = 0; j < i; j++) if (equal(v,p->as.set.values+j)) return 0;
        put_value(bytes,&n,v);
      }
      break;
    default: return 0;
  }
  kind = (uint8_t)p->kind;
  if (out) sp_hash(out,Z_POLICY,&kind,1,bytes,n);
  return 1;
}

static int number(const char *text, size_t n, uint8_t *value) {
  size_t i;
  unsigned v = 0;
  if (!n || n > 2 || (n > 1 && *text == '0')) return 0;
  for (i = 0; i < n; i++) {
    if (text[i] < '0' || text[i] > '9') return 0;
    v = 10*v+(unsigned)(text[i]-'0');
  }
  if (v > LOOKUP_BOUND) return 0;
  *value = (uint8_t)v;
  return 1;
}

static int pattern(const char *text, size_t n, LookupOutput *v) {
  if (!n || n > 2*LOOKUP_BOUND ||
      !lookup_hex((const uint8_t *)text,n,v->bytes,LOOKUP_BOUND)) return 0;
  v->length = (uint8_t)(n/2);
  return 1;
}

ZkError zk_parse_predicate(const char *text, ZkPredicate *out) {
  ZkPredicate p;
  const char *s, *end;
  memset(&p,0,sizeof p);
  if (!out) return ZK_PREDICATE;
  memset(out,0,sizeof *out);
  if (!text) return ZK_PREDICATE;
  if (!strcmp(text,"empty")) p.kind = ZK_EMPTY;
  else if (!strcmp(text,"nonempty")) p.kind = ZK_NONEMPTY;
  else if (!strncmp(text,"length=",7)) {
    p.kind = ZK_LENGTH;
    s = text+7;
    end = strstr(s,"..");
    if (!end || !number(s,(size_t)(end-s),&p.as.length.min) ||
        !number(end+2,strlen(end+2),&p.as.length.max)) return ZK_PREDICATE;
  } else if (!strncmp(text,"one-of=",7)) {
    p.kind = ZK_ONE_OF;
    p.as.set.count = 0;
    s = text+7;
    for (;;) {
      size_t n;
      LookupOutput *v;
      if (p.as.set.count >= LOOKUP_ROWS) return ZK_PREDICATE;
      v = &p.as.set.values[p.as.set.count++];
      end = strchr(s,',');
      n = end ? (size_t)(end-s) : strlen(s);
      if (n == 5 && !memcmp(s,"empty",5)) v->length = 0;
      else if (!pattern(s,n,v)) return ZK_PREDICATE;
      if (!end) break;
      s = end+1;
    }
  } else {
    if (!strncmp(text,"prefix=",7)) p.kind = ZK_PREFIX;
    else if (!strncmp(text,"suffix=",7)) p.kind = ZK_SUFFIX;
    else if (!strncmp(text,"contains=",9)) p.kind = ZK_CONTAINS;
    else return ZK_PREDICATE;
    s = text+(p.kind == ZK_CONTAINS ? 9 : 7);
    if (!pattern(s,strlen(s),&p.as.pattern)) return ZK_PREDICATE;
  }
  if (!z_policy(NULL,&p)) return ZK_PREDICATE;
  *out = p;
  return ZK_OK;
}

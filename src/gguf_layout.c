/* A bounded GGUF v3 parser. Parse original records in both files.
   The caller supplies the original counts and the requested extensions
   when reading an output. No header field can create a route. */
#include "gguf_internal.h"

typedef struct {
  GgufBytes input;
  size_t pos, limit, maximum;
  unsigned id;
  GgufError *error;
} Cursor;

static int bad(Cursor *s, const char *code, size_t pos) {
  return gguf_fail(s->error,code,pos,s->id);
}

static int take(Cursor *s, size_t n, const uint8_t **p) {
  if (n > s->limit-s->pos) return bad(s,"G_SIZE",s->pos);
  if (n > s->input.size-s->pos) return bad(s,"G_TRUNCATED",s->pos);
  *p = s->input.data+s->pos;
  s->pos += n;
  return 1;
}

static int word(Cursor *s, unsigned bytes, uint64_t *value) {
  const uint8_t *p;
  uint64_t x = 0;
  if (!take(s,bytes,&p)) return 0;
  /* All callers use 1, 4 or 8 bytes. */
  while (bytes) x = (x << 8) | p[--bytes];
  *value = x;
  return 1;
}

static int exact(Cursor *s, unsigned bytes, uint64_t wanted, const char *code) {
  uint64_t value;
  size_t pos = s->pos;
  return word(s,bytes,&value) && (value == wanted || bad(s,code,pos));
}

static int valid_name(const uint8_t *p, size_t n) {
  size_t i;
  if (!n || n >= G_NAME_CAP || p[0] < 'a' || p[0] > 'z' || p[n-1] == '.') return 0;
  for (i = 1; i < n; i++) {
    unsigned c = p[i];
    if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_') continue;
    if (c != '.' || p[i-1] == '.') return 0;
  }
  return 1;
}

static int read_name(Cursor *s, char name[G_NAME_CAP], int base) {
  uint64_t n;
  const uint8_t *p;
  size_t pos = s->pos;
  if (!word(s,8,&n)) return 0;
  if (!n || n >= G_NAME_CAP) return bad(s,"G_NAME",pos);
  if (!take(s,(size_t)n,&p)) return 0;
  if (!valid_name(p,(size_t)n)) return bad(s,"G_NAME",pos);
  memcpy(name,p,(size_t)n);
  name[n] = 0;
  if (base && (!strcmp(name,"petition") || !strncmp(name,"petition.",9)))
    return bad(s,"G_RESERVED",pos);
  return 1;
}

static int scalar(Cursor *s, unsigned type, int architecture) {
  const uint8_t *p;
  uint64_t n;
  size_t i, pos = s->pos;
  if (type == 8) {
    if (!word(s,8,&n)) return 0;
    if (!n || n > 4096) return bad(s,"G_STRING",pos);
    if (!take(s,(size_t)n,&p)) return 0;
    for (i = 0; i < n; i++)
      if (p[i] < 32 || p[i] > 126) return bad(s,"G_STRING",pos+8+i);
    if (architecture && !valid_name(p,(size_t)n)) return bad(s,"G_NAME",pos);
    return 1;
  }
  if (!word(s,type == 4 ? 4 : 1,&n)) return 0;
  return type != 7 || n <= 1 || bad(s,"G_BOOL",pos);
}

static int scalar_type(uint64_t type) {
  return type == 0 || type == 4 || type == 7 || type == 8;
}

static int original_field(Cursor *s, const char *name, unsigned *alignment, int *seen) {
  uint64_t type, n;
  size_t pos = s->pos;
  unsigned i;
  int architecture = !strcmp(name,"general.architecture");
  if (!word(s,4,&type)) return 0;
  if (architecture || !strcmp(name,"general.name") || !strcmp(name,"general.description")) {
    if (type != 8) return bad(s,"G_TYPE",pos);
    if (architecture) *seen = 1;
    return scalar(s,8,architecture);
  }
  if (!strcmp(name,"general.alignment")) {
    if (type != 4) return bad(s,"G_TYPE",pos);
    if (!word(s,4,&n)) return 0;
    if (n != 32 && n != 64 && n != 128 && n != 256) return bad(s,"G_ALIGN",pos+4);
    *alignment = (unsigned)n;
    return 1;
  }
  if (strncmp(name,"fixture.",8)) return bad(s,"G_KEY",pos-8-strlen(name));
  if (scalar_type(type)) return scalar(s,(unsigned)type,0);
  if (type != 9) return bad(s,"G_TYPE",pos);
  if (!word(s,4,&type)) return 0;
  if (!scalar_type(type)) return bad(s,"G_TYPE",pos+4);
  if (!word(s,8,&n)) return 0;
  if (!n || n > 4096) return bad(s,"G_COUNT",pos+8);
  for (i = 0; i < n; i++)
    if (!scalar(s,(unsigned)type,0)) return 0;
  return 1;
}

static int array_header(Cursor *s, unsigned type, size_t n, const char *code) {
  return exact(s,4,9,"G_TYPE") && exact(s,4,type,"G_TYPE") && exact(s,8,n,code);
}

static int addition(Cursor *s, GgufLayout *out, const GgufRequest *req,
                    const char *key, unsigned number, size_t start) {
  char name[G_NAME_CAP];
  const uint8_t *p;
  const GgufRoute *entry;
  size_t n;
  unsigned i;
  int certificate;
  if (number == 0) {
    if (strcmp(key,"petition.version")) return bad(s,"G_ROUTE",start);
    return exact(s,4,4,"G_TYPE") && exact(s,4,1,"G_VERSION");
  }
  if (number == 1) {
    if (strcmp(key,"petition.base")) return bad(s,"G_ROUTE",start);
    if (!array_header(s,0,32,"G_BASE")) return 0;
    out->digest = s->pos;
    return take(s,32,&p);
  }
  if (number == 2) {
    if (strcmp(key,"petition.routes")) return bad(s,"G_ROUTE",start);
    if (!array_header(s,4,req->count,"G_ROUTE")) return 0;
    for (i = 0; i < req->count; i++) {
      s->id = req->entries[i].id;
      if (!exact(s,4,s->id,"G_ROUTE")) return 0;
    }
    return 1;
  }
  i = (number-3)/2;
  certificate = (number-3)%2;
  entry = &req->entries[i];
  s->id = entry->id;
  if (!gguf_name(name,s->id,certificate ? "certificate" : "binding") || strcmp(name,key))
    return bad(s,"G_ROUTE",start);
  n = certificate ? entry->certificate.size : GGUF_BINDING+gguf_prefix(entry);
  if (!array_header(s,0,n,"G_BINDING")) return 0;
  if (certificate) out->cert[i] = s->pos;
  else out->binding[i] = s->pos;
  return take(s,n,&p);
}

static int metadata(Cursor *s, GgufLayout *out, unsigned original, const GgufRequest *req) {
  unsigned i, j;
  int seen = 0;
  out->alignment = 32;
  for (i = 0; i < out->keys; i++) {
    char *key = out->key[i];
    size_t start = s->pos;
    s->id = i >= original+3 ? req->entries[(i-original-3)/2].id : 0;
    if (!read_name(s,key,i < original)) return 0;
    for (j = 0; j < i; j++)
      if (!strcmp(out->key[j],key)) return bad(s,"G_DUPLICATE",start);
    if (i < original) {
      if (!original_field(s,key,&out->alignment,&seen)) return 0;
    } else if (!addition(s,out,req,key,i-original,start)) return 0;
  }
  if (!seen) return bad(s,"G_KEY",G_HEADER);
  out->metadata = s->pos;
  return 1;
}

static int extent(Cursor *s, GgufTensor *d) {
  unsigned block, width, j;
  size_t n;
  switch (d->type) {
  case 0: block = 1; width = 4; break;
  case 1: block = 1; width = 2; break;
  case 2: block = 32; width = 18; break;
  case 8: block = 32; width = 34; break;
  case 24: block = 1; width = 1; break;
  default: return bad(s,"G_TYPE",s->pos-4);
  }
  if (d->dim[0]%block) return bad(s,"G_SHAPE",d->start);
  n = d->dim[0]/block;
  if (n > s->maximum/width) return bad(s,"G_SIZE",d->start);
  n *= width;
  for (j = 1; j < d->rank; j++) {
    if (d->dim[j] > s->maximum/n) return bad(s,"G_SIZE",d->start);
    n *= d->dim[j];
  }
  d->length = n;
  return 1;
}

static int directory(Cursor *s, GgufLayout *out, unsigned original, const GgufRequest *req) {
  unsigned i, j;
  size_t next = 0;
  for (i = 0; i < out->tensors; i++) {
    GgufTensor *d = out->tensor+i;
    const GgufRoute *r = i < original ? NULL : &req->entries[(i-original)/ROM_TENSORS];
    uint64_t x;
    size_t gap;
    s->id = r ? r->id : 0;
    d->start = s->pos;
    if (!read_name(s,d->name,!r)) return 0;
    for (j = 0; j < i; j++)
      if (!strcmp(out->tensor[j].name,d->name)) return bad(s,"G_DUPLICATE",d->start);
    for (j = 0; j < out->keys; j++)
      if (!strcmp(out->key[j],d->name)) return bad(s,"G_DUPLICATE",d->start);
    if (!word(s,4,&x)) return 0;
    if (!x || x > 4) return bad(s,"G_SHAPE",s->pos-4);
    d->rank = (uint32_t)x;
    for (j = 0; j < d->rank; j++) {
      if (!word(s,8,&x)) return 0;
      if (!x || x > 65536) return bad(s,"G_SHAPE",s->pos-8);
      d->dim[j] = (uint32_t)x;
    }
    if (!word(s,4,&x)) return 0;
    d->type = (uint32_t)x;
    if (!extent(s,d)) return 0;
    if (r) {
      Tensor id = (Tensor)(1+(i-original)%ROM_TENSORS);
      DenseShape shape = dense_shape(r->program.table,id);
      char name[G_NAME_CAP];
      if (!gguf_name(name,r->id,shape.name) || strcmp(name,d->name) ||
          d->rank != 2 || d->dim[0] != shape.cols || d->dim[1] != shape.rows || d->type != 24)
        return bad(s,"G_TENSOR",d->start);
    }
    if (!exact(s,8,next,"G_OFFSET")) return 0;
    d->offset = next;
    if (d->length > s->maximum-next) return bad(s,"G_SIZE",d->start);
    next += d->length;
    gap = gguf_pad(next,out->alignment);
    if (gap > s->maximum-next) return bad(s,"G_SIZE",d->start);
    next += gap;
  }
  out->directory = s->pos;
  out->length = next;
  return 1;
}

static int zeros(Cursor *s, size_t n) {
  const uint8_t *p;
  size_t start = s->pos, i;
  if (!take(s,n,&p)) return 0;
  for (i = 0; i < n; i++) if (p[i]) return bad(s,"G_PADDING",start+i);
  return 1;
}

static int payload(Cursor *s, GgufLayout *out, unsigned original, const GgufRequest *req) {
  unsigned i;
  s->id = 0;
  if (!zeros(s,gguf_pad(s->pos,out->alignment))) return 0;
  out->data = s->pos;
  s->limit = s->maximum;
  if (out->length > s->limit-s->pos) return bad(s,"G_SIZE",s->pos);
  if (out->length > s->input.size-s->pos) return bad(s,"G_TRUNCATED",s->input.size);
  if (out->length != s->input.size-s->pos) return bad(s,"G_TRAILING",s->pos+out->length);
  for (i = 0; i < out->tensors; i++) {
    const uint8_t *p;
    s->id = i < original ? 0 : req->entries[(i-original)/ROM_TENSORS].id;
    if (!take(s,out->tensor[i].length,&p) || !zeros(s,gguf_pad(s->pos,out->alignment))) return 0;
  }
  return 1;
}

int gguf_layout(GgufBytes input, const GgufLayout *original,
                const GgufRequest *req, GgufLayout *out, GgufError *error) {
  Cursor s;
  uint64_t n, k;
  unsigned old_keys, old_tensors;
  const uint8_t *p;
  memset(out,0,sizeof *out);
  s.input = input;
  s.pos = 0;
  s.id = 0;
  s.limit = original ? G_LAST : G_FIRST;
  s.maximum = original ? GGUF_FILE_LIMIT : GGUF_BASE_LIMIT;
  s.error = error;
  if (!input.data || input.size > s.maximum) return bad(&s,"G_SIZE",0);
  if (!take(&s,4,&p)) return 0;
  if (memcmp(p,"GGUF",4)) return bad(&s,"G_FORMAT",0);
  if (!exact(&s,4,3,"G_VERSION") || !word(&s,8,&n) || !word(&s,8,&k)) return 0;
  if (original) {
    old_keys = original->keys;
    old_tensors = original->tensors;
    if (n != old_tensors+ROM_TENSORS*req->count) return bad(&s,"G_ROUTE",8);
    if (k != old_keys+3+2*req->count) return bad(&s,"G_ROUTE",16);
  } else {
    if (!n || n > G_ORIGINAL_MAX) return bad(&s,"G_COUNT",8);
    if (!k || k > G_ORIGINAL_MAX) return bad(&s,"G_COUNT",16);
    old_keys = (unsigned)k;
    old_tensors = (unsigned)n;
  }
  out->keys = (unsigned)k;
  out->tensors = (unsigned)n;
  return metadata(&s,out,old_keys,req) && directory(&s,out,old_tensors,req) &&
         payload(&s,out,old_tensors,req);
}

int gguf_base(GgufBytes input, GgufError *error) {
  GgufLayout layout;
  memset(error,0,sizeof *error);
  return gguf_layout(input,NULL,NULL,&layout,error);
}

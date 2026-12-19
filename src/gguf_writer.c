/* Construct the proposed bytes. No publication or verification here. */
#include "gguf_internal.h"

typedef struct {
  uint8_t *p;
  size_t pos, limit;
} Output;

static int write_bytes(Output *o, const void *bytes, size_t size) {
  if (size > o->limit-o->pos) return 0;
  if (bytes) memcpy(o->p+o->pos,bytes,size);
  else memset(o->p+o->pos,0,size);
  o->pos += size;
  return 1;
}

static int number(Output *o, size_t x, unsigned bytes) {
  unsigned i;
  if (bytes > o->limit-o->pos) return 0;
  for (i = 0; i < bytes; i++, x >>= 8) o->p[o->pos++] = (uint8_t)x;
  return !x;
}

static int string(Output *o, const char *name) {
  size_t n = strlen(name);
  return n < G_NAME_CAP && number(o,n,8) && write_bytes(o,name,n);
}

static int array(Output *o, const char *key, unsigned type, size_t n) {
  return string(o,key) && number(o,9,4) && number(o,type,4) && number(o,n,8);
}

static int pad(Output *o, unsigned alignment) {
  return write_bytes(o,NULL,gguf_pad(o->pos,alignment));
}

/* The supported hosts use flat byte addresses. Subtract only the
   smaller address. Neither test needs the end of a range. */
static int intersects(const void *left, size_t n, const void *right, size_t m) {
  uintptr_t a = (uintptr_t)left, b = (uintptr_t)right;
  return n && m && (a <= b ? b-a < n : a-b < m);
}

static int separate(const void *out, size_t n, GgufBytes base,
                    const GgufRequest *req, GgufError *error) {
  unsigned i;
  if (!out || intersects(out,n,base.data,base.size) || intersects(out,n,req,sizeof *req))
    return gguf_fail(error,"G_DEST",0,0);
  for (i = 0; i < req->count; i++) {
    const GgufRoute *r = req->entries+i;
    if (intersects(out,n,r->program.table,sizeof *r->program.table) ||
        intersects(out,n,r->weights.data,r->weights.size) ||
        intersects(out,n,r->certificate.data,r->certificate.size) ||
        (r->registered && intersects(out,n,r->registered,sizeof *r->registered)))
      return gguf_fail(error,"G_DEST",0,r->id);
  }
  return 1;
}

static int make_bindings(GgufBytes base, const GgufRequest *req,
                         GgufBinding *out, GgufError *error) {
  uint8_t hash[32], matrix[DENSE_LIMIT];
  unsigned i, j;
  store_digest(base.data,base.size,hash);
  for (i = 0; i < req->count; i++) {
    const GgufRoute *r = req->entries+i;
    uint8_t *info = out[i].bytes;
    size_t at = gguf_prefix(r);
    memcpy(info,"PTG1\1",5);
    info[5] = (uint8_t)r->id;
    info[6] = (uint8_t)r->slot;
    info[7] = (uint8_t)(r->slot >> 8);
    memcpy(info+8,hash,32);
    store_digest(r->weights.data,r->weights.size,info+40);
    store_digest(r->certificate.data,r->certificate.size,info+72);
    for (j = 0; j < ROM_TENSORS; j++) {
      Tensor id = (Tensor)(j+1);
      DenseShape s = dense_shape(r->program.table,id);
      size_t n = s.rows*s.cols;
      if (at > r->weights.size || s.packed > r->weights.size-at || n > sizeof matrix ||
          !dense_expand(r->program.table,id,r->weights.data+at,s.packed,matrix,n))
        return gguf_fail(error,"G_TENSOR",at,r->id);
      store_digest(matrix,n,info+104+32*j);
      at += s.packed;
    }
    if (at != r->weights.size) return gguf_fail(error,"G_TENSOR",at,r->id);
    if (r->registered && memcmp(info,r->registered->bytes,GGUF_BINDING))
      return gguf_fail(error,"STORE_ROUTE",0,r->id);
  }
  return 1;
}

int gguf_bindings(GgufBytes base, const GgufRequest *req,
                  GgufBinding out[GGUF_ROUTES], GgufError *error) {
  memset(error,0,sizeof *error);
  return gguf_request(req,error) && gguf_base(base,error) &&
         separate(out,GGUF_ROUTES*sizeof *out,base,req,error) &&
         make_bindings(base,req,out,error);
}

static int metadata(Output *o, const GgufRequest *req, const GgufBinding *b) {
  unsigned i;
  if (!string(o,"petition.version") || !number(o,4,4) || !number(o,1,4) ||
      !array(o,"petition.base",0,32) || !write_bytes(o,b->bytes+8,32) ||
      !array(o,"petition.routes",4,req->count)) return 0;
  for (i = 0; i < req->count; i++)
    if (!number(o,req->entries[i].id,4)) return 0;
  for (i = 0; i < req->count; i++) {
    char key[G_NAME_CAP];
    const GgufRoute *r = req->entries+i;
    size_t prefix = gguf_prefix(r);
    if (!gguf_name(key,r->id,"binding") || !array(o,key,0,GGUF_BINDING+prefix) ||
        !write_bytes(o,b[i].bytes,GGUF_BINDING) || !write_bytes(o,r->weights.data,prefix) ||
        !gguf_name(key,r->id,"certificate") || !array(o,key,0,r->certificate.size) ||
        !write_bytes(o,r->certificate.data,r->certificate.size)) return 0;
  }
  return 1;
}

static int directory(Output *o, const GgufLayout *a, const GgufRequest *req) {
  size_t offset = a->length;
  unsigned i, j;
  for (i = 0; i < req->count; i++) {
    const GgufRoute *r = req->entries+i;
    for (j = 1; j <= ROM_TENSORS; j++) {
      char name[G_NAME_CAP];
      DenseShape s = dense_shape(r->program.table,(Tensor)j);
      size_t n = s.rows*s.cols, gap;
      if (!gguf_name(name,r->id,s.name) || !string(o,name) || !number(o,2,4) ||
          !number(o,s.cols,8) || !number(o,s.rows,8) || !number(o,24,4) ||
          !number(o,offset,8)) return 0;
      if (n > GGUF_FILE_LIMIT-offset) return 0;
      offset += n;
      gap = gguf_pad(offset,a->alignment);
      if (gap > GGUF_FILE_LIMIT-offset) return 0;
      offset += gap;
    }
  }
  return pad(o,a->alignment);
}

static int payload(Output *o, const GgufLayout *a, const GgufRequest *req) {
  unsigned i, j;
  for (i = 0; i < req->count; i++) {
    const GgufRoute *r = req->entries+i;
    size_t at = gguf_prefix(r);
    for (j = 1; j <= ROM_TENSORS; j++) {
      DenseShape s = dense_shape(r->program.table,(Tensor)j);
      size_t n = s.rows*s.cols;
      if (at > r->weights.size || s.packed > r->weights.size-at || n > o->limit-o->pos ||
          !dense_expand(r->program.table,(Tensor)j,r->weights.data+at,s.packed,o->p+o->pos,n))
        return 0;
      o->pos += n;
      at += s.packed;
      if (!pad(o,a->alignment)) return 0;
    }
    if (at != r->weights.size) return 0;
  }
  return 1;
}

int gguf_encode(GgufBytes base, const GgufRequest *req, uint8_t *out,
                size_t capacity, size_t *size, GgufError *error) {
  GgufLayout a;
  GgufBinding b[GGUF_ROUTES];
  Output o = {out,0,capacity < G_LAST ? capacity : G_LAST};
  memset(error,0,sizeof *error);
  *size = 0;
  if (!out || out == base.data) return gguf_fail(error,"G_DEST",0,0);
  if (!gguf_request(req,error) || !gguf_layout(base,NULL,NULL,&a,error) ||
      !separate(out,capacity,base,req,error) ||
      !make_bindings(base,req,b,error)) return 0;
  /* make_bindings has refused each weight extent and expansion with
     G_TENSOR, and gguf_request bounds each name, so only the output
     capacity or the file limit can fail below. */
  if (!write_bytes(&o,base.data,8) || !number(&o,a.tensors+ROM_TENSORS*req->count,8) ||
      !number(&o,a.keys+3+2*req->count,8) ||
      !write_bytes(&o,base.data+G_HEADER,a.metadata-G_HEADER) || !metadata(&o,req,b) ||
      !write_bytes(&o,base.data+a.metadata,a.directory-a.metadata) || !directory(&o,&a,req))
    return gguf_fail(error,"G_SIZE",o.pos,0);
  o.limit = capacity < GGUF_FILE_LIMIT ? capacity : GGUF_FILE_LIMIT;
  if (!write_bytes(&o,base.data+a.data,a.length) || !payload(&o,&a,req))
    return gguf_fail(error,"G_SIZE",o.pos,0);
  *size = o.pos;
  return 1;
}

/* Dedicated profile 1 loader. No writer, store query, source parser
   or model runner is needed here. Rebuild each packed block from the
   selected file, including every occupied zero and stop column. */
#include "gguf_internal.h"

int gguf_request(const GgufRequest *q, GgufError *error) {
  unsigned i, j;
  if (!q || !q->count || q->count > GGUF_ROUTES) return gguf_fail(error,"G_ROUTE",0,0);
  for (i = 0; i < q->count; i++) {
    const GgufRoute *r = q->entries+i;
    if (!r->id || r->id > UINT8_MAX || (i && r->id <= q->entries[i-1].id) ||
        !r->slot || r->slot > GGUF_SLOT_MAX) return gguf_fail(error,"G_ROUTE",0,r->id);
    if (!!r->registered != !!q->entries[0].registered)
      return gguf_fail(error,"STORE_ROUTE",0,r->id);
    for (j = 0; j < i; j++)
      if (r->slot == q->entries[j].slot) return gguf_fail(error,"G_ROUTE",0,r->id);
  }
  for (i = 0; i < q->count; i++) {
    const GgufRoute *r = q->entries+i;
    RomError e = rom_check(&r->program,r->weights.data,r->weights.size,
                           r->certificate.data,r->certificate.size);
    if (e != ROM_OK) return gguf_fail(error,rom_code(e),0,r->id);
  }
  return 1;
}

static int same_digest(const uint8_t *p, size_t n, const uint8_t *expected) {
  uint8_t digest[32];
  store_digest(p,n,digest);
  return !memcmp(digest,expected,32);
}

/* Compare the inventory and individual hashes, then the complete
   original sections. Both layouts have already passed interval checks. */
static int preserved(GgufBytes base, const GgufLayout *a, GgufBytes file,
                     const GgufLayout *b, GgufError *error) {
  unsigned i;
  size_t meta = a->metadata-G_HEADER, dir = a->directory-a->metadata;
  const uint8_t *before = base.data+a->data, *after = file.data+b->data;
  if (a->metadata > b->metadata || a->alignment != b->alignment ||
      memcmp(base.data+G_HEADER,file.data+G_HEADER,meta))
    return gguf_fail(error,"G_ORIGINAL",G_HEADER,0);
  for (i = 0; i < a->tensors; i++) {
    const GgufTensor *x = a->tensor+i, *y = b->tensor+i;
    uint8_t hash[32];
    if (strcmp(x->name,y->name) || x->rank != y->rank ||
        memcmp(x->dim,y->dim,sizeof x->dim) || x->type != y->type ||
        x->offset != y->offset || x->length != y->length)
      return gguf_fail(error,"G_ORIGINAL",y->start,0);
    store_digest(before+x->offset,x->length,hash);
    if (!same_digest(after+y->offset,y->length,hash))
      return gguf_fail(error,"G_ORIGINAL",b->data+y->offset,0);
  }
  if (dir > b->directory-b->metadata || memcmp(base.data+a->metadata,file.data+b->metadata,dir))
    return gguf_fail(error,"G_ORIGINAL",b->metadata,0);
  if (a->length != b->tensor[a->tensors].offset || a->length > b->length ||
      memcmp(before,after,a->length)) return gguf_fail(error,"G_ORIGINAL",b->data,0);
  return 1;
}

static int selected(const uint8_t *p, const GgufLayout *layout, unsigned first,
                    unsigned index, const GgufRoute *r, GgufError *error) {
  size_t info = layout->binding[index], claims = layout->cert[index];
  const uint8_t *binding = p+info, *cert = p+claims;
  size_t at = gguf_prefix(r), nc = r->certificate.size;
  RomWeights packed;
  RomError result;
  unsigned i;
  if (memcmp(binding,"PTG1\1",5)) return gguf_fail(error,"G_BINDING",info,r->id);
  if (binding[5] != r->id || binding[6]+256u*binding[7] != r->slot)
    return gguf_fail(error,"G_ROUTE",info+5,r->id);
  packed.size = r->weights.size;
  if (packed.size > sizeof packed.bytes || at > packed.size)
    return gguf_fail(error,"G_SIZE",info,r->id);
  memcpy(packed.bytes,binding+GGUF_BINDING,at);
  for (i = 0; i < ROM_TENSORS; i++) {
    const GgufTensor *tensor = layout->tensor+first+i;
    Tensor id = (Tensor)(i+1);
    size_t count = dense_shape(r->program.table,id).packed;
    size_t start = layout->data+tensor->offset, bad;
    if (count > packed.size-at) return gguf_fail(error,"G_SIZE",start,r->id);
    if (!dense_gather(r->program.table,id,p+start,tensor->length,packed.bytes+at,count,&bad))
      return gguf_fail(error,"G_MASK",start+bad,r->id);
    at += count;
  }
  if (at != packed.size) return gguf_fail(error,"G_SIZE",info,r->id);
  result = rom_check(&r->program,packed.bytes,at,cert,nc);
  if (result != ROM_OK) {
    size_t region = memcmp(cert,r->certificate.data,nc) ? claims : info+GGUF_BINDING;
    return gguf_fail(error,rom_code(result),region,r->id);
  }
  if (memcmp(packed.bytes,r->weights.data,at) || memcmp(cert,r->certificate.data,nc) ||
      memcmp(binding+8,p+layout->digest,32) ||
      !same_digest(packed.bytes,at,binding+40) || !same_digest(cert,nc,binding+72))
    return gguf_fail(error,"G_BINDING",info,r->id);
  for (i = 0; i < ROM_TENSORS; i++) {
    const GgufTensor *tensor = layout->tensor+first+i;
    size_t pos = 104+32*i;
    if (!same_digest(p+layout->data+tensor->offset,tensor->length,binding+pos))
      return gguf_fail(error,"G_BINDING",info+pos,r->id);
  }
  if (r->registered && memcmp(r->registered->bytes,binding,GGUF_BINDING))
    return gguf_fail(error,"STORE_ROUTE",info,r->id);
  return 1;
}

int gguf_verify(GgufBytes base, GgufBytes file, const GgufRequest *req, GgufError *error) {
  GgufLayout original, loaded;
  unsigned i;
  memset(error,0,sizeof *error);
  if (!gguf_request(req,error) || !gguf_layout(base,NULL,NULL,&original,error) ||
      !gguf_layout(file,&original,req,&loaded,error) ||
      !preserved(base,&original,file,&loaded,error)) return 0;
  if (!same_digest(base.data,base.size,file.data+loaded.digest))
    return gguf_fail(error,"G_BASE",loaded.digest,0);
  /* The directory check proved exact coverage, canonical ID order
     and uniqueness. Use the same selected cuts for every check. */
  for (i = 0; i < req->count; i++)
    if (!selected(file.data,&loaded,original.tensors+i*ROM_TENSORS,i,req->entries+i,error))
      return 0;
  return 1;
}

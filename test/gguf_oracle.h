/* An independent encoding of the specified file for known good pairs.
   Compare every byte. Do not include a production GGUF header here. */
#ifndef TEST_GGUF_ORACLE_H
#define TEST_GGUF_ORACLE_H
#include "gguf_fixture.h"
#include "store/hash.h"

typedef struct {
  unsigned id, slot;
  const uint8_t *w, *c;
  size_t nw, nc;
} Sample;

typedef struct {
  size_t info, cert, entry[13], begin[13], length[13];
} Cuts;

typedef struct {
  size_t version, hash, ids, old, padding, data, size;
  Cuts cuts[4];
} Expected;

/* One predicate per mask, over every dense coordinate. */
static int occupied(unsigned id, unsigned y, unsigned x, unsigned positions) {
  switch (id) {
  case 1: return y < 256 ? (x >= 38 && x <= 46) : (x == y-256 || x == 38);
  case 2: return 32 <= x && x < 38;
  case 3: case 8: case 12: return 1;
  case 4: return y == 0 && x == 38;
  case 5: return y == 0 && x < 32;
  case 6: case 7: return x == y && x < 32;
  case 9: return 32 <= x && x <= 38;
  case 10: return x == y/positions;
  case 11: return 47 <= y && y < 56;
  case 13: return 47 <= x && x < 56;
  }
  abort();
}

static Expected expected_file(uint8_t *p, size_t cap, const uint8_t *base,
                              const Fixture *f, const Sample *a, unsigned nr) {
  static const char *const names[] = {
    "token","position","attn_norm","attn_q","attn_k","attn_v","attn_output",
    "ffn_norm","ffn_gate","ffn_up","ffn_down","output_norm","output"
  };
  Expected e;
  size_t pos = f->directory, off = f->size-f->data;
  char name[64];
  unsigned r, i;
  if (!nr || nr > 4 || cap < 100000*nr) abort();
  memset(&e,0,sizeof e);
  memset(p,0,cap);
  memcpy(p,base,pos);
  little(p+8,5+nr*13,8);
  little(p+16,f->pairs+3+2*nr,8);
  pos += field(p+pos,"petition.version",4);
  e.version = pos;
  little(p+pos,1,4);
  pos += 4;
  pos += array_field(p+pos,"petition.base",0,32);
  e.hash = pos;
  store_digest(base,f->size,p+pos);
  pos += 32;
  pos += array_field(p+pos,"petition.routes",4,nr);
  e.ids = pos;
  for (r = 0; r < nr; r++, pos += 4) little(p+pos,a[r].id,4);
  for (r = 0; r < nr; r++) {
    size_t prefix = 356+2*a[r].w[12];
    if (prefix > 420 || a[r].nw < prefix || a[r].nc > 24704) abort();
    snprintf(name,sizeof name,"petition.%u.binding",a[r].id);
    pos += array_field(p+pos,name,0,520+prefix);
    e.cuts[r].info = pos;
    memcpy(p+pos,"PTG1\1",5);
    p[pos+5] = (uint8_t)a[r].id;
    little(p+pos+6,a[r].slot,2);
    memcpy(p+pos+8,p+e.hash,32);
    store_digest(a[r].w,a[r].nw,p+pos+40);
    store_digest(a[r].c,a[r].nc,p+pos+72);
    memcpy(p+pos+520,a[r].w,prefix);
    pos += 520+prefix;
    snprintf(name,sizeof name,"petition.%u.certificate",a[r].id);
    pos += array_field(p+pos,name,0,a[r].nc);
    e.cuts[r].cert = pos;
    memcpy(p+pos,a[r].c,a[r].nc);
    pos += a[r].nc;
  }
  e.old = pos;
  memcpy(p+pos,base+f->directory,f->padding-f->directory);
  pos += f->padding-f->directory;
  for (r = 0; r < nr; r++) {
    unsigned n = a[r].w[12], steps = a[r].w[13]+1, h = n*steps;
    unsigned rows[] = {256+n,steps,1,64,64,64,64,1,h,h,64,1,257};
    Cuts *z = &e.cuts[r];
    for (i = 0; i < 13; i++) {
      unsigned cols = i == 10 ? h : 64;
      snprintf(name,sizeof name,"petition.%u.%s",a[r].id,names[i]);
      z->entry[i] = pos;
      pos += field(p+pos,name,2);
      little(p+pos,cols,8);
      little(p+pos+8,rows[i],8);
      little(p+pos+16,24,4);
      little(p+pos+20,off,8);
      pos += 28;
      z->begin[i] = off;
      z->length[i] = rows[i]*cols;
      off = roundup_bytes(off+z->length[i],f->alignment);
    }
  }
  e.padding = pos;
  e.data = roundup_bytes(pos,f->alignment);
  e.size = e.data+off;
  if (e.size > cap) abort();
  memcpy(p+e.data,base+f->data,f->size-f->data);
  for (r = 0; r < nr; r++) {
    unsigned n = a[r].w[12], steps = a[r].w[13]+1;
    size_t source = 356+2*n;
    Cuts *z = &e.cuts[r];
    for (i = 0; i < 13; i++) {
      unsigned cols = i == 10 ? n*steps : 64;
      unsigned j;
      uint8_t *b;
      z->begin[i] += e.data;
      b = p+z->begin[i];
      for (j = 0; j < z->length[i]; j++) {
        if (occupied(i+1,j/cols,j%cols,steps)) {
          if (source >= a[r].nw) abort();
          b[j] = a[r].w[source++];
        }
      }
      store_digest(b,z->length[i],p+z->info+104+32*i);
    }
    if (source != a[r].nw) abort();
  }
  return e;
}
#endif

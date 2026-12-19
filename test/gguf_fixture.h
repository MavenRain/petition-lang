/* Local test data. This emitter has no dependency on the GGUF code. */
#ifndef TEST_GGUF_FIXTURE_H
#define TEST_GGUF_FIXTURE_H
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
  size_t key[16], value[16], tensor[5], at[5], end[5];
  size_t directory, padding, data, size;
  unsigned alignment, pairs;
} Fixture;

static void little(uint8_t *p, uint64_t x, unsigned n) {
  unsigned i;
  for (i = 0; i < n; i++, x >>= 8) p[i] = (uint8_t)x;
}

static size_t putstr(uint8_t *p, const char *s) {
  size_t n = strlen(s);
  little(p,n,8);
  memcpy(p+8,s,n);
  return n+8;
}

static size_t field(uint8_t *p, const char *s, unsigned tag) {
  size_t n = putstr(p,s);
  little(p+n,tag,4);
  return n+4;
}

static size_t array_field(uint8_t *p, const char *s, unsigned elt, size_t count) {
  size_t n = field(p,s,9);
  little(p+n,elt,4);
  little(p+n+4,count,8);
  return n+12;
}

static size_t roundup_bytes(size_t pos, size_t mult) {
  return (pos+mult-1)/mult*mult;
}

/* The caller gives 8192 bytes. A zero alignment omits the key. */
static Fixture fixture(uint8_t *p, unsigned alignment) {
  static const char *const names[] = {
    "blk.0.f32", "blk.1.f16", "blk.2.q40", "blk.3.q80", "blk.4.raw"
  };
  static const unsigned rank[] = {1,2,3,4,2}, tag[] = {0,1,2,8,24};
  static const unsigned dims[][4] = {
    {7}, {3,9}, {64,2,3}, {32,2,1,2}, {129,3}
  };
  static const unsigned bytes[] = {28,54,216,136,387};
  Fixture f;
  unsigned i, j;
  size_t pos = 24, start = 0;
  memset(&f,0,sizeof f);
  memset(p,0,8192);
  f.alignment = alignment ? alignment : 32;
  f.pairs = alignment ? 10 : 9;
  memcpy(p,"GGUF\3",5);
  little(p+8,5,8);
  little(p+16,f.pairs,8);
#define KEY(k,name,type) f.key[k] = pos; pos += field(p+pos,name,type); f.value[k] = pos
#define ARRAY(k,name,t,c) f.key[k] = pos; pos += array_field(p+pos,name,t,c); f.value[k] = pos
  KEY(0,"general.architecture",8);
  pos += putstr(p+pos,"local_fixture");
  KEY(1,"general.name",8);
  pos += putstr(p+pos,"Test base 1");
  KEY(2,"fixture.flag",7);
  p[pos++] = 1;
  KEY(3,"fixture.byte",0);
  p[pos++] = 255;
  KEY(4,"fixture.word",4);
  little(p+pos,UINT32_MAX,4);
  pos += 4;
  ARRAY(5,"fixture.bits",7,3);
  p[pos+1] = 1;
  pos += 3;
  ARRAY(6,"fixture.strs",8,2);
  pos += putstr(p+pos,"first");
  pos += putstr(p+pos,"last !");
  ARRAY(7,"fixture.data",0,256);
  for (i = 0; i < 256; i++) p[pos++] = (uint8_t)i;
  ARRAY(8,"fixture.maps",4,2);
  little(p+pos,UINT32_MAX,4);
  pos += 8;
  if (alignment) {
    KEY(9,"general.alignment",4);
    little(p+pos,alignment,4);
    pos += 4;
  }
#undef ARRAY
#undef KEY
  f.directory = pos;
  for (i = 0; i < 5; i++) {
    f.tensor[i] = pos;
    pos += field(p+pos,names[i],rank[i]);
    for (j = 0; j < rank[i]; j++, pos += 8) little(p+pos,dims[i][j],8);
    little(p+pos,tag[i],4);
    little(p+pos+4,start,8);
    pos += 12;
    f.at[i] = start;
    f.end[i] = start+bytes[i];
    start = roundup_bytes(f.end[i],f.alignment);
  }
  f.padding = pos;
  f.data = roundup_bytes(pos,f.alignment);
  f.size = f.data+start;
  if (f.size > 8192) abort();
  for (i = 0; i < 5; i++)
    for (j = 0; j < bytes[i]; j++)
      p[f.data+f.at[i]+j] = (uint8_t)(j*173+19*i);
  return f;
}
#endif

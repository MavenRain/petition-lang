/* Test the public byte relation and the private file before release.
   The expected image is complete and independent of the GGUF code. */
#define _DARWIN_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#include "gguf_oracle.h"
#include "gguf.h"
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>

#define MIB (1024u*1024u)
static uint8_t base[8*MIB+1], image[10*MIB+1], saved[10*MIB+1], scratch[10*MIB+1];
static GgufError error;
static GgufRequest req;
static Sample samples[4];
static LookupTable tables[4];
static RomWeights w[4];
static RomCertificate c[4];
static Fixture f;
static Expected e;
static unsigned checks, refusals, groups, tensors;
static size_t compared;

static void require(int ok, int line, const char *test) {
  checks++;
  if (!ok) {
    fprintf(stderr,"GGUF check at %d failed, %s, %s byte %zu route %u\n",
            line,test,error.code ? error.code : "-",error.byte,error.id);
    exit(1);
  }
}
#define WANT(x) require((x),__LINE__,#x)

static GgufBytes bytes(const void *p, size_t n) {
  GgufBytes b;
  b.data = p;
  b.size = n;
  return b;
}

static int accepted(size_t n) {
  return gguf_base(bytes(base,n),&error);
}

static int verified(size_t n) {
  return gguf_verify(bytes(base,f.size),bytes(image,n),&req,&error);
}

static void rejected(const char *code) {
  if (code && (!error.code || strcmp(error.code,code)))
    fprintf(stderr,"expected %s, got %s\n",code,error.code ? error.code : "none");
  WANT(error.code && (!code || !strcmp(error.code,code)));
  refusals++;
}

static void change(size_t pos, uint64_t value, unsigned width, const char *code) {
  uint8_t b[8];
  size_t where;
  WANT(pos+width <= f.size && width <= sizeof b);
  memcpy(b,base+pos,width);
  little(base+pos,value,width);
  WANT(!accepted(f.size));
  rejected(code);
  where = error.byte;
  WANT(where < f.size && !accepted(f.size) && where == error.byte);
  memcpy(base+pos,b,width);
}

static void malformed(void) {
  size_t i, head, at;
  static const unsigned alignments[] = {0,32,64,128,256};
  for (i = 0; i < 5; i++) {
    f = fixture(base,alignments[i]);
    WANT(accepted(f.size));
    WANT(!accepted(f.size+1));
    rejected("G_TRAILING");
  }
  f = fixture(base,128);
  WANT(!gguf_base(bytes(NULL,0),&error));
  WANT(!accepted(8*MIB+1));
  rejected("G_SIZE");
  for (i = 0; i < f.size; i++) {
    WANT(!accepted(i) && error.code && error.byte <= i);
    refusals++;
  }
  change(0,'F',1,"G_FORMAT");
  change(4,2,4,"G_VERSION");
  change(4,0x03000000u,4,"G_VERSION");
  for (i = 8; i <= 16; i += 8) {
    change(i,0,8,"G_COUNT");
    change(i,65,8,"G_COUNT");
    change(i,UINT64_MAX,8,"G_COUNT");
  }
  change(24,0,8,"G_NAME");
  change(24,64,8,"G_NAME");
  change(24,UINT64_MAX,8,"G_NAME");
  change(32,'G',1,"G_NAME");
  change(32,'z',1,"G_KEY");
  change(f.value[0],0,8,"G_STRING");
  change(f.value[1],UINT64_MAX,8,"G_STRING");
  change(f.value[1]+8,0,1,"G_STRING");
  change(f.value[1]+8,127,1,"G_STRING");
  change(f.value[0]+8,'!',1,"G_NAME");
  change(f.value[1]-4,5,4,"G_TYPE");
  change(f.value[2],2,1,"G_BOOL");
  change(f.value[5]+2,255,1,"G_BOOL");
  change(f.value[6]-12,9,4,"G_TYPE");
  change(f.value[6]-12,UINT32_MAX,4,"G_TYPE");
  change(f.value[6]-8,0,8,"G_COUNT");
  change(f.value[6]-8,4097,8,"G_COUNT");
  change(f.value[6]-8,UINT64_MAX,8,"G_COUNT");
  change(f.value[6],4097,8,"G_STRING");
  change(f.value[7]-16,14,4,"G_TYPE");
  change(f.value[9],0,4,"G_ALIGN");
  change(f.value[9],31,4,"G_ALIGN");
  change(f.value[9],33,4,"G_ALIGN");
  change(f.value[9],512,4,"G_ALIGN");
  change(f.value[9],UINT32_MAX,4,"G_ALIGN");
  for (i = 0; i < 5; i++) {
    head = f.tensor[i]+17;
    at = (i < 4 ? f.tensor[i+1] : f.padding)-8;
    change(head,0,4,"G_SHAPE");
    change(head,5,4,"G_SHAPE");
    change(head,UINT32_MAX,4,"G_SHAPE");
    change(head+4,0,8,"G_SHAPE");
    change(head+4,65537,8,"G_SHAPE");
    change(head+4,UINT64_MAX,8,"G_SHAPE");
    change(at-4,3,4,"G_TYPE");
    change(at-4,UINT32_MAX,4,"G_TYPE");
    change(at,UINT64_MAX,8,"G_OFFSET");
    change(at,f.at[i]+1,8,"G_OFFSET");
    change(at,f.at[i]+128,8,"G_OFFSET");
    if (i) change(at,0,8,"G_OFFSET");
    if (i == 2 || i == 3) {
      change(head+4,31,8,"G_SHAPE");
      change(head+4,33,8,"G_SHAPE");
    }
    change(f.data+f.end[i],1,1,"G_PADDING");
  }
  WANT(f.data > f.padding);
  for (i = f.padding; i < f.data; i++) change(i,1,1,"G_PADDING");
  memcpy(base+f.key[3]+8,"fixture.flag",12);
  WANT(!accepted(f.size));
  rejected("G_DUPLICATE");
  f = fixture(base,64);
  memcpy(base+f.key[3]+8,"petition.abc",12);
  WANT(!accepted(f.size));
  rejected("G_RESERVED");
  f = fixture(base,64);
  memcpy(base+f.tensor[0]+8,"petition.",9);
  WANT(!accepted(f.size));
  rejected("G_NAME");
  memcpy(base+f.tensor[0]+8,"petitionx",9);
  WANT(accepted(f.size));
  memcpy(base+f.tensor[0]+8,"blk.1.f16",9);
  WANT(!accepted(f.size));
  rejected("G_DUPLICATE");
  f = fixture(base,256);
  at = f.tensor[0]+17;
  WANT(f.padding+3 <= f.data);
  memmove(base+at+3,base+at,f.padding-at);
  putstr(base+f.tensor[0],"fixture.flax");
  WANT(accepted(f.size));
  putstr(base+f.tensor[0],"fixture.flag");
  WANT(!accepted(f.size) && error.byte == f.tensor[0]);
  rejected("G_DUPLICATE");
  putstr(base+f.tensor[0],"petition.abc");
  WANT(!accepted(f.size) && error.byte == f.tensor[0]);
  rejected("G_RESERVED");
  f = fixture(base,64);
  head = f.tensor[3]+21;
  for (i = 0; i < 4; i++) little(base+head+8*i,65536,8);
  WANT(!accepted(f.size));
  rejected("G_SIZE");
}

/* Exercise the caps with actual valid neighbours. */
static void boundaries(void) {
  char key[64];
  unsigned i;
  size_t pos, cut, a, b, len, bytes_after, count;
  memset(base,0,sizeof base);
  memcpy(base,"GGUF\3",5);
  little(base+8,64,8);
  little(base+16,64,8);
  pos = 24;
  pos += field(base+pos,"general.architecture",8);
  pos += putstr(base+pos,"a");
  pos += field(base+pos,"general.description",8);
  a = pos;
  little(base+pos,4096,8);
  memset(base+pos+8,'~',4096);
  pos += 4104;
  pos += array_field(base+pos,"fixture.octets",0,4096);
  b = pos;
  pos += 4096;
  for (i = 3; i < 64; i++) {
    snprintf(key,sizeof key,"fixture.k%u",i);
    pos += field(base+pos,key,0);
    pos++;
  }
  memset(key,'a',63);
  key[63] = 0;
  cut = pos;
  for (i = 0; i < 64; i++) {
    if (i) snprintf(key,sizeof key,"x%u",i);
    pos += field(base+pos,key,1);
    little(base+pos,1,8);
    little(base+pos+8,24,4);
    little(base+pos+12,i*32,8);
    pos += 20;
  }
  len = roundup_bytes(pos,32)+64*32;
  f.size = len;
  WANT(accepted(len));
  change(a,4097,8,"G_STRING");
  change(b-8,4097,8,"G_COUNT");
  change(cut,64,8,"G_NAME");
  memcpy(base+cut+8,"petition.",9);
  WANT(!accepted(len));
  rejected("G_RESERVED");

  /* Make the directory end at exactly 1 MiB. Add one character
     to the last string to cross the limit. */
  memset(base+8,0,8*MIB-8);
  little(base+8,1,8);
  little(base+16,2,8);
  pos = 24;
  pos += field(base+pos,"general.architecture",8);
  pos += putstr(base+pos,"a");
  count = 256;
  pos += array_field(base+pos,"fixture.long",8,count);
  for (i = 1; i < count; i++) {
    little(base+pos,4096,8);
    memset(base+pos+8,'s',4096);
    pos += 4104;
  }
  bytes_after = 8+13+8+4+8;
  cut = MIB-pos-bytes_after;
  WANT(cut > 0 && cut < 4096);
  for (i = 0; i < 2; i++) {
    size_t end = pos+8+cut+i;
    little(base+pos,cut+i,8);
    memset(base+pos+8,'!',cut+i);
    end += field(base+end,"x",1);
    little(base+end,1,8);
    little(base+end+8,24,4);
    little(base+end+12,0,8);
    WANT(end+20 == MIB+i);
    if (!i) WANT(accepted(MIB+32));
    else {
      WANT(!accepted(MIB+64));
      rejected("G_SIZE");
    }
  }

  /* Two exact intervals fill 8 MiB. */
  memset(base+8,0,8*MIB-8);
  little(base+8,2,8);
  little(base+16,1,8);
  pos = 24;
  pos += field(base+pos,"general.architecture",8);
  pos += putstr(base+pos,"a");
  pos += field(base+pos,"a",2);
  little(base+pos,65536,8);
  little(base+pos+8,127,8);
  little(base+pos+16,24,4);
  pos += 28;
  pos += field(base+pos,"b",1);
  cut = pos;
  pos += 20;
  len = 65536-roundup_bytes(pos,32);
  little(base+cut,len,8);
  little(base+cut+8,24,4);
  little(base+cut+12,127*65536,8);
  WANT(accepted(8*MIB));
  WANT(!accepted(8*MIB-1));
  rejected("G_TRUNCATED");
  WANT(!accepted(8*MIB+1));
  rejected("G_SIZE");
}

static void sample(unsigned i, unsigned n, unsigned b, int full) {
  unsigned j, k, pos;
  char frame[4405];
  Repository repo = {1,1,{'a'},{'x'}};
  LookupBudget limits = {1,64,64,557};
  GgufRoute *r = &req.entries[i];
  Sample *s = &samples[i];
  static const unsigned ids[] = {1,7,81,255};
  repo.owner[0] = (uint8_t)('a'+i);
  pos = (unsigned)snprintf(frame,sizeof frame,
      "PIT1/1/1|https://github.com/%c/x/issues|%02x%02x",repo.owner[0],n,b);
  for (j = 0; j < n; j++) {
    unsigned token = j ? 65536-j : 257;
    unsigned len = (full == 2 ? j+1 == n : full || j) ? b : 0;
    pos += (unsigned)snprintf(frame+pos,sizeof frame-pos,"%04x%02x",token,len);
    for (k = 0; k < len; k++)
      pos += (unsigned)snprintf(frame+pos,sizeof frame-pos,"%02x",(63*j+k+i)&255);
  }
  WANT(pos < sizeof frame);
  WANT(lookup_prepare(&tables[i],&repo,n,b,(const uint8_t *)frame,pos,limits) == LK_OK);
  r->program.table = &tables[i];
  for (j = 0; j < 32; j++) r->program.key[j] = (uint8_t)(31*i+j);
  WANT(rom_compile(&r->program,&w[i],&c[i]) == ROM_OK);
  r->id = s->id = ids[i];
  r->slot = s->slot = i == 3 ? 8192 : i+1;
  r->weights = bytes(w[i].bytes,w[i].size);
  r->certificate = bytes(c[i].bytes,c[i].size);
  s->w = w[i].bytes;
  s->c = c[i].bytes;
  s->nw = w[i].size;
  s->nc = c[i].size;
}

/* Prove the exact independent file, then compare all writer bytes. */
static void check(unsigned alignment, unsigned count) {
  GgufBinding bindings[4];
  size_t actual = 0, i;
  unsigned j;
  f = fixture(base,alignment);
  req.count = count;
  e = expected_file(saved,sizeof saved,base,&f,samples,count);
  memcpy(image,saved,e.size);
  WANT(verified(e.size));
  WANT(gguf_bindings(bytes(base,f.size),&req,bindings,&error));
  for (j = 0; j < count; j++)
    WANT(!memcmp(bindings[j].bytes,saved+e.cuts[j].info,520));
  actual = 1;
  WANT(!gguf_encode(bytes(base,f.size),&req,scratch,e.size-1,&actual,&error));
  rejected("G_SIZE");
  WANT(!actual);
  memset(scratch,165,e.size+1);
  WANT(gguf_encode(bytes(base,f.size),&req,scratch,e.size,&actual,&error));
  WANT(actual == e.size && scratch[actual] == 165);
  for (i = 0; i < actual && scratch[i] == saved[i]; i++) {}
  if (i < actual) fprintf(stderr,"first different byte %zu\n",i);
  WANT(i == actual);
  compared += e.size;
  groups += count;
  tensors += 13*count;
}

static void flip(size_t offset, unsigned mask, const char *code) {
  size_t where;
  WANT(offset < e.size);
  image[offset] ^= (uint8_t)mask;
  WANT(!verified(e.size));
  rejected(code);
  where = error.byte;
  WANT(where <= e.size && !verified(e.size) && where == error.byte);
  image[offset] ^= (uint8_t)mask;
}

static void route_failure(void) {
  WANT(!verified(e.size));
  rejected("G_ROUTE");
}

static void plans(void) {
  GgufRequest good = req;
  GgufRoute *r = &req.entries[1];
  req.count = 0;
  route_failure();
  req.count = 5;
  route_failure();
  req.count = 2;
  route_failure();
  req = good;
  r->id = 1;
  route_failure();
  r->id = 0;
  route_failure();
  r->id = 256;
  route_failure();
  r->id = 8;
  route_failure();
  /* The parser reads petition.routes before a binding. An unmatched
     ID fails at its u32 word there, with the requested ID. */
  if (error.byte != e.ids+4 || error.id != 8)
    fprintf(stderr,"route 8 at byte %zu route %u, want byte %zu route 8\n",
            error.byte,error.id,e.ids+4);
  WANT(error.byte == e.ids+4 && error.id == 8);
  r->id = 7;
  r->slot = 0;
  route_failure();
  r->slot = 8193;
  route_failure();
  r->slot = 1;
  route_failure();
  r->slot = 4;
  route_failure();
  req = good;
  r->program.key[0] ^= 1;
  WANT(!verified(e.size));
  rejected("W_PROGRAM");
  req = good;
  r->weights.size--;
  WANT(!verified(e.size));
  rejected("W_SIZE");
  req = good;
  r->certificate.size++;
  WANT(!verified(e.size));
  rejected("W_SIZE");
  req = good;
  r->certificate = req.entries[2].certificate;
  WANT(!verified(e.size));
  rejected("W_PROGRAM");
  req = good;
  r->weights = req.entries[2].weights;
  WANT(!verified(e.size));
  rejected("W_PROGRAM");
  req = good;
  WANT(verified(e.size));
}

static void overlap(GgufBytes input, uint8_t *out, size_t capacity) {
  size_t n = 1;
  WANT(!gguf_encode(input,&req,out,capacity,&n,&error));
  rejected("G_DEST");
  WANT(!n);
}

static void buffers(void) {
  GgufBytes input = bytes(base,f.size);
  GgufBinding b[GGUF_ROUTES], old[GGUF_ROUTES];
  size_t n;
  unsigned j;
  memcpy(scratch,base,f.size);
  overlap(input,base+f.size-1,8);
  WANT(!memcmp(base,scratch,f.size));
  overlap(input,base,e.size);
  memcpy(scratch+7,base,f.size);
  overlap(bytes(scratch+7,f.size),scratch,8);
  WANT(!memcmp(base,scratch+7,f.size));
  overlap(input,(uint8_t *)&req,sizeof req);
  WANT(gguf_bindings(input,&req,b,&error));
  memcpy(old,b,sizeof old);
  for (j = 0; j < req.count; j++) req.entries[j].registered = b+j;
  for (j = 0; j < req.count; j++) {
    overlap(input,w[j].bytes,w[j].size);
    overlap(input,c[j].bytes,c[j].size);
    overlap(input,(uint8_t *)(tables+j),sizeof tables[j]);
    overlap(input,b[j].bytes,sizeof b[j]);
  }
  WANT(!gguf_bindings(input,&req,b,&error));
  rejected("G_DEST");
  WANT(!memcmp(old,b,sizeof old));
  for (j = 0; j < req.count; j++) req.entries[j].registered = NULL;
  memcpy(scratch+e.size,base,f.size);
  WANT(gguf_encode(bytes(scratch+e.size,f.size),&req,scratch,e.size,&n,&error));
  WANT(n == e.size && !memcmp(scratch,saved,n) && !memcmp(scratch+n,base,f.size));
  WANT(gguf_encode(input,&req,base+f.size,e.size,&n,&error));
  WANT(n == e.size && !memcmp(base+f.size,saved,n) && !memcmp(scratch+n,base,f.size));
  WANT(verified(e.size));
}

static void stored_faults(void) {
  unsigned i, j;
  size_t k, end;
  Cuts *z = &e.cuts[0];
  flip(8,1,"G_ROUTE");
  flip(16,2,"G_ROUTE");
  flip(f.value[1]+8,1,"G_ORIGINAL");
  flip(f.value[7]+66,255,"G_ORIGINAL");
  flip(e.old+8,1,"G_ORIGINAL");
  for (i = 0; i < 5; i++) {
    flip(e.data+f.at[i],128,"G_ORIGINAL");
    flip(e.data+f.end[i]-1,1,"G_ORIGINAL");
    flip(e.data+f.end[i],2,"G_PADDING");
  }
  flip(e.version,1,"G_VERSION");
  flip(e.hash+31,8,"G_BASE");
  flip(e.ids,1,"G_ROUTE");
  flip(e.ids+4,6,"G_ROUTE");
  flip(e.ids+8,32,"G_ROUTE");
  flip(e.ids-8,1,"G_ROUTE");
  flip(e.cuts[1].info+6,1,"G_ROUTE");
  for (i = 0; i < 4; i++) {
    Cuts *x = &e.cuts[i];
    flip(x->info-8,1,NULL);
    flip(x->info,1,"G_BINDING");
    flip(x->info+4,1,"G_BINDING");
    flip(x->info+5,1,"G_ROUTE");
    for (j = 0; j < 16; j++) flip(x->info+8+32*j,j%2+1,"G_BINDING");
    flip(x->info+520+5,1,"W_PROGRAM");
    flip(x->info+520+18,1,"W_STOP");
    flip(x->cert+20,1,"W_PROGRAM");
    flip(x->cert+96,1,"W_CERT");
    flip(x->cert+128+8,1,"W_STOP");
    for (j = 0; j < 13; j++) {
      size_t header = x->entry[j];
      size_t stop = j != 12 ? x->entry[j+1] :
                    i != 3 ? e.cuts[i+1].entry[0] : e.padding;
      /* '8' xor 2 is a colon. The second mutation stays a digit. */
      flip(header+8+9,2,i == 2 ? "G_NAME" : "G_TENSOR");
      flip(header+8+9,1,"G_TENSOR");
      flip(stop-8,1,"G_OFFSET");
      flip(stop-12,128,"G_TYPE");
      memcpy(scratch,image+header,stop-header);
      little(image+stop-12,1,4);
      WANT(!verified(e.size));
      rejected("G_TENSOR");
      memcpy(image+header,scratch,stop-header);
      flip(stop-28,1,image[stop-28] == 1 ? "G_SHAPE" : "G_TENSOR");
      flip(stop-28,2,"G_TENSOR");
      end = x->begin[j]+x->length[j];
      if (end%f.alignment) flip(end,1,"G_PADDING");
    }
  }
  flip(z->begin[0],1,"G_MASK");
  flip(z->begin[1]+31,255,"G_MASK");
  flip(z->begin[3]+39,1,"G_MASK");
  flip(z->begin[4]+32,1,"G_MASK");
  flip(z->begin[5]+65*32,1,"G_MASK");
  flip(z->begin[6]+2,1,"G_MASK");
  flip(z->begin[8]+31,1,"G_MASK");
  flip(z->begin[9]+31,1,"G_MASK");
  flip(z->begin[10]+z->length[10]-1,1,"G_MASK");
  flip(z->begin[12]+256*64+56,1,"G_MASK");
  if (e.padding < e.data) flip(e.padding,1,"G_PADDING");
  /* Duplicate a directory entry with the same name length. */
  memcpy(image+z->entry[5]+8,image+z->entry[4]+8,strlen("petition.1.attn_k"));
  WANT(!verified(e.size));
  rejected("G_DUPLICATE");
  memcpy(image,saved,e.size);
  /* Same shape and snapshot sizes do not permit a swapped block. */
  memcpy(image+e.cuts[1].begin[10],image+e.cuts[2].begin[10],e.cuts[2].length[10]);
  WANT(!verified(e.size));
  rejected("W_CERT");
  memcpy(image,saved,e.size);
  image[e.size] = 0;
  WANT(!verified(e.size+1));
  rejected("G_TRAILING");
  WANT(!verified(10*MIB+1));
  rejected("G_SIZE");
  for (k = 0; k < e.data; k += 97) {
    WANT(!verified(k));
    refusals++;
  }
  for (i = 0; i < 4; i++)
    for (j = 0; j < 13; j++) {
      k = e.cuts[i].begin[j]+e.cuts[i].length[j]-1;
      WANT(!verified(k));
      rejected("G_TRUNCATED");
    }
  WANT(!verified(e.size-1));
  rejected("G_TRUNCATED");
  WANT(verified(e.size));
}

/* Rebuild all outer hashes, including the certificate's weight hash.
   A correct reader must reach the coefficient and decision checks. */
static void refreshed(size_t offset, unsigned value, const char *code) {
  RomWeights old = w[0];
  RomCertificate cert = c[0];
  Expected bad;
  WANT(offset < w[0].size && w[0].bytes[offset] != value);
  w[0].bytes[offset] = (uint8_t)value;
  store_digest(w[0].bytes,w[0].size,c[0].bytes+96);
  bad = expected_file(image,sizeof image,base,&f,samples,req.count);
  WANT(bad.size == e.size);
  w[0] = old;
  c[0] = cert;
  WANT(!verified(bad.size));
  rejected(code);
  memcpy(image,saved,e.size);
}

static void refreshed_faults(void) {
  size_t d = 96+6, h = 15;
  size_t down = d+260+2310+30+64+1+32+32+32+64+7*h+h;
  refreshed(96,2,"W_MAP");
  refreshed(d,2,"W_TENSOR");
  refreshed(d+1,0,"W_ARITH");
  refreshed(d+2,16,"W_ARITH");
  refreshed(d+3,1,"W_ARITH");
  refreshed(d+7,65,"W_SHAPE");
  refreshed(d+11,0,"W_OFFSET");
  refreshed(d+16,2,"W_TENSOR");
  refreshed(d+18,2,"W_ARITH");
  refreshed(d+19,2,"W_ROUTE");
  refreshed(d+260,255,"W_WEIGHT");
  refreshed(down+1,1,"W_WEIGHT");
  refreshed(down,1,"W_WINNER");
  refreshed(down+8*h,255,"W_STOP");
  refreshed(down+5,255,"W_SYMBOL");
  WANT(verified(e.size));
}

static void edit_byte(const char *path, size_t at, unsigned value) {
  uint8_t b = (uint8_t)value;
  int fd = open(path,O_WRONLY);
  WANT(fd >= 0 && lseek(fd,(off_t)at,SEEK_SET) == (off_t)at);
  WANT(write(fd,&b,1) == 1 && !close(fd));
}

static void files(void) {
  char dir[] = "build/gguf-XXXXXX";
  char input[128], output[128], temp[1100];
  GgufPending file;
  int fd;
  unsigned i;
  size_t offsets[5];
  check(128,1);
  offsets[0] = e.data+f.at[4]+65;
  offsets[1] = e.cuts[0].begin[0]+4;
  offsets[2] = e.cuts[0].cert+128+8;
  offsets[3] = e.old+8;
  offsets[4] = e.ids;
  WANT(mkdtemp(dir) != NULL);
  snprintf(input,sizeof input,"%s/base",dir);
  snprintf(output,sizeof output,"%s/file",dir);
  fd = open(input,O_CREAT|O_EXCL|O_WRONLY,0600);
  WANT(fd >= 0 && write(fd,base,f.size) == (ssize_t)f.size && !close(fd));
  for (i = 0; i < 8; i++) {
    WANT(gguf_stage(&file,input,output,&req,&error));
    WANT(access(output,F_OK) && errno == ENOENT);
    WANT(strlen(file.path) < sizeof temp);
    strcpy(temp,file.path);
    if (i < 5) edit_byte(temp,offsets[i],saved[offsets[i]] ^ 1);
    if (i == 5) edit_byte(input,f.data,42);
    if (i == 6) {
      fd = open(output,O_CREAT|O_EXCL|O_WRONLY,0600);
      WANT(fd >= 0 && write(fd,"old",3) == 3 && !close(fd));
    }
    if (i == 7) {
      WANT(!unlink(temp));
      WANT(!symlink(input,temp));
    }
    WANT(!gguf_publish(&file,&error));
    rejected(i == 0 || i == 3 ? "G_ORIGINAL" : i == 1 ? "G_MASK" :
             i == 2 ? "W_STOP" : i == 4 ? "G_ROUTE" : i == 5 ? "G_CHANGED" :
             i == 6 ? "G_DEST" : "G_IO");
    WANT(access(temp,F_OK) && errno == ENOENT);
    if (i == 6) {
      fd = open(output,O_RDONLY);
      WANT(fd >= 0 && read(fd,scratch,4) == 3 && !memcmp(scratch,"old",3));
      WANT(!close(fd) && !unlink(output));
    }
    WANT(access(output,F_OK) && errno == ENOENT);
    if (i == 5) edit_byte(input,f.data,base[f.data]);
  }
  WANT(gguf_stage(&file,input,output,&req,&error));
  gguf_cancel(&file);
  WANT(access(output,F_OK) && errno == ENOENT);
  WANT(gguf_stage(&file,input,output,&req,&error));
  WANT(gguf_publish(&file,&error));
  fd = open(output,O_RDONLY);
  WANT(fd >= 0 && read(fd,scratch,e.size+1) == (ssize_t)e.size);
  WANT(!close(fd) && !memcmp(scratch,saved,e.size));
  fd = open(input,O_RDONLY);
  WANT(fd >= 0 && read(fd,scratch,f.size+1) == (ssize_t)f.size);
  WANT(!close(fd) && !memcmp(scratch,base,f.size));
  WANT(!unlink(input) && !unlink(output) && !rmdir(dir));
}

/* For each (N,B) check an independently encoded image. Only the
   last row is full. The earlier rows stop at the first position. */
static void domain(void) {
  static const unsigned alignment[] = {0,32,64,128,256};
  unsigned n, b, addresses = 0, predictions = 0;
  size_t total = 0;
  req.count = 1;
  for (n = 1; n <= 32; n++) {
    for (b = 0; b < 64; b++) {
      sample(0,n,b,2);
      f = fixture(base,alignment[(n+b)%5]);
      e = expected_file(image,MIB/2,base,&f,samples,1);
      WANT(verified(e.size));
      WANT(c[0].size == 128+12*(n+b));
      total += e.size;
      addresses += n;
      predictions += n+b;
    }
  }
  WANT(addresses == 33792 && predictions == 98304);
  printf("S8 reader 2048 tables, 26624 matrices, %u addresses, %u decisions, %zu file bytes\n",
         addresses,predictions,total);
}

/* Fill the directory, count and input caps in the same fixture.
   Its first large interval, 62 small ones and final interval span
   seven MiB. Give the last tensor 49664 bytes and no padding. */
static void simultaneous(void) {
  size_t pos, i, j, end, count_at, len = 0, start = 0;
  char key[64];
  uint8_t original[32], again[32];
  GgufBytes whole = bytes(base,8*MIB);
  memset(base,0,8*MIB);
  memcpy(base,"GGUF\3",5);
  little(base+8,64,8);
  little(base+16,64,8);
  pos = 24;
  pos += field(base+pos,"general.architecture",8);
  pos += putstr(base+pos,"boundary");
  pos += field(base+pos,"general.alignment",4);
  little(base+pos,256,4);
  pos += 4;
  for (i = 0; i < 61; i++) {
    snprintf(key,sizeof key,"fixture.meta%02u",(unsigned)i);
    pos += field(base+pos,key,0);
    base[pos++] = (uint8_t)i;
  }
  pos += array_field(base+pos,"fixture.filler",8,0);
  count_at = pos-8;
  end = MIB-49*64;
  for (i = 0; end-pos >= 9; i++) {
    size_t fill = end-pos-8;
    if (fill > 4096) fill = 4096;
    little(base+pos,fill,8);
    memset(base+pos+8,'x',fill);
    pos += 8+fill;
  }
  little(base+count_at,i,8);
  for (i = 0; i < 64; i++) {
    unsigned x = !i ? 65536 : i == 63 ? 49664 : 1;
    unsigned y = !i ? 111 : 1;
    snprintf(key,sizeof key,"tensor.%02u",(unsigned)i);
    pos += field(base+pos,key,2);
    little(base+pos,x,8);
    little(base+pos+8,y,8);
    little(base+pos+16,24,4);
    little(base+pos+20,start,8);
    pos += 28;
    for (j = 0; j < x*y; j++) base[MIB+start+j] = (uint8_t)(i+7*j);
    start += roundup_bytes(x*y,256);
  }
  WANT(roundup_bytes(pos,256) == MIB && start == 7*MIB);
  WANT(accepted(whole.size));
  store_digest(base,whole.size,original);
  WANT(req.count == 4 && gguf_encode(whole,&req,image,10*MIB,&len,&error));
  WANT(len > 9*MIB && len <= 10*MIB && image[8] == 116 && image[16] == 75);
  WANT(gguf_verify(whole,bytes(image,len),&req,&error));
  store_digest(base,whole.size,again);
  WANT(!memcmp(original,again,32));
  printf("S8 simultaneous caps base=%zu output=%zu keys=75 tensors=116\n",whole.size,len);
}

int main(void) {
  unsigned i;
  malformed();
  boundaries();
  sample(0,1,0,0);
  check(0,1);
  sample(0,3,4,0);
  sample(1,3,4,1);
  sample(2,3,4,1);
  sample(3,1,0,0);
  check(32,1);
  check(64,2);
  check(128,3);
  check(256,4);
  plans();
  buffers();
  stored_faults();
  refreshed_faults();
  files();
  domain();
  for (i = 0; i < 4; i++) sample(i,32,63,1);
  check(256,4);
  WANT(c[3].size == 24704 && w[3].size == 40590);
  simultaneous();
  printf("GGUF checks=%u refusals=%u routes=%u added=%u compared=%zu max_fixture=%zu\n",
         checks,refusals,groups,tensors,compared,e.size);
  return 0;
}

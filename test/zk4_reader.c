/* A reader of the public examples/private.lang fixture. This link has
   no witness code, compiler, storage, or prover. It supplies its own
   table and result. Only the public channel is connected to the prover. */
#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif
#include "zk4.h"
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int exact(const char *path, void *data, size_t size) {
  FILE *f = fopen(path,"rb");
  int ok;
  if (!f) return 0;
  ok = fread(data,1,size,f) == size && fgetc(f) == EOF && !ferror(f);
  return fclose(f) == 0 && ok;
}

static int read_bounded(const char *path, size_t limit, uint8_t **out, size_t *size) {
  FILE *f;
  uint8_t *buf, *grown;
  size_t used = 0, cap = 4096;
  *out = NULL;
  *size = 0;
  if (!limit) return 0;
  f = fopen(path,"rb");
  if (!f) return 0;
  if (cap > limit) cap = limit;
  buf = malloc(cap);
  if (!buf) {
    fclose(f);
    return 0;
  }
  for (;;) {
    size_t room = cap-used;
    size_t got = fread(buf+used,1,room,f);
    used += got;
    if (got < room) {
      int err = ferror(f);
      if (fclose(f) != 0 || err || !used) {
        free(buf);
        return 0;
      }
      *out = buf;
      *size = used;
      return 1;
    }
    if (used == limit) {
      int extra = fgetc(f);
      int err = ferror(f);
      if (fclose(f) != 0 || err || extra != EOF) {
        free(buf);
        return 0;
      }
      *out = buf;
      *size = used;
      return 1;
    }
    cap = cap <= limit/2 ? cap*2 : limit;
    grown = realloc(buf,cap);
    if (!grown) {
      free(buf);
      fclose(f);
      return 0;
    }
    buf = grown;
  }
}

static int blank(const void *data, size_t size) {
  const uint8_t *p = data;
  while (size) if (p[--size]) return 0;
  return 1;
}

static int hex_id(const char *text, uint8_t out[ZK4_ID]) {
  return strlen(text) == 2*ZK4_ID &&
         lookup_hex((const uint8_t *)text,2*ZK4_ID,out,ZK4_ID);
}

static int parse_route_id(const char *text, unsigned *id) {
  unsigned i, x = 0;
  if (!text || !*text || *text == '0') return 0;
  for (i = 0; text[i]; i++) {
    if (i == 3 || text[i] < '0' || text[i] > '9') return 0;
    x = x*10+(unsigned)(text[i]-'0');
  }
  if (x > UINT8_MAX) return 0;
  *id = x;
  return 1;
}

static int transmit(void *ctx, const uint8_t *bytes, size_t size) {
  (void)ctx;
  return fwrite(bytes,1,size,stdout) == size && !fflush(stdout);
}

static int receive(void *ctx, uint8_t *bytes, size_t size) {
  (void)ctx;
  return fread(bytes,1,size,stdin) == size;
}

static int check_open(const RomProgram *program, const Zk4Offer *offer,
                      const char *id_hex, const char *path) {
  Zk4OutputId out_id;
  Zk4OutputOpening out_open;
  LookupOutput value;
  ZkError e;
  int ok = 0;
  memset(&out_open,0,sizeof out_open);
  memset(&value,0,sizeof value);
  if (!hex_id(id_hex,out_id.bytes) || !exact(path,out_open.bytes,sizeof out_open.bytes)) {
    zk_forget(&out_open,sizeof out_open);
    return 2;
  }
  e = zk4_open_output(program,offer,&out_id,&out_open,&value);
  if (e == ZK_OK) {
    if (value.length != 2 || value.bytes[0] != 0 || value.bytes[1] != 255) {
      e = ZK_OUTPUT;
    } else {
      zk_forget(&value,sizeof value);
      if (!blank(&value,sizeof value)) {
        e = ZK_OPENING;
      } else {
        out_open.bytes[sizeof out_open.bytes-1] ^= 1;
        memset(&value,0x5a,sizeof value);
        e = zk4_open_output(program,offer,&out_id,&out_open,&value);
        if (e == ZK_OPENING && blank(&value,sizeof value)) ok = 1;
        else if (e == ZK_OK) e = ZK_OPENING;
      }
    }
  }
  zk_forget(&out_open,sizeof out_open);
  zk_forget(&value,sizeof value);
  if (ok && (!blank(&out_open,sizeof out_open) || !blank(&value,sizeof value))) {
    ok = 0;
    e = ZK_OPENING;
  }
  if (fprintf(stderr,"%s\n",ok ? "ok" : zk_code(e)) < 0) return 2;
  return ok ? 0 : 1;
}

int main(int argc, char **argv) {
  static const uint8_t frame[] =
    "PIT1/1/1|https://github.com/acme/shop/issues|040201010200ffffff0200ff02010001020100";
  static const uint8_t key[32] = {
    0x8c,0xa2,0xe7,0x21,0xeb,0x6e,0x55,0x9f,0xcc,0x0d,0xa4,0x3b,0xde,0x1b,0x92,0xe8,
    0x66,0xd9,0xf8,0xfb,0x76,0xe2,0x34,0xf8,0x14,0x21,0xe0,0xb7,0xfd,0x5a,0x39,0x13
  };
  Repository repo = {4,4,{'a','c','m','e'},{'s','h','o','p'}};
  LookupTable table;
  LookupBudget budget = {1,64,64,TRACE_LIMIT};
  RomProgram program = {0};
  ForwardTarget target = {0};
  GgufRequest request = {0};
  Zk4Channel c = {NULL,transmit,receive};
  Zk4Offer offer;
  Zk4Claim claim = {0};
  uint8_t w[5500], certificate[236];
  uint8_t *base_bytes = NULL, *image_bytes = NULL;
  size_t base_size = 0, image_size = 0;
  unsigned route_id = 0;
  int pos = 5, use_gguf = 0, status;
  ZkError e;
  if (signal(SIGPIPE,SIG_IGN) == SIG_ERR) return 2;
  if (argc < 5 || !exact(argv[1],w,sizeof w) || !exact(argv[2],certificate,sizeof certificate) ||
      !exact(argv[3],&offer,sizeof offer) || !hex_id(argv[4],claim.input.bytes)) return 2;
  if (lookup_prepare(&table,&repo,4,2,frame,sizeof frame-1,budget) != LK_OK) return 1;
  program.table = &table;
  memcpy(program.key,key,sizeof key);
  if (pos < argc && !strcmp(argv[pos],"--open")) {
    if (argc != 8) return 2;
    return check_open(&program,&offer,argv[6],argv[7]);
  }
  claim.mode = ZK4_PUBLIC;
  if (pos < argc && !strcmp(argv[pos],"--public")) {
    pos++;
  } else if (pos < argc && !strcmp(argv[pos],"--committed")) {
    if (pos+1 >= argc || !hex_id(argv[pos+1],claim.as.commitment.bytes)) return 2;
    claim.mode = ZK4_COMMITTED;
    pos += 2;
  } else if (pos < argc && !strcmp(argv[pos],"--predicate")) {
    if (pos+1 >= argc) return 2;
    claim.mode = ZK4_PREDICATE;
    e = zk_parse_predicate(argv[pos+1],&claim.as.predicate);
    if (e != ZK_OK) {
      if (fprintf(stderr,"%s\n",zk_code(e)) < 0) return 2;
      return 1;
    }
    pos += 2;
  }
  if (claim.mode == ZK4_PUBLIC) {
    claim.as.output.length = 2;
    claim.as.output.bytes[0] = 0;
    claim.as.output.bytes[1] = 255;
  }
  if (pos < argc) {
    if (pos+4 != argc || strcmp(argv[pos],"--gguf") || !parse_route_id(argv[pos+3],&route_id))
      return 2;
    if (!read_bounded(argv[pos+1],GGUF_BASE_LIMIT,&base_bytes,&base_size) ||
        !read_bounded(argv[pos+2],GGUF_FILE_LIMIT,&image_bytes,&image_size)) {
      free(base_bytes);
      free(image_bytes);
      return 2;
    }
    use_gguf = 1;
  }
  if (use_gguf) {
    request.count = 1;
    request.entries[0].id = route_id;
    request.entries[0].slot = 3;
    request.entries[0].program = program;
    request.entries[0].weights.data = w;
    request.entries[0].weights.size = sizeof w;
    request.entries[0].certificate.data = certificate;
    request.entries[0].certificate.size = sizeof certificate;
    request.entries[0].registered = NULL;
    target.kind = FORWARD_GGUF;
    target.as.gguf.base.data = base_bytes;
    target.as.gguf.base.size = base_size;
    target.as.gguf.file.data = image_bytes;
    target.as.gguf.file.size = image_size;
    target.as.gguf.request = &request;
    target.as.gguf.id = route_id;
  } else {
    target.kind = FORWARD_PACKED;
    target.as.packed.program = program;
    target.as.packed.weights = w;
    target.as.packed.nw = sizeof w;
    target.as.packed.certificate = certificate;
    target.as.packed.nc = sizeof certificate;
  }
  e = zk4_verify(&target,&offer,&claim,&c);
  free(base_bytes);
  free(image_bytes);
  status = e != ZK_OK;
  if (fprintf(stderr,"%s\n",e == ZK_OK ? "ok" : zk_code(e)) < 0) return 2;
  return status;
}

/* Read only the little-endian GGUF v3 header and its metadata.
   No tensor descriptors, payloads or inference calls. */
#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

enum { MAX_HEADER = 64 * 1024 * 1024, MAX_PAIRS = 65536,
       MAX_ITEMS = 1048576, MAX_DEPTH = 8 };
enum { U32 = 4, STR = 8, ARRAY = 9 };

typedef struct {
  int fd;
  const unsigned char *fixture;
  uint64_t size, pos, items;
} Reader;

static const char *const fields[] = {
  "general.file_type", "general.alignment", "llama.block_count",
  "llama.context_length", "llama.embedding_length", "llama.feed_forward_length"
};
enum { NFIELDS = sizeof fields / sizeof fields[0] };

typedef struct {
  uint64_t tensors, pairs, reserved;
  char arch[128];
  int seen[NFIELDS];
  uint32_t value[NFIELDS];
} Header;

/* The bounds apply to skipped data too. Never read ahead. */
static int fits(const Reader *r, uint64_t n) {
  return r->pos <= r->size && r->pos <= MAX_HEADER &&
         n <= r->size - r->pos && n <= MAX_HEADER - r->pos;
}

static int take(Reader *r, void *buf, size_t n) {
  unsigned char *out = buf;
  if (!fits(r, n)) return 0;
  if (r->fixture) {
    memcpy(out, r->fixture + r->pos, n);
    r->pos += n;
    return 1;
  }
  while (n) {
    ssize_t got = pread(r->fd, out, n, (off_t)r->pos);
    if (got < 0 && errno == EINTR) continue;
    if (got <= 0) return 0;
    out += got;
    n -= (size_t)got;
    r->pos += (uint64_t)got;
  }
  return 1;
}

static int number(Reader *r, unsigned width, uint64_t *out) {
  unsigned char b[8];
  uint64_t x = 0;
  if (width > sizeof b || !take(r, b, width)) return 0;
  while (width) x = (x << 8) | b[--width];
  *out = x;
  return 1;
}

static int label(Reader *r, char *text, size_t cap) {
  uint64_t len, i;
  if (!number(r, 8, &len) || !len || len >= cap ||
      !take(r, text, (size_t)len)) return 0;
  for (i = 0; i < len; ++i)
    if ((unsigned char)text[i] < 33 || (unsigned char)text[i] > 126) return 0;
  text[len] = '\0';
  return 1;
}

/* Bound total element visits across all nested arrays. Only inspect layout. */
static int skip_values(Reader *r, uint64_t kind, uint64_t n, unsigned depth) {
  static const unsigned char width[] = {1,1,2,2,4,4,4,1,0,0,8,8,8};
  uint64_t elem, len;
  if (kind >= sizeof width || depth > MAX_DEPTH || n > MAX_ITEMS - r->items)
    return 0;
  r->items += n;
  if (width[kind]) {
    len = n * width[kind]; /* n <= MAX_ITEMS, width <= 8 */
    if (!fits(r, len)) return 0;
    r->pos += len;
    return 1;
  }
  while (n > 0) {
    --n;
    if (kind == STR) {
      if (!number(r, 8, &len) || !fits(r, len)) return 0;
      r->pos += len;
    } else if (!number(r, 4, &elem) || !number(r, 8, &len) ||
               !skip_values(r, elem, len, depth + 1)) return 0;
  }
  return 1;
}

static int read_header(Reader *r, Header *h) {
  unsigned char magic[4];
  uint64_t version, i, kind, value;
  char key[65536];
  int j;
  memset(h, 0, sizeof *h);
  if (!take(r, magic, 4) || memcmp(magic, "GGUF", 4) ||
      !number(r, 4, &version) || version != 3 ||
      !number(r, 8, &h->tensors) || !number(r, 8, &h->pairs) ||
      h->pairs > MAX_PAIRS) return 0;
  for (i = 0; i < h->pairs; ++i) {
    if (!label(r, key, sizeof key) || !number(r, 4, &kind)) return 0;
    if (strncmp(key, "petition.", 9) == 0) ++h->reserved;
    if (strcmp(key, "general.architecture") == 0) {
      if (h->arch[0] || kind != STR || !label(r, h->arch, sizeof h->arch))
        return 0;
      continue;
    }
    for (j = 0; j < NFIELDS; ++j)
      if (strcmp(key, fields[j]) == 0) break;
    if (j == NFIELDS) {
      if (!skip_values(r, kind, 1, 0)) return 0;
    } else {
      if (h->seen[j] || kind != U32 || !number(r, 4, &value)) return 0;
      h->seen[j] = 1;
      h->value[j] = (uint32_t)value;
    }
  }
  return h->arch[0] != '\0';
}

static int inspect(const char *name) {
  Reader r = {0};
  Header h;
  struct stat st;
  int j, ok;
  r.fd = open(name, O_RDONLY | O_NONBLOCK);
  if (r.fd < 0) {
    perror("open GGUF");
    return 1;
  }
  ok = fstat(r.fd, &st) == 0 && S_ISREG(st.st_mode) && st.st_size >= 0;
  if (ok) {
    r.size = (uint64_t)st.st_size;
    ok = read_header(&r, &h);
  }
  if (close(r.fd) != 0 || !ok) {
    fprintf(stderr, "Invalid, unsupported or unreadable header at byte %llu\n",
            (unsigned long long)r.pos);
    return 1;
  }
  printf("GGUF v3 little-endian, file bytes %llu, header ends at offset %llu\n",
         (unsigned long long)r.size, (unsigned long long)r.pos);
  printf("tensors %llu, metadata pairs %llu, petition.* metadata keys %llu\n",
         (unsigned long long)h.tensors, (unsigned long long)h.pairs,
         (unsigned long long)h.reserved);
  printf("general.architecture %s\n", h.arch);
  for (j = 0; j < NFIELDS; ++j)
    if (h.seen[j]) printf("%s %u\n", fields[j], (unsigned)h.value[j]);
  return 0;
}

/* These bytes are synthetic. The final four bytes stand for unread data. */
static int self_test(void) {
  static const unsigned char sample[] =
    "GGUF\003\0\0\0" "\002\0\0\0\0\0\0\0" "\003\0\0\0\0\0\0\0"
    "\024\0\0\0\0\0\0\0general.architecture" "\010\0\0\0"
    "\005\0\0\0\0\0\0\0llama"
    "\021\0\0\0\0\0\0\0llama.block_count" "\004\0\0\0" "\001\0\0\0"
    "\012\0\0\0\0\0\0\0petition.a" "\011\0\0\0"
    "\010\0\0\0" "\001\0\0\0\0\0\0\0" "\003\0\0\0\0\0\0\0abc" "tail";
  unsigned char changed[sizeof sample];
  size_t size = sizeof sample - 1, end = size - 4, k;
  Header h;
  Reader r = {-1, sample, size, 0, 0};
  if (!read_header(&r, &h) || r.pos != end || h.tensors != 2 ||
      h.pairs != 3 || h.reserved != 1 || strcmp(h.arch, "llama") ||
      !h.seen[2] || h.value[2] != 1) return 1;
  for (k = 0; k < end; ++k) {
    Reader truncated = {-1, sample, k, 0, 0};
    if (read_header(&truncated, &h)) return 1;
  }
  for (k = 0; k < 6; ++k) {
    Reader bad = {-1, changed, size, 0, 0};
    memcpy(changed, sample, size);
    switch (k) {
      case 0: changed[0] = 'X'; break;
      case 1: changed[4] = 2; break;
      case 2: changed[23] = 255; break;
      case 3: changed[end - 23] = 99; break;
      case 4: changed[end - 12] = 255; break;
      case 5: changed[end - 4] = 255; break;
    }
    if (read_header(&bad, &h)) return 1;
  }
  printf("header tests: valid prefix, %u truncations, 6 invalid fields passed\n",
         (unsigned)end);
  return 0;
}

int main(int argc, char **argv) {
  if (argc != 2) {
    fputs("usage: gguf-header FILE | --self-test\n", stderr);
    return 2;
  }
  if (!strcmp(argv[1], "--self-test")) return self_test();
  return inspect(argv[1]);
}

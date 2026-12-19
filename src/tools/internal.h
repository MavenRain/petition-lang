#ifndef PETITION_TOOLS_INTERNAL_H
#define PETITION_TOOLS_INTERNAL_H

#include <string.h>
#include "front/check.h"
#include "tools/tools.h"

#define GUEST_ARENA_LIMIT ((size_t)1 << 30)

typedef struct {
  char *data;
  size_t used, cap;
  int failed;
} Buffer;

void append_bytes(Buffer *out, const char *p, size_t n);
void append_text(Buffer *out, const char *s);
void append_number(Buffer *out, uint64_t n);
size_t utf8_width(const unsigned char *s, size_t n);
void json_quote(Buffer *out, const char *s, size_t n);
void json_text(Buffer *out, const char *s);
int guest_format(Arena *arena, const char *text, const TokenList *tokens,
                 const DeclList *decls, const Machine *machine, Diag *diag,
                 GuestReply *reply);

#endif

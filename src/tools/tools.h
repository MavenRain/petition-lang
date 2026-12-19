/* Local source tools. No filesystem or store access. */
#ifndef PETITION_TOOLS_H
#define PETITION_TOOLS_H

#include "front/front.h"

typedef struct {
  const char *data;
  size_t size;
  char report[8192];
} GuestReply;

/* Return 0 on success, 1 for a refused guest, 2 for a read error.
   A set diagnostic carries a prior read error. For a failed format
   the reply is the same report as for check. */
int guest_reply(Arena *arena, const char *path, const char *text, size_t len,
                int format, Diag *diag, GuestReply *reply);
int mcp_stdio(FILE *input, FILE *output);
int http_test_stdio(FILE *in, FILE *out, FILE *usage);

#endif

/* The local HTTP/1.1 subset is a stream of bounded test frames. */
#ifndef PETITION_HTTP_H
#define PETITION_HTTP_H

#include "tools/wire.h"

#define HTTP_HEADER_LIMIT 4096u
#define HTTP_ID_LIMIT 64u

typedef struct {
  char headers[HTTP_HEADER_LIMIT];
  char body[REQUEST_BYTES];
  size_t size;
  const char *key, *payment;
  int is_check, close_after;
} HttpRequest;

typedef struct {
  unsigned status;
  const char *error;
} HttpFault;

/* Read one attempt. Return 0 at clean EOF and -1 on a local I/O error.
   A bad frame returns 1 with a fault. Never resync after a framing fault. */
int read_http(FILE *in, HttpRequest *request, HttpFault *fault);

#endif

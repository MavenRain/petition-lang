/* The MCP reader borrows one bounded mutable frame. */
#ifndef PETITION_WIRE_H
#define PETITION_WIRE_H

#include "tools/internal.h"

#define REQUEST_BYTES (2u * SOURCE_MAX_BYTES)
#define REQUEST_NODES 4096u
#define REQUEST_DEPTH 32u

typedef struct {
  const char *data;
  size_t size;
} Slice;

typedef enum { OBJECT, ARRAY, STRING, INTEGER, OTHER } Kind;

typedef struct Json Json;
struct Json {
  Kind kind;
  Slice key, text;
  Json *first, *next;
};

/* Decode strings in place. Use the returned lengths even for keys. */
Json *request_json(char *frame, size_t len, Json *nodes);
const Json *member(const Json *object, const char *key);
int string_is(const Json *v, const char *s);

#endif

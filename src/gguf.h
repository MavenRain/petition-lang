/* Insertion profile 1. Only a fully verified private file can be
   published. A request comes from resolved entries outside the file. */
#ifndef PETITION_GGUF_H
#define PETITION_GGUF_H

#include "rom.h"

#define GGUF_ROUTES 4u
#define GGUF_SLOT_MAX 8192u
#define GGUF_BASE_LIMIT (8u << 20)
#define GGUF_FILE_LIMIT (10u << 20)
#define GGUF_PATH_LIMIT 1024u
#define GGUF_BINDING 520u

typedef struct { const uint8_t *data; size_t size; } GgufBytes;
typedef struct { uint8_t bytes[GGUF_BINDING]; } GgufBinding;
typedef struct {
  unsigned id, slot;
  RomProgram program;
  GgufBytes weights, certificate;
  /* Present on every store release. The reader and writer check it
     against the exact file and the slot's current pair. */
  const GgufBinding *registered;
} GgufRoute;
typedef struct {
  unsigned count;
  GgufRoute entries[GGUF_ROUTES];
} GgufRequest;
typedef struct {
  const char *code;
  size_t byte;
  unsigned id;
} GgufError;

/* These functions have no writer or storage dependency. */
int gguf_base(GgufBytes base, GgufError *error);
int gguf_verify(GgufBytes base, GgufBytes file, const GgufRequest *request, GgufError *error);

/* Supply valid objects and separate size and error results. The
   writer checks the full output range for overlap with the inputs.
   An encoded buffer has no publication authority. */
int gguf_bindings(GgufBytes base, const GgufRequest *request,
                  GgufBinding out[GGUF_ROUTES], GgufError *error);
int gguf_encode(GgufBytes base, const GgufRequest *request, uint8_t *out,
                size_t capacity, size_t *size, GgufError *error);

typedef struct {
  uint8_t *data;
  size_t size;
  uint64_t device, inode;
} GgufInput;

typedef struct {
  char path[GGUF_PATH_LIMIT+16];
  const char *input, *destination;
  const GgufRequest *request;
  GgufInput original;
  uint64_t device, inode;
} GgufPending;

/* Keep the request and paths alive through publish or cancel.
   After a successful stage do exactly one of the two. */
int gguf_stage(GgufPending *file, const char *input, const char *destination,
               const GgufRequest *request, GgufError *error);
void gguf_cancel(GgufPending *file);
int gguf_publish(GgufPending *file, GgufError *error);
int gguf_check_file(const char *input, const char *file,
                    const GgufRequest *request, GgufError *error);
int gguf_bind_file(const char *input, const GgufRequest *request,
                   GgufBinding out[GGUF_ROUTES], GgufError *error);
int gguf_read_pair(const char *path, uint8_t *data, size_t size, GgufError *error);
/* Retain both bounded read-only snapshots for a forward statement.
   On success the caller frees each data buffer after verification. */
int gguf_read_images(const char *path, const char *file, GgufInput *base,
                     GgufInput *candidate, GgufError *error);
int gguf_regular(const char *path);
#endif

#ifndef PETITION_STORE_TARGET_H
#define PETITION_STORE_TARGET_H

#include "front/check.h"
#include "front/front.h"
#include "stark.h"
#include "gguf.h"

/* Pass NULL for the program identity or two paths for a checked target. */
int source_stark(Arena *arena, const DeclList *ds, const Machine *m, const char *entry,
                 char **files, StarkTarget *out, Diag *diag);

/* Accept zero files to compile, one to issue, or two to verify. */
int source_target(Arena *arena, const DeclList *ds, const Machine *m, const char *entry,
                  int count, char **files, const uint8_t **out, size_t *size, Diag *diag);
int source_gguf(Arena *arena, const DeclList *ds, const Machine *m, int write,
                int count, char **args, Diag *diag);
int source_routes(Arena *arena, const DeclList *ds, const Machine *m, const char *name,
                  int count, char **args, GgufRequest *request, unsigned *id, Diag *diag);

#endif

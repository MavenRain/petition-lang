#ifndef PETITION_STORE_TARGET_H
#define PETITION_STORE_TARGET_H

#include "front/check.h"
#include "front/front.h"

/* Accept zero files to compile, one to issue, or two to verify. */
int source_target(Arena *arena, const DeclList *ds, const Machine *m, const char *entry,
                  int count, char **files, const uint8_t **out, size_t *size, Diag *diag);

#endif

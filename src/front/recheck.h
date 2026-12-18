#ifndef PETITION_RECHECK_H
#define PETITION_RECHECK_H

#include "front/core.h"

/* Private to the edit pass. The store checks an old context in this
   arena, compares resolved records and keeps all global ordinals fixed.
   A cold replay checks the result before publication. */
typedef enum { CHECK_BOTH, KEEP_TYPE, KEEP_BOTH } Reuse;
typedef struct {
  const Machine *old;
  Reuse *use; /* One per old definition, including the domain prefix. */
  unsigned types_kept, bodies_kept;
} Recheck;

int recheck_program(Arena *arena, const DeclList *decls, Machine *m, Diag *diag,
                    Recheck *plan);
const DefInfo *prior_definition(Machine *m, Recheck *plan, int *keep_body);

#endif

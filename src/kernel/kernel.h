/* A separate proof profile. No kernel variable is a kit entry. */
#ifndef PETITION_KERNEL_H
#define PETITION_KERNEL_H

#include "front/recheck.h"

int kernel_type_head(const Term *t);
int kernel_reserved(const char *name);
int kernel_program(Machine *m, const DeclList *decls, size_t first);
int recheck_kernel(Machine *m, const DeclList *decls, size_t first, Recheck *plan);

#endif

/* A separate proof profile. No kernel variable is a kit entry. */
#ifndef PETITION_KERNEL_H
#define PETITION_KERNEL_H

#include "front/recheck.h"
#include "lookup.h"

int kernel_type_head(const Term *t);
int kernel_case_law(const Term *t);
int kernel_link_law(const Term *t);
int kernel_address_law(const Term *t);
const LookupTable *kernel_table(const Machine *m, const char *name, int *line, int *col);
int kernel_reserved(const char *name);
int kernel_reserved_in_kit(const char *name);
int kernel_program(Machine *m, const DeclList *decls, size_t first);
int recheck_kernel(Machine *m, const DeclList *decls, size_t first, Recheck *plan);

#endif

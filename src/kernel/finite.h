#ifndef PETITION_FINITE_H
#define PETITION_FINITE_H

#include "kernel/internal.h"

/* A two-point fibre gives four ordered observations. Each occurs twice.
   A table in a checked cell contains class numbers, never positions. */
#define POSITIONS 8u
#define CLASSES 4u
#define ELEMENTS 6u
#define CASE_LIMIT 4096u

Type *table_type(Kernel *k, FiniteKind kind, Cell *a, Cell *b);
Cell *new_table(Kernel *k, Type *type);
Cell *diagram(Kernel *k, FiniteKind kind, Cell *a, Cell *b);
Cell *require_kind(Kernel *k, const Term *t, FiniteKind kind);
Cell *require_class(Kernel *k, const Term *t);
void require_index(Kernel *k, const Term *site, Cell *actual, Cell *expected);
unsigned position(Kernel *k, const Term *t, unsigned size);
Form rows(Kernel *k, const Term *t, unsigned n);
void read_row(Kernel *k, const Term *t, unsigned n, unsigned bound, uint8_t *out);
void descend_row(Kernel *k, const Term *t, const uint8_t *source, const uint8_t *target,
                 uint8_t *out);

uint8_t observation_pair(unsigned front, unsigned rear);
uint8_t turn(uint8_t q);
Cell *cell_operation(Kernel *k, Form f);
Cell *action_operation(Kernel *k, Form f);

#endif

/* The kit admits scalar calls only through a prepared plan. */
#ifndef PETITION_PLAN_H
#define PETITION_PLAN_H

#include "front/check.h"

const Value *plan_op(Machine *m, Op op, const Value *a, const Value *b, const Value *c);
const Value *plan_fold(Machine *m, const Value *step, const Value *initial, const Value *count);
int plan_stuck(Machine *m, Op op, uint32_t inst);
int prepare_kit_output(Machine *m, const char **text, size_t *len);
int plan_program(Machine *m);
int plan_eval(Machine *m, const DefInfo *def, char *const *args, int count, FILE *out);

#endif

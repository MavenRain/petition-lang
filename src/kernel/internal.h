#ifndef PETITION_CUBE_H
#define PETITION_CUBE_H

#include <setjmp.h>
#include <string.h>
#include "kernel/kernel.h"

#define DIMENSIONS 5u
#define VERTICES (1u << DIMENSIONS)
#define WIDTH 8u
#define ARGS 12u
#define CUBE_WORK 1000000u
#define K_DEPTH 96u

typedef struct {
  const char *name;
  const Term *arg[ARGS];
  unsigned count;
} Form;

/* The label and the cardinality are part of a code. Trunc retains the
   exact source code, even for a proposition with one inhabitant. */
typedef struct {
  uint16_t label;
  uint8_t size, trunc;
} Fiber;

typedef struct { uint8_t at[WIDTH]; } Perm;
typedef struct {
  Fiber fiber;
  Perm map;
  uint8_t element;
} Point;

typedef enum { U_SMALL, U_LARGE, EL, EQUIV, PATH, TWIST_LAW } Sort;
typedef struct Cell Cell;
typedef struct Type Type;
struct Type {
  Sort sort;
  Cell *left, *right;
  Type *family;
};

/* For a small code map goes from one common numbering to the fibre at
   this vertex. For an equivalence it goes from left to right. For a
   path line retains the full cell in one more dimension. */
struct Cell {
  Type *type;
  unsigned dims;
  Cell *line;
  Point at[];
};

typedef struct {
  unsigned from, to;
  unsigned index[VERTICES];
} Sub;

typedef struct { uint32_t row[VERTICES]; } Face;

typedef struct Local Local;
struct Local {
  const char *name;
  Cell *value;
  const Local *prev;
};

typedef struct {
  Machine *m;
  jmp_buf stop;
  const DeclList *decls;
  const Decl *decl;
  const Term *site;
  Cell **defs;
  Recheck *plan;
  const Local *locals;
  const char *dim[DIMENSIONS];
  unsigned dims, work;
} Kernel;

/* Failure leaves the machine unchecked. All objects live in its arena. */
void refuse(Kernel *k, const char *code, const char *cause);
void *allocate(Kernel *k, size_t bytes);
void charge(Kernel *k, unsigned amount);
Form form(Kernel *k, const Term *t);
int is(Form f, const char *name, unsigned arity);
unsigned literal(Kernel *k, const Term *t, unsigned max);
void binder(Kernel *k, const Term *t);
void extend(Kernel *k, const Term *t);
uint32_t dimension(Kernel *k, const Term *t);
Face *face(Kernel *k, const Term *t);

unsigned size_of(Fiber f);
int same_code(Fiber a, Fiber b);
Perm identity(void);
Perm compose(Perm after, Perm before);
Perm inverse(Perm p);
int same_map(Perm a, Perm b);
Perm across(const Cell *a, unsigned u, unsigned v);
Type *type_of(Kernel *k, Sort sort, Cell *left, Cell *right);
Cell *cell(Kernel *k, Type *type, unsigned dims);
Sub section(Kernel *k, unsigned dims, uint32_t r);
Sub weaken(Kernel *k, unsigned from, unsigned to);
Type *subst_type(Kernel *k, Type *t, const Sub *s);
Cell *subst(Kernel *k, Cell *x, const Sub *s);
int convert_type(Kernel *k, Type *a, Type *b);
int convert(Kernel *k, Cell *a, Cell *b);
void check_section(Kernel *k, Cell *x);
void check_equiv(Kernel *k, Cell *e);
Type *read_type(Kernel *k, const Term *t);
Cell *infer_cell(Kernel *k, const Term *t);
Cell *check_cell(Kernel *k, const Term *t, Type *expected);
Cell *expect(Kernel *k, const Term *t, Sort sort);
Cell *make_path(Kernel *k, Type *type, Cell *line);
Cell *make_ua(Kernel *k, Cell *e);
Cell *system_term(Kernel *k, Form f);
Cell *twist_law(Kernel *k, const Decl *d);

#endif

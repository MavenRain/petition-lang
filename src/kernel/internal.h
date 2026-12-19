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
  /* Immutable after formation. Substitution can share the bytes. */
  uint8_t *table;
} Point;

typedef enum {
  U_SMALL, U_LARGE, EL, EQUIV, PATH, TWIST_LAW, FINITE, CASE_LAW, LINK, LINK_LAW, ADDRESS_LAW
} Sort;
typedef enum {
  L_CODEBASE, L_ISSUES, L_DISCUSSIONS, L_PULLS, L_SPELLING, L_BYTES,
  L_OWNER, L_REPO_NAME, L_TAG, L_PARSED, L_PROD, L_LOOKUP
} LinkKind;
typedef enum {
  Q_TABLE, Q_ADDRESS, Q_ROM, Q_GGUF, Q_POSITION, Q_OCTET, Q_STOP, Q_SYMBOL, Q_STATE, Q_OUTPUT, Q_TRACE
} LookupKind;
typedef struct {
  LookupKind kind;
  uint8_t rows, bound, route;
} LookupIndex;
typedef enum { BASE_CONTEXT, SPELL_CONTEXT, PATH_CONTEXT } LinkContext;
typedef struct LinkValue LinkValue;
typedef enum {
  VIEW, CELL_Q, DUAL_Q, ARROW, STEP, PROBE, LIFT, MONOID, MEMBER, ACTION
} FiniteKind;
typedef struct Cell Cell;
typedef struct Type Type;
typedef struct CasePart CasePart;
/* The inputs of a checked family and its exact observation types. */
struct CasePart {
  Type *type;
  const Term *a, *b;
  CasePart *first, *second;
};
struct Type {
  Sort sort;
  Cell *left, *right;
  Type *family;
  int dependent;
  FiniteKind kind;
  unsigned bytes;
  CasePart *shape;
  LinkKind link_kind;
  LookupIndex lookup;
  LinkContext prefix;
  unsigned leaves;
  Type *first, *second;
};

/* For a small code map goes from one common numbering to the fibre at
   this vertex. For an equivalence it goes from left to right. For a
   path line retains the full cell in one more dimension. */
struct Cell {
  Type *type;
  unsigned dims;
  unsigned cases;
  Cell *line;
  /* A discrete section has one value for every vertex. Its indices
     are cells in the type and are still subject to substitution. */
  const LinkValue *link;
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
  int words_checked, grammar_checked;
} Kernel;

/* Failure leaves the machine unchecked. All objects live in its arena. */
#if defined(__clang__) || defined(__GNUC__)
__attribute__((noreturn))
#endif
void refuse(Kernel *k, const char *code, const char *cause);
void *allocate(Kernel *k, size_t bytes);
void charge(Kernel *k, unsigned amount);
Form form(Kernel *k, const Term *t);
int is(Form f, const char *name, unsigned arity);
unsigned literal(Kernel *k, const Term *t, unsigned max);
void binder(Kernel *k, const Term *t);
void fresh_binder(Kernel *k, const Term *t);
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
int finite_head(const char *name);
int finite_reserved(const char *name);
const char *finite_name(FiniteKind kind);
Type *finite_type(Kernel *k, Form f);
Cell *finite_term(Kernel *k, Form f);
Cell *case_law(Kernel *k, const Decl *d);
int link_head(const char *name);
int link_reserved(const char *name);
Type *link_type(Kernel *k, Form f);
Cell *link_term(Kernel *k, Form f);
Cell *link_law(Kernel *k, const Decl *d);
Cell *address_law(Kernel *k, const Decl *d);
Cell *lookup_term(Kernel *k, Form f);
int link_equal(Kernel *k, const Type *t, const LinkValue *x, const LinkValue *y);
void word_basis(Kernel *k);

#endif

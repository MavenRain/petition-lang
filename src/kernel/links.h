#ifndef PETITION_LINKS_H
#define PETITION_LINKS_H

#include "kernel/internal.h"
#include "kernel/url.h"
#include "rom.h"

#define LINK_LEAVES 8u
#define LINK_WIDTH (LINK_LEAVES * (LINK_LIMIT + 1u))

/* One variable for an arbitrary normalized pair. A second variable
   carries the independent case choices of an accepted spelling. */
typedef enum { CONCRETE, GENERIC_BASE, GENERIC_SPELLING } LinkForm;
/* The type selects the arm and retains the complete index. Stop
   has one inhabitant and needs no payload. */
typedef union {
  const LookupTable *table;
  const RomObservations *rom;
  LookupAddress address;
  uint8_t position, octet;
  uint16_t symbol;
  LookupState state;
  const LookupOutput *output;
  const LookupTrace *trace;
} LookupValue;
struct LinkValue {
  LinkForm form;
  UrlKind tag;
  UrlError error;
  const Repository *repo;
  ByteSlice bytes;
  const LinkValue *first, *second;
  LookupValue lookup;
};

const char *link_name(LinkKind kind);
const char *link_error(UrlError e);
Cell *link_parameter(Kernel *k, Type *t, LinkForm form);
Type *link_product(Kernel *k, const Term *site, Type *a, Type *b);
Cell *link_wrap(Kernel *k, Type *t, const LinkValue *v);
int lookup_head(const char *name);
int lookup_reserved(const char *name);
const char *lookup_name(LookupKind kind);
Type *lookup_type(Kernel *k, Form f);
int lookup_equal(Kernel *k, LookupKind kind, const LookupValue *a, const LookupValue *b);

#endif

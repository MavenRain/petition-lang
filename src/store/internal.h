#ifndef PETITION_STORE_INTERNAL_H
#define PETITION_STORE_INTERNAL_H

#include <string.h>
#include "front/check.h"
#include "front/front.h"
#include "front/recheck.h"
#include "kernel/kernel.h"
#include "store/store.h"
#include "gguf.h"

#define STORE_SLOTS 8192
#define PROFILE_SLOTS 4096
#define NAME_LIMIT 63
#define PATH_LIMIT 1024
#define RECORD_LIMIT (16u << 20)
#define TERM_LIMIT (1u << 18)
#define STORE_DEPTH 1000
#define RULES ROM_RULES
#define RECORD_VERSION ROM_RECORD
#define RECORD_HEADER 13u

typedef enum { KIT = 1, KERNEL = 2 } Profile;
typedef enum { DEFINITION, TEST, CONTRACT } Role;
typedef struct Ref Ref;
struct Ref {
  int target;
  int in_type;
  Ref *next;
};

typedef struct {
  unsigned char *p;
  size_t size, capacity;
} Blob;

typedef struct {
  Blob bytes, sites;
  unsigned char digest[32];
  char hex[65];
  size_t type_end;
  Ref *first, *last;
} Record;

typedef struct {
  Decl decl;
  const char *source;
  int id;
  Profile profile;
  Role role;
  int subject, proof;
  Record old, now;
  int edit, affected, parent;
} Slot;

typedef struct {
  unsigned affected, tests, contracts, proofs;
  unsigned types_kept, bodies_checked;
} Counts;

typedef struct {
  sqlite3 *db;
  Arena arena;
  Diag diag;
  Machine domain;
  Machine checked_kernel;
  DeclList prefix;
  Slot *slots; /* IDs start at 1. Slot 0 is absent. */
  int count, focus, root;
  int *names;
  unsigned nodes[3];
  Counts counts;
  const char *source;
  const char *request;
  char *answer;
  const uint8_t *binary;
  size_t binary_size;
  GgufPending *pending;
} Store;

void *space(Store *s, size_t size);
int fault(Store *s, const char *code, const char *cause);
int invalid(Store *s);
int sql_error(Store *s);
int execute(Store *s, const char *sql);
int prepare(Store *s, sqlite3_stmt **q, const char *sql);
int complete(Store *s, sqlite3_stmt *q, int ok);
int open_schema(Store *s, int create);
int load_rows(Store *s);
int write_rows(Store *s);
int rename_binding(Store *s, const char *old, const char *name);
int query_store(Store *s, const char *form, const char *arg);

void fingerprint(Record *r);
int append_ref(Store *s, Record *r, int target, int in_type);
int decode(Store *s, Slot *slot);
int encode(Store *s, Slot *slot);
int same_type(const Slot *slot);
int token_width(const Slot *slot, int line, int col);

int name_slot(Store *s, const char *name);
int valid_name(Store *s, Profile p, const char *name);
int register_slot(Store *s, Slot *slot);
int start_context(Store *s);
int check_all(Store *s);
int source_entries(Store *s, const DeclList *ds);
int source_key(Store *s, const DeclList *ds, const char *entry, uint8_t key[32]);
int target_command(Store *s, int count, char **args);
int linked_pair(Store *s, GgufRoute *route);
int route_command(Store *s, int count, char **args);
int publish_routes(Store *s);
int propose(Store *s, int count, char **args);

#endif

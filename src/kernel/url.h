#ifndef PETITION_URL_H
#define PETITION_URL_H

#include <stddef.h>
#include <stdint.h>

#define OWNER_LIMIT 39u
#define REPO_LIMIT 100u
#define PREFIX_SIZE 19u
#define BASE_LIMIT 159u
#define LINK_LIMIT 171u

typedef enum { URL_BASE, URL_ISSUES, URL_DISCUSSIONS, URL_PULLS } UrlKind;
typedef enum { URL_PRESERVE, URL_CANONICAL } UrlCase;
typedef enum {
  URL_OK, URL_TOO_LONG, URL_BAD_PREFIX, URL_BAD_OWNER, URL_BAD_REPO,
  URL_BAD_SUFFIX, URL_WRONG_KIND, URL_WRONG_REPO
} UrlError;

typedef struct {
  uint8_t owner_size, name_size;
  unsigned char owner[OWNER_LIMIT], name[REPO_LIMIT];
} Repository;

/* A successful parse writes the two normalized fields. A collection
   requires the expected repository. A failed call writes nothing. */
UrlError url_parse(const unsigned char *p, size_t n, UrlKind want,
                   const Repository *expected, Repository *out);
int url_same(const Repository *a, const Repository *b);
unsigned char url_fold(unsigned char c);
const char *url_suffix(UrlKind kind);
/* Return an exact byte count without a terminator. Zero means failure. */
size_t url_render(unsigned char *p, size_t cap, const Repository *r, UrlKind kind);
/* The input spelling is a codebase. Check its membership again
   before appending the selected suffix or folding either name. */
size_t url_spell(unsigned char *p, size_t cap, const Repository *r, UrlKind kind,
                 const unsigned char *base, size_t n, UrlCase mode);

/* Charge both byte tables, the two state tables, all suffix pairs
   and eight bounded operations per pair of lengths and tag. */
#define URL_PROOF_COST (256u * (2u + 4u + 9u) + 16u + 8u * 4u * OWNER_LIMIT * REPO_LIMIT)
int url_prove(void);

#endif

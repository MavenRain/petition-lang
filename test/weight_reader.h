/* Reconstruct the three PTN records of examples/lookup.lang. This test
   executable links the reader without the compiler or the store codec. */
#include "rom.h"
#include "store/hash.h"

static void record_key(const char *type, const char *ctor, const uint8_t *prior,
                       int indexed, const char *literal, uint8_t *key) {
  uint8_t bytes[512] = {'P','T','N',2,2,0,0,0,6,0,0,0,0};
  size_t n = 13;
  unsigned body;
  for (body = 0; body < 2; body++) {
    const char *name = body ? ctor : type;
    size_t len = strlen(name);
    unsigned i, apps = !!prior + 2*indexed + (body && literal);
    need(len < 32 && n+200 < sizeof bytes,"small PTN record");
    for (i = 0; i < apps; i++) bytes[n++] = 5;
    bytes[n++] = 1;
    n += 3;
    bytes[n++] = (uint8_t)len;
    memcpy(bytes+n,name,len);
    n += len;
    if (prior) {
      bytes[n++] = 2;
      memcpy(bytes+n,prior,32);
      n += 32;
    }
    if (indexed) {
      for (i = 3; i <= 4; i++) {
        bytes[n++] = 3;
        n += 7;
        bytes[n++] = (uint8_t)i;
      }
    }
    if (!body) {
      need(n-13 < 256,"type length fits");
      bytes[12] = (uint8_t)(n-13);
    } else if (literal) {
      len = strlen(literal);
      need(len < 100,"short literal");
      bytes[n++] = 10;
      n += 3;
      bytes[n++] = (uint8_t)len;
      memcpy(bytes+n,literal,len);
      n += len;
    }
  }
  store_digest(bytes,n,key);
}

static void reader_only(const char *weights, const char *cases) {
  static const char frame[] =
    "PIT1/1/1|https://github.com/acme/shop/issues|030401010002010200ffffff04007f80ff";
  const uint8_t *w = (const uint8_t *)weights, *c = (const uint8_t *)cases;
  uint8_t base[32], issues[32];
  LookupTable table;
  RomProgram p;
  LookupBudget limits = {1,5,5,TRACE_LIMIT};
  Repository repo = {4,4,{'a','c','m','e'},{'s','h','o','p'}};
  record_key("Codebase","codebase",NULL,0,"https://github.com/Acme/Shop",base);
  record_key("Issues","issuesOf",base,0,NULL,issues);
  record_key("IssueTable","tableOf",issues,1,frame,p.key);
  p.table = &table;
  need(lookup_prepare(&table,&repo,3,4,(const uint8_t *)frame,sizeof frame-1,limits) == LK_OK,
       "independent PIT frame");
  need(!memcmp(p.key,w+20,32) && !memcmp(p.key,c+20,32),"resolved entry and dependency keys");
  need(rom_check(&p,w,5559,c,236) == ROM_OK,"separate reader accepts the files");
  record_key("Codebase","codebase",NULL,0,"https://github.com/acme/shop",base);
  record_key("Issues","issuesOf",base,0,NULL,issues);
  record_key("IssueTable","tableOf",issues,1,frame,p.key);
  need(rom_check(&p,w,5559,c,236) == W_PROGRAM,"same PIT bytes, different resolved source");
  puts("S7 separate reader checked the PTN dependency keys, PTW and PTC");
}

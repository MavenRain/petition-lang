/* Interpose zk_forget in zk_witness.c and zk4_commit.c without reading
   dead stack frames. Each spy capture runs inside the live call before
   delegating to the real volatile zero-fill in zk_transcript.c. */
#include "zk4_internal.h"
#include <stddef.h>
#include <stdio.h>

typedef enum {
  SPY_OFF,
  SPY_UNSIGNED,
  SPY_VALUE_ROW,
  SPY_RECORD
} SpyMode;

enum { SPY_CAP = 256 };

static SpyMode spy_mode = SPY_OFF;
static size_t spy_sizes[SPY_CAP];
static unsigned spy_nsizes;
static unsigned spy_uvals[SPY_CAP];
static unsigned spy_nuvals;
static unsigned spy_coins_count;
static unsigned spy_coins_used;
static unsigned spy_overflow;

static void spy_reset(SpyMode mode) {
  spy_mode = mode;
  spy_nsizes = 0;
  spy_nuvals = 0;
  spy_coins_count = 0;
  spy_coins_used = 0;
  spy_overflow = 0;
}

static void spy_stop(void) {
  spy_mode = SPY_OFF;
}

static void spy_zk_forget(void *data, size_t size) {
  if (spy_mode != SPY_OFF && data) {
    if (spy_nsizes < SPY_CAP) spy_sizes[spy_nsizes++] = size;
    else spy_overflow++;
    switch (spy_mode) {
      case SPY_OFF:
        break;
      case SPY_UNSIGNED:
      case SPY_VALUE_ROW:
        if (size == sizeof(unsigned)) {
          if (spy_nuvals < SPY_CAP) {
            unsigned v = 0;
            memcpy(&v,data,sizeof v);
            spy_uvals[spy_nuvals++] = v;
          } else spy_overflow++;
        }
        break;
      case SPY_RECORD:
        if (size == sizeof(ZCoins)) {
          unsigned used = 0;
          memcpy(&used,(const uint8_t *)data+offsetof(ZCoins,used),sizeof used);
          spy_coins_count++;
          spy_coins_used = used;
        }
        break;
    }
  }
  zk_forget(data,size);
}

#define zk_forget spy_zk_forget
#include "zk_witness.c"
#include "zk4_commit.c"
#undef zk_forget

static unsigned checks;
static unsigned failures;

static void require(int ok, int line, const char *what) {
  checks++;
  if (!ok) {
    fprintf(stderr,"PTZ4 scrub fatal line %d, %s\n",line,what);
    exit(1);
  }
}

static void expect(int ok, int line, const char *what) {
  checks++;
  if (!ok) {
    fprintf(stderr,"PTZ4 scrub line %d, %s\n",line,what);
    failures++;
  }
}

#define MUST(x) require((x),__LINE__,#x)
#define WANT(x) expect((x),__LINE__,#x)

static unsigned spy_size_count(size_t size) {
  unsigned i, n = 0;
  for (i = 0; i < spy_nsizes; i++)
    if (spy_sizes[i] == size) n++;
  return n;
}

static unsigned spy_unsigned_matches(unsigned value) {
  unsigned i, n = 0;
  for (i = 0; i < spy_nuvals; i++)
    if (spy_uvals[i] == value) n++;
  return n;
}

static int zero_bytes(const void *data, size_t n) {
  const uint8_t *p = data;
  while (n) if (p[--n]) return 0;
  return 1;
}

static LookupTable table;
static RomWeights weights;
static RomCertificate cert;
static ForwardTarget target;
static Zk4Offer offer;
static ZPoint trace[Z_K];

static void prepare(void) {
  static const uint8_t wire[] =
    "PIT1/1/1|https://github.com/a/x/issues|0402"
    "01010200ff" "ffff0200ff" "020100" "01020100";
  Repository repo = {1,1,{'a'},{'x'}};
  LookupBudget limits = {1,64,64,557};
  StarkTarget *pair = &target.as.packed;
  memset(&target,0,sizeof target);
  MUST(lookup_prepare(&table,&repo,4,2,wire,sizeof wire-1,limits) == LK_OK);
  target.kind = FORWARD_PACKED;
  pair->program.table = &table;
  MUST(rom_compile(&pair->program,&weights,&cert) == ROM_OK);
  pair->weights = weights.bytes;
  pair->nw = weights.size;
  pair->certificate = cert.bytes;
  pair->nc = cert.size;
  MUST(zk4_offer(&pair->program,&offer) == ZK_OK);
}

/* F-01: live_trace and z4_witness scrub the secret row index on every exit. */
static void scrub_witness(void) {
  const RomProgram *p = &target.as.packed.program;
  const unsigned row = 3;
  Zk4Opening input;
  Zk4OutputOpening out;
  Zk4Claim c;
  ZStatement s;
  struct Z4Boundary bound;
  int ok;

  memset(&c,0,sizeof c);
  MUST(zk4_commit(p,&offer,table.records[row].token,&input,&c.input) == ZK_OK);
  MUST(zk4_commit_output(p,&offer,&input,&out,&c.as.commitment) == ZK_OK);

  /* Committed mode (Z_WIDE) success: input live_trace, output live_trace, z4_witness. */
  c.mode = ZK4_COMMITTED;
  MUST(z4_statement(&s,&bound,&target,&offer,&c) == ZK_OK);
  MUST(s.layout.width == Z_WIDE);
  spy_reset(SPY_UNSIGNED);
  ok = z4_witness(trace,&s,&input,row,&out);
  spy_stop();
  MUST(!spy_overflow);
  MUST(ok == 1);
  MUST(spy_size_count(Z_WIDTH*sizeof(uint64_t)) == 2);
  WANT(spy_unsigned_matches(row) == 3);

  /* Stop mismatch in input live_trace: input live_trace, z4_witness. */
  bound.input.block[row][0][0] ^= 1;
  spy_reset(SPY_UNSIGNED);
  ok = z4_witness(trace,&s,&input,row,&out);
  spy_stop();
  bound.input.block[row][0][0] ^= 1;
  MUST(!spy_overflow);
  MUST(!ok);
  MUST(spy_size_count(Z_WIDTH*sizeof(uint64_t)) == 1);
  WANT(spy_unsigned_matches(row) == 2);

  /* Committed mode with NULL result opening: input live_trace, z4_witness. */
  spy_reset(SPY_UNSIGNED);
  ok = z4_witness(trace,&s,&input,row,NULL);
  spy_stop();
  MUST(!spy_overflow);
  MUST(!ok);
  MUST(spy_size_count(Z_WIDTH*sizeof(uint64_t)) == 1);
  WANT(spy_unsigned_matches(row) == 2);

  /* Public mode (Z_WIDTH) success: input live_trace, z4_witness. */
  memset(&c.as,0,sizeof c.as);
  c.mode = ZK4_PUBLIC;
  c.as.output = table.records[row].payload;
  MUST(z4_statement(&s,&bound,&target,&offer,&c) == ZK_OK);
  MUST(s.layout.width == Z_WIDTH);
  spy_reset(SPY_UNSIGNED);
  ok = z4_witness(trace,&s,&input,row,NULL);
  spy_stop();
  MUST(!spy_overflow);
  MUST(ok == 1);
  MUST(spy_size_count(Z_WIDTH*sizeof(uint64_t)) == 1);
  WANT(spy_unsigned_matches(row) == 2);

  /* Predicate mode (Z_WIDTH) success: input live_trace, z4_witness. */
  memset(&c.as,0,sizeof c.as);
  c.mode = ZK4_PREDICATE;
  MUST(zk_parse_predicate("nonempty",&c.as.predicate) == ZK_OK);
  MUST(z4_statement(&s,&bound,&target,&offer,&c) == ZK_OK);
  MUST(s.layout.width == Z_WIDTH);
  spy_reset(SPY_UNSIGNED);
  ok = z4_witness(trace,&s,&input,row,NULL);
  spy_stop();
  MUST(!spy_overflow);
  MUST(ok == 1);
  MUST(spy_size_count(Z_WIDTH*sizeof(uint64_t)) == 1);
  WANT(spy_unsigned_matches(row) == 2);

  /* Early rejection on disallowed row: z4_witness only. */
  s.allowed[row] = 0;
  spy_reset(SPY_UNSIGNED);
  ok = z4_witness(trace,&s,&input,row,NULL);
  spy_stop();
  s.allowed[row] = 1;
  MUST(!spy_overflow);
  MUST(!ok);
  MUST(spy_size_count(Z_WIDTH*sizeof(uint64_t)) == 0);
  WANT(spy_unsigned_matches(row) == 1);

  /* Early rejection on out-of-range row: z4_witness only. */
  spy_reset(SPY_UNSIGNED);
  ok = z4_witness(trace,&s,&input,LOOKUP_ROWS,NULL);
  spy_stop();
  MUST(!spy_overflow);
  MUST(!ok);
  MUST(spy_size_count(Z_WIDTH*sizeof(uint64_t)) == 0);
  WANT(spy_unsigned_matches(LOOKUP_ROWS) == 1);
}

/* F-09 (1): zk4_open_output scrubs loop index i on early padding failure. */
static void scrub_open_output(void) {
  const RomProgram *p = &target.as.packed.program;
  Zk4Opening input;
  Zk4InputId in_id;
  Zk4OutputOpening out;
  Zk4OutputId out_id;
  LookupOutput opened;
  ZkError e;

  /* Row 0 has a 2-byte payload (00 ff), matching table.bound == 2. */
  MUST(zk4_commit(p,&offer,table.records[0].token,&input,&in_id) == ZK_OK);
  MUST(zk4_commit_output(p,&offer,&input,&out,&out_id) == ZK_OK);
  MUST(out.bytes[0] == 2);
  out.bytes[17] = 1;
  memset(&opened,0x5a,sizeof opened);

  spy_reset(SPY_UNSIGNED);
  e = zk4_open_output(p,&offer,&out_id,&out,&opened);
  spy_stop();

  MUST(!spy_overflow);
  MUST(e == ZK_OPENING);
  MUST(zero_bytes(&opened,sizeof opened));
  WANT(spy_unsigned_matches(17) == 1);
}

/* F-09 (2): z4_value_row scans all table rows and scrubs index i and pointer v. */
static void scrub_value_row(void) {
  size_t ptr_size = sizeof(const LookupOutput *);
  size_t uint_size = sizeof(unsigned);
  unsigned row = LOOKUP_ROWS;
  int found;

  spy_reset(SPY_VALUE_ROW);
  found = z4_value_row(&table,&table.records[2].payload,&row);
  spy_stop();

  MUST(!spy_overflow);
  MUST(found == 1 && row == 2);
  WANT(spy_unsigned_matches(table.n) == 1);
  WANT(spy_size_count(ptr_size) == (ptr_size == uint_size ? 2u : 1u));
}

/* F-09 (3): z4_record scrubs pad, v, and the ZCoins stream state s. */
static void scrub_record(void) {
  enum { COLS = 188 };
  uint8_t seed[ZK4_SEED];
  uint8_t tape[Z4_KEY_BYTES];
  uint8_t record[Z4_RECORD];
  Z4Key key;
  ZPoint point;
  unsigned i;
  int ok;

  for (i = 0; i < ZK4_SEED; i++) seed[i] = (uint8_t)(i*73u+59u);
  memset(tape,0,sizeof tape);
  for (i = 0; i < Z4_MAX_COLS+Z4_CHECKS; i++) z_store(tape+4*i,2u*(Z_P-1u-i));
  memset(&point,0,sizeof point);
  for (i = 0; i < Z4_MAX_COLS; i++) point.v[i] = (Zp)(Z_P-1u-i*101u);
  MUST(z4_key(&key,tape,COLS));

  spy_reset(SPY_RECORD);
  ok = z4_record(record,&key,&point,COLS,seed);
  spy_stop();

  MUST(!spy_overflow);
  MUST(ok == 1);
  WANT(spy_size_count(Z4_PAD) == 1);
  WANT(spy_size_count(sizeof(Zp)*(Z4_MAX_COLS+Z4_CHECKS)) == 1);
  WANT(spy_size_count(sizeof(ZCoins)) == 1);
  WANT(spy_coins_count == 1);
  WANT(spy_coins_used >= 4u*(COLS+Z4_CHECKS) && spy_coins_used <= Z4_PAD);
}

int main(void) {
  prepare();
  scrub_witness();
  scrub_open_output();
  scrub_value_row();
  scrub_record();
  if (failures) {
    fprintf(stderr,"PTZ4 scrub failed, %u/%u checks\n",failures,checks);
    return 1;
  }
  printf("PTZ4 scrub, %u checks\n",checks);
  return 0;
}

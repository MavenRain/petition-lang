/* Two distinct processes exchange classical PTZ4 messages. The verifier
   has its own offer and claim. Mutate received bytes only in the test. */
#define _DARWIN_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#include "zk4_internal.h"
#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <unistd.h>

static unsigned checks;
static void check(int ok, int line, const char *what) {
  if (!ok) {
    fprintf(stderr,"PTZ4 test line %d, %s\n",line,what);
    exit(1);
  }
  checks++;
}
#define MUST(x) check((x),__LINE__,#x)

static LookupTable table;
static RomWeights weights;
static RomCertificate cert;
static ForwardTarget target;
static Zk4Offer offer;
static Zk4Opening input;
static Zk4OutputOpening result;
static Zk4Claim claim;
static ZDomain wire_domain;
static Zp wire_v[2*Z_K];

static void prepare(void) {
  static const uint8_t wire[] =
    "PIT1/1/1|https://github.com/a/x/issues|0402"
    "01010200ff" "ffff0200ff" "020100" "01020100";
  Repository repo = {1,1,{'a'},{'x'}};
  LookupBudget limits = {1,64,64,557};
  StarkTarget *pair = &target.as.packed;
  MUST(lookup_prepare(&table,&repo,4,2,wire,sizeof wire-1,limits) == LK_OK);
  target.kind = FORWARD_PACKED;
  pair->program.table = &table;
  MUST(rom_compile(&pair->program,&weights,&cert) == ROM_OK);
  pair->weights = weights.bytes;
  pair->nw = weights.size;
  pair->certificate = cert.bytes;
  pair->nc = cert.size;
  MUST(z_domain(&wire_domain));
  MUST(zk4_offer(&pair->program,&offer) == ZK_OK);
  MUST(zk4_commit(&pair->program,&offer,257,&input,&claim.input) == ZK_OK);
  claim.mode = ZK4_PUBLIC;
  claim.as.output = table.records[0].payload;
}

typedef enum {
  CLEAN, HEADER, FIELD, SHORT, POINT, REPLY, SECOND, OLD_COINS,
  BATCH_TAIL, POINT_FIELD, POINT_VEC,
  REPLY_B_FIELD, REPLY_F_FIELD, REPLY_FOLD_DEG, REPLY_FOLD_BLEND, REPLY_AIR,
  SECOND_BATCH_FIELD, SECOND_AIR,
  SECOND_SEND_FAIL, SECOND_SEND_TWO, SECOND_SEND_NEG,
  SECOND_RECV_FAIL, SECOND_RECV_TWO, SECOND_RECV_NEG
} Change;
typedef struct {
  int fd;
  Change change;
  unsigned sent, received;
  size_t ns, nr;
  uint8_t key[Z4_KEY_BYTES];
} End;

static int send_all(void *ptr, const uint8_t *p, size_t n) {
  End *end = ptr;
  unsigned i = end->sent++;
  if (end->change == SECOND_SEND_FAIL && i == 3) return 0;
  if (end->change == SECOND_SEND_TWO && i == 3) return 2;
  if (end->change == SECOND_SEND_NEG && i == 3) return -1;
  end->ns += n;
  while (n) {
    ssize_t m = write(end->fd,p,n);
    if (m < 0 && errno == EINTR) continue;
    if (m <= 0) return 0;
    p += m;
    n -= (size_t)m;
  }
  return 1;
}

static int recv_all(void *ptr, uint8_t *p, size_t n) {
  End *end = ptr;
  unsigned i = end->received++;
  unsigned p2 = 1+(2*Z4_Q+1);
  size_t used = 0;
  end->nr += n;
  while (used < n) {
    ssize_t m = read(end->fd,p+used,n-used);
    if (m < 0 && errno == EINTR) continue;
    if (m <= 0) return 0;
    used += (size_t)m;
  }
  if (end->change == HEADER && i == 0) p[3] = 3;
  if (end->change == FIELD && i == 1) z_store(p,Z_P);
  if (end->change == BATCH_TAIL && i == 1) z_store(p+n-4,Z_P);
  if (end->change == SHORT && i == 1) return 0;
  if (end->change == REPLY && i == 1+Z4_Q)
    z_store(p+8*Z_K,zp_add(z_load(p+8*Z_K),1));
  if (end->change == REPLY_B_FIELD && i == 1+Z4_Q) {
    uint8_t *last = p+(Z4_LANES-1)*Z_STRIDE;
    z_store(last+8*Z_K-4,Z_P);
  }
  if (end->change == REPLY_F_FIELD && i == 1+Z4_Q) {
    uint8_t *last = p+(Z4_LANES-1)*Z_STRIDE;
    z_store(last+Z_STRIDE-4,Z_P);
  }
  if (end->change == REPLY_FOLD_DEG && i == 1+Z4_Q) {
    uint8_t *last = p+(Z4_LANES-1)*Z_STRIDE;
    MUST(z_read(wire_v,last,2*Z_K));
    z_interpolate(&wire_domain,wire_v,2*Z_K);
    wire_v[Z_K] = zp_add(wire_v[Z_K],1);
    z_evaluate(&wire_domain,wire_v,2*Z_K);
    z_write(last,wire_v,2*Z_K);
  }
  if (end->change == REPLY_FOLD_BLEND && i == 1+Z4_Q) {
    uint8_t *last = p+(Z4_LANES-1)*Z_STRIDE;
    unsigned k;
    for (k = 0; k < 2*Z_K; k++) z_store(last+4*k,zp_add(z_load(last+4*k),1));
  }
  if (end->change == REPLY_AIR && i == 1+Z4_Q) {
    uint8_t *last = p+(Z4_LANES-1)*Z_STRIDE;
    z_store(last+8*Z_K+4,zp_add(z_load(last+8*Z_K+4),1));
  }
  if (end->change == POINT && i == 2+Z4_Q) p[0] ^= 1;
  if (end->change == POINT_FIELD && i == 2+Z4_Q) z_store(p+n-4,Z_P);
  if (end->change == POINT_VEC && i == 1+2*Z4_Q) {
    uint8_t *word = n >= (size_t)(ZK4_SEED+4*Z_WIDE) ?
      p+ZK4_SEED+4*(Z_WIDE-1) : p+n-4;
    z_store(word,zp_add(z_load(word),1));
  }
  if (end->change == SECOND_RECV_FAIL && i == p2) return 0;
  if (end->change == SECOND_BATCH_FIELD && i == p2+Z4_Q-1) z_store(p+n-4,Z_P);
  if (end->change == SECOND_RECV_TWO && i == p2+Z4_Q) return 2;
  if (end->change == SECOND_AIR && i == p2+Z4_Q) {
    uint8_t *last = p+(Z4_LANES-1)*Z_STRIDE;
    z_store(last+8*Z_K+4,zp_add(z_load(last+8*Z_K+4),1));
  }
  if (end->change == SECOND_RECV_NEG && i == p2+Z4_Q+1) return -1;
  if (end->change == SECOND && i == p2+Z4_Q+1) p[ZK4_SEED-1] ^= 1;
  if (end->change == OLD_COINS && i == 0) memcpy(end->key,p,Z4_KEY_BYTES);
  if (end->change == OLD_COINS && i == 3) memcpy(p,end->key,Z4_KEY_BYTES);
  return 1;
}

static void exchange_pair(const Zk4Offer *prover_offer, const Zk4Claim *prover_claim,
                          const Zk4Opening *prover_input, const Zk4OutputOpening *prover_result,
                          const Zk4Offer *verifier_offer, const Zk4Claim *verifier_claim,
                          Change edit, ZkError want) {
  int fd[2], status;
  End end = {0};
  Zk4Channel io = {&end,send_all,recv_all};
  pid_t child;
  ZkError got;
  MUST(socketpair(AF_UNIX,SOCK_STREAM,0,fd) == 0);
  child = fork();
  MUST(child >= 0);
  if (!child) {
    int expect_fail = edit != CLEAN || want != ZK_OK;
    close(fd[0]);
    end.fd = fd[1];
    end.change = edit == OLD_COINS ? OLD_COINS : CLEAN;
    got = zk4_prove(&target,prover_offer,prover_claim,prover_input,prover_result,&io);
    close(end.fd);
    if (got != ZK_OK && !(expect_fail && got == ZK_CHANNEL))
      fprintf(stderr,"PTZ4 prover %s\n",zk_code(got));
    _exit(got == ZK_OK || (expect_fail && got == ZK_CHANNEL) ? 0 : 1);
  }
  close(fd[1]);
  end.fd = fd[0];
  end.change = edit == OLD_COINS ? CLEAN : edit;
  got = zk4_verify(&target,verifier_offer,verifier_claim,&io);
  close(end.fd);
  MUST(waitpid(child,&status,0) == child);
  if (got != want) fprintf(stderr,"PTZ4 verifier got %s, expected %s\n",zk_code(got),zk_code(want));
  MUST(WIFEXITED(status) && !WEXITSTATUS(status));
  MUST(got == want);
  if (edit == CLEAN && want == ZK_OK) {
    unsigned cols = (verifier_claim->mode == ZK4_COMMITTED ? Z_WIDE : Z_WIDTH)+2*Z4_LANES;
    size_t bytes = Z_N*4*(cols+Z4_CHECKS)+Z4_REPLY+Z4_Q*(ZK4_SEED+4*cols);
    MUST(end.nr == sizeof(Z4Header)+Z4_PASSES*bytes);
    MUST(end.ns == Z4_PASSES*(Z4_KEY_BYTES+Z4_FIRST+Z4_FINAL));
    MUST(end.sent == 6 && end.received == 1+Z4_PASSES*(2*Z4_Q+1));
    printf("PTZ4 mode %u, prover %zu bytes, verifier %zu bytes\n",
           (unsigned)verifier_claim->mode,end.nr,end.ns);
    fflush(stdout);
  }
  if (edit == HEADER || (edit == CLEAN && want == ZK_HEADER)) MUST(!end.sent);
  if (edit == SHORT || edit == FIELD || edit == BATCH_TAIL) MUST(end.sent == 1);
  if (edit == POINT || edit == REPLY || edit == POINT_FIELD || edit == POINT_VEC ||
      edit == REPLY_B_FIELD || edit == REPLY_F_FIELD || edit == REPLY_FOLD_DEG ||
      edit == REPLY_FOLD_BLEND || edit == REPLY_AIR) MUST(end.sent == 3);
  if (edit == SECOND_BATCH_FIELD || edit == SECOND_SEND_FAIL || edit == SECOND_SEND_TWO ||
      edit == SECOND_SEND_NEG || edit == SECOND_RECV_FAIL) MUST(end.sent == 4);
  if (edit == SECOND_RECV_TWO) MUST(end.sent == 5);
  if (edit == SECOND || edit == OLD_COINS || edit == SECOND_AIR || edit == SECOND_RECV_NEG)
    MUST(end.sent == 6);
}

static void exchange(Change edit, ZkError want) {
  const Zk4OutputOpening *out = claim.mode == ZK4_COMMITTED ? &result : NULL;
  exchange_pair(&offer,&claim,&input,out,&offer,&claim,edit,want);
}

#include "zk4_relations.h"

typedef struct {
  const uint8_t *header;
  size_t header_size;
  unsigned sends, receives;
  unsigned fail_send_at, fail_recv_at;
  int fail_code;
  int fill_header;
} Stub;

static int stub_send(void *ptr, const uint8_t *p, size_t n) {
  Stub *s = ptr;
  unsigned i = s->sends++;
  (void)p;
  (void)n;
  if (i == s->fail_send_at) return s->fail_code;
  return 1;
}

static int stub_recv(void *ptr, uint8_t *p, size_t n) {
  Stub *s = ptr;
  unsigned i = s->receives++;
  if (i == s->fail_recv_at) return s->fail_code;
  if (s->fill_header && i == 0 && s->header && n == s->header_size)
    memcpy(p,s->header,n);
  else memset(p,0x42,n);
  return 1;
}

static ZkError stub_verify_call(const struct Z4Boundary *bounds, unsigned fail_send,
                                unsigned fail_recv, int code, Stub *out) {
  Zk4Channel ch;
  memset(out,0,sizeof *out);
  out->header = (const uint8_t *)&bounds->header;
  out->header_size = sizeof bounds->header;
  out->fail_send_at = fail_send;
  out->fail_recv_at = fail_recv;
  out->fail_code = code;
  out->fill_header = 1;
  ch.context = out;
  ch.send = stub_send;
  ch.receive = stub_recv;
  return zk4_verify(&target,&offer,&claim,&ch);
}

static ZkError stub_prove_call(unsigned fail_send, unsigned fail_recv, int code, Stub *out) {
  Zk4Channel ch;
  memset(out,0,sizeof *out);
  out->fail_send_at = fail_send;
  out->fail_recv_at = fail_recv;
  out->fail_code = code;
  ch.context = out;
  ch.send = stub_send;
  ch.receive = stub_recv;
  return zk4_prove(&target,&offer,&claim,&input,NULL,&ch);
}

typedef struct {
  LookupTable table;
  RomWeights weights;
  RomCertificate cert;
  ForwardTarget target;
  Zk4Offer offer;
} EqFixture;

static void api_refusals(void) {
  const RomProgram *p = &target.as.packed.program;
  Stub st;
  Zk4Channel ch = {&st,stub_send,stub_recv};
  ForwardTarget bad_target, routed;
  Zk4Offer bad_offer, offer2;
  Zk4Claim pub = claim, pred = claim, com = claim, bad_mode = claim;
  Zk4Opening bad_in, in2;
  Zk4InputId id2_in;
  Zk4OutputOpening res0, res2;
  Zk4OutputId id2_out;

  MUST(zk4_offer(p,&offer2) == ZK_OK);
  MUST(zk4_commit_output(p,&offer,&input,&res0,&com.as.commitment) == ZK_OK);
  com.mode = ZK4_COMMITTED;
  pred.mode = ZK4_PREDICATE;
  MUST(zk_parse_predicate("nonempty",&pred.as.predicate) == ZK_OK);
  memset(&bad_in,0,sizeof bad_in);
  bad_in.bytes[0] = 1;
  bad_in.bytes[1] = 0;

  /* Target, route, offer, claim, mode, and input refusals never touch the channel. */
  memset(&st,0,sizeof st);
  MUST(zk4_prove(NULL,&offer,&pub,&input,NULL,&ch) == ZK_TARGET);
  MUST(zk4_verify(NULL,&offer,&pub,&ch) == ZK_TARGET);
  bad_target = target;
  bad_target.as.packed.program.table = NULL;
  MUST(zk4_prove(&bad_target,&offer,&pub,&input,NULL,&ch) == ZK_TARGET);
  MUST(zk4_verify(&bad_target,&offer,&pub,&ch) == ZK_TARGET);
  memset(&routed,0,sizeof routed);
  routed.kind = FORWARD_GGUF;
  routed.as.gguf.id = 1;
  MUST(zk4_prove(&routed,&offer,&pub,&input,NULL,&ch) == ZK_ROUTE);
  MUST(zk4_verify(&routed,&offer,&pub,&ch) == ZK_ROUTE);
  cert.bytes[cert.size-1] ^= 1;
  MUST(zk4_prove(&target,&offer,&pub,&input,NULL,&ch) == ZK_TARGET);
  MUST(zk4_verify(&target,&offer,&pub,&ch) == ZK_TARGET);
  cert.bytes[cert.size-1] ^= 1;
  weights.bytes[weights.size-1] ^= 1;
  MUST(zk4_prove(&target,&offer,&pub,&input,NULL,&ch) == ZK_TARGET);
  MUST(zk4_verify(&target,&offer,&pub,&ch) == ZK_TARGET);
  weights.bytes[weights.size-1] ^= 1;
  MUST(zk4_prove(&target,NULL,&pub,&input,NULL,&ch) == ZK_OFFER);
  MUST(zk4_verify(&target,NULL,&pub,&ch) == ZK_OFFER);
  bad_offer = offer;
  bad_offer.program[0] ^= 1;
  MUST(zk4_prove(&target,&bad_offer,&pub,&input,NULL,&ch) == ZK_OFFER);
  MUST(zk4_verify(&target,&bad_offer,&pub,&ch) == ZK_OFFER);
  MUST(zk4_prove(&target,&offer,NULL,&input,NULL,&ch) == ZK_INPUT);
  MUST(zk4_verify(&target,&offer,NULL,&ch) == ZK_INPUT);
  bad_mode.mode = (Zk4Mode)3;
  MUST(zk4_prove(&target,&offer,&bad_mode,&input,NULL,&ch) == ZK_HEADER);
  MUST(zk4_verify(&target,&offer,&bad_mode,&ch) == ZK_HEADER);
  MUST(zk4_prove(&target,&offer,&pub,NULL,NULL,&ch) == ZK_INPUT);
  MUST(zk4_prove(&target,&offer,&pub,&bad_in,NULL,&ch) == ZK_INPUT);
  MUST(zk4_prove(&target,&offer2,&pub,&input,NULL,&ch) == ZK_INPUT);
  MUST(!st.sends && !st.receives);

  /* Disclosure-mode refusals on zk4_prove and zk4_verify. */
  {
    Zk4Claim c = pub;
    c.as.output.length = (uint8_t)(table.bound+1);
    MUST(zk4_prove(&target,&offer,&c,&input,NULL,&ch) == ZK_OUTPUT);
    MUST(zk4_verify(&target,&offer,&c,&ch) == ZK_OUTPUT);
    memset(&c.as.output,0,sizeof c.as.output);
    c.as.output.length = 1;
    c.as.output.bytes[0] = 0xfe;
    MUST(zk4_prove(&target,&offer,&c,&input,NULL,&ch) == ZK_OUTPUT);
    MUST(zk4_verify(&target,&offer,&c,&ch) == ZK_OUTPUT);
    c.as.output = table.records[2].payload; /* reachable empty payload, wrong for row 0 */
    MUST(zk4_prove(&target,&offer,&c,&input,NULL,&ch) == ZK_OUTPUT);
    MUST(zk4_prove(&target,&offer,&pub,&input,&res0,&ch) == ZK_OPENING);
  }
  {
    Zk4Claim c = pred;
    memset(&c.as.predicate,0,sizeof c.as.predicate);
    c.as.predicate.kind = (ZkPredicateKind)1000;
    MUST(zk4_prove(&target,&offer,&c,&input,NULL,&ch) == ZK_PREDICATE);
    MUST(zk4_verify(&target,&offer,&c,&ch) == ZK_PREDICATE);
    MUST(zk_parse_predicate("prefix=ff",&c.as.predicate) == ZK_OK);
    MUST(zk4_prove(&target,&offer,&c,&input,NULL,&ch) == ZK_PREDICATE);
    MUST(zk4_verify(&target,&offer,&c,&ch) == ZK_PREDICATE);
    MUST(zk_parse_predicate("empty",&c.as.predicate) == ZK_OK);
    MUST(zk4_prove(&target,&offer,&c,&input,NULL,&ch) == ZK_PREDICATE);
    MUST(zk4_prove(&target,&offer,&pred,&input,&res0,&ch) == ZK_OPENING);
  }
  /* Committed mode: NULL result and cross-row output opening mismatches. */
  MUST(zk4_prove(&target,&offer,&com,&input,NULL,&ch) == ZK_OPENING);
  MUST(zk4_commit(p,&offer,table.records[2].token,&in2,&id2_in) == ZK_OK);
  MUST(zk4_commit_output(p,&offer,&in2,&res2,&id2_out) == ZK_OK);
  {
    Zk4Claim mismatch = com;
    mismatch.as.commitment = id2_out;
    MUST(zk4_prove(&target,&offer,&mismatch,&input,&res2,&ch) == ZK_OPENING);
  }
  /* Equal-length distinct payloads isolate the memcmp check in openings(). */
  {
    static const uint8_t eq_wire[] =
      "PIT1/1/1|https://github.com/a/x/issues|0201"
      "01010100" "01020101";
    Repository repo = {1,1,{'a'},{'x'}};
    LookupBudget limits = {1,64,64,557};
    EqFixture *eq = calloc(1,sizeof *eq);
    StarkTarget *pair;
    Zk4Opening in0, in1;
    Zk4InputId dummy_in;
    Zk4OutputOpening res1;
    Zk4Claim eq_claim;
    MUST(eq != NULL);
    pair = &eq->target.as.packed;
    MUST(lookup_prepare(&eq->table,&repo,2,1,eq_wire,sizeof eq_wire-1,limits) == LK_OK);
    eq->target.kind = FORWARD_PACKED;
    pair->program.table = &eq->table;
    MUST(rom_compile(&pair->program,&eq->weights,&eq->cert) == ROM_OK);
    pair->weights = eq->weights.bytes;
    pair->nw = eq->weights.size;
    pair->certificate = eq->cert.bytes;
    pair->nc = eq->cert.size;
    MUST(zk4_offer(&pair->program,&eq->offer) == ZK_OK);
    memset(&eq_claim,0,sizeof eq_claim);
    eq_claim.mode = ZK4_COMMITTED;
    MUST(zk4_commit(&pair->program,&eq->offer,257,&in0,&eq_claim.input) == ZK_OK);
    MUST(zk4_commit(&pair->program,&eq->offer,258,&in1,&dummy_in) == ZK_OK);
    MUST(zk4_commit_output(&pair->program,&eq->offer,&in1,&res1,&eq_claim.as.commitment) == ZK_OK);
    MUST(zk4_prove(&eq->target,&eq->offer,&eq_claim,&in0,&res1,&ch) == ZK_OPENING);
    free(eq);
  }
  MUST(!st.sends && !st.receives);
}

static void channel_contract(void) {
  static const int codes[3] = {0,2,-1};
  ZStatement s;
  struct Z4Boundary bounds;
  Stub st;
  Zk4Channel no_send = {&st,NULL,stub_recv};
  Zk4Channel no_recv = {&st,stub_send,NULL};
  unsigned k;
  MUST(z4_statement(&s,&bounds,&target,&offer,&claim) == ZK_OK);
  /* NULL channel and NULL callback checks on both endpoints. */
  MUST(zk4_prove(&target,&offer,&claim,&input,NULL,NULL) == ZK_CHANNEL);
  MUST(zk4_verify(&target,&offer,&claim,NULL) == ZK_CHANNEL);
  MUST(zk4_prove(&target,&offer,&claim,&input,NULL,&no_send) == ZK_CHANNEL);
  MUST(zk4_verify(&target,&offer,&claim,&no_send) == ZK_CHANNEL);
  MUST(zk4_prove(&target,&offer,&claim,&input,NULL,&no_recv) == ZK_CHANNEL);
  MUST(zk4_verify(&target,&offer,&claim,&no_recv) == ZK_CHANNEL);

  /* Verifier strict == 1 callback checks across all pass-1 call sites. */
  for (k = 0; k < 3; k++) {
    int code = codes[k];
    MUST(stub_verify_call(&bounds,~0u,0,code,&st) == ZK_CHANNEL);
    MUST(st.receives == 1 && !st.sends);
    MUST(stub_verify_call(&bounds,0,~0u,code,&st) == ZK_CHANNEL);
    MUST(st.receives == 1 && st.sends == 1);
    MUST(stub_verify_call(&bounds,~0u,1,code,&st) == ZK_CHANNEL);
    MUST(st.receives == 2 && st.sends == 1);
    MUST(stub_verify_call(&bounds,1,~0u,code,&st) == ZK_CHANNEL);
    MUST(st.receives == 1+Z4_Q && st.sends == 2);
    MUST(stub_verify_call(&bounds,~0u,1+Z4_Q,code,&st) == ZK_CHANNEL);
    MUST(st.receives == 2+Z4_Q && st.sends == 2);
    MUST(stub_verify_call(&bounds,2,~0u,code,&st) == ZK_CHANNEL);
    MUST(st.receives == 2+Z4_Q && st.sends == 3);
    MUST(stub_verify_call(&bounds,~0u,2+Z4_Q,code,&st) == ZK_CHANNEL);
    MUST(st.receives == 3+Z4_Q && st.sends == 3);
  }

  /* Prover strict == 1 callback checks across fast and deeper pass-1/pass-2 sites. */
  for (k = 0; k < 3; k++) {
    int code = codes[k];
    MUST(stub_prove_call(0,~0u,code,&st) == ZK_CHANNEL);
    MUST(st.sends == 1 && !st.receives);
    MUST(stub_prove_call(~0u,0,code,&st) == ZK_CHANNEL);
    MUST(st.sends == 1 && st.receives == 1);
    MUST(stub_prove_call(1,~0u,code,&st) == ZK_CHANNEL);
    MUST(st.sends == 2 && st.receives == 1);
  }
  MUST(stub_prove_call(~0u,1,2,&st) == ZK_CHANNEL && st.sends == 1+Z4_Q && st.receives == 2);
  MUST(stub_prove_call(1+Z4_Q,~0u,2,&st) == ZK_CHANNEL && st.sends == 2+Z4_Q && st.receives == 2);
  MUST(stub_prove_call(~0u,2,-1,&st) == ZK_CHANNEL && st.sends == 2+Z4_Q && st.receives == 3);
  MUST(stub_prove_call(2+Z4_Q,~0u,2,&st) == ZK_CHANNEL && st.sends == 3+Z4_Q && st.receives == 3);
  MUST(stub_prove_call(~0u,3,-1,&st) == ZK_CHANNEL && st.sends == 2+2*Z4_Q && st.receives == 4);
  MUST(stub_prove_call(2+2*Z4_Q,~0u,2,&st) == ZK_CHANNEL && st.sends == 3+2*Z4_Q && st.receives == 4);
}

static void header_mismatches(void) {
  const RomProgram *p = &target.as.packed.program;
  Zk4Offer offer2;
  Zk4Opening p_in;
  Zk4Claim p_claim = claim, v_claim = claim;
  /* Distinct valid offer for the same program (differs only in header.offer). */
  MUST(zk4_offer(p,&offer2) == ZK_OK);
  MUST(zk4_commit(p,&offer2,257,&p_in,&p_claim.input) == ZK_OK);
  p_claim.mode = ZK4_PUBLIC;
  p_claim.as.output = table.records[0].payload;
  exchange_pair(&offer2,&p_claim,&p_in,NULL,&offer,&p_claim,CLEAN,ZK_HEADER);
  /* ZK4_PUBLIC "00ff" vs ZK4_PREDICATE "one-of=00ff" (both admit rows 0 and 1). */
  p_claim = claim;
  p_claim.mode = ZK4_PREDICATE;
  MUST(zk_parse_predicate("one-of=00ff",&p_claim.as.predicate) == ZK_OK);
  v_claim = claim;
  exchange_pair(&offer,&p_claim,&input,NULL,&offer,&v_claim,CLEAN,ZK_HEADER);
  /* ZK4_PREDICATE "nonempty" vs "length=1..63" (differs only in header.claim). */
  p_claim = claim;
  p_claim.mode = ZK4_PREDICATE;
  MUST(zk_parse_predicate("nonempty",&p_claim.as.predicate) == ZK_OK);
  v_claim = claim;
  v_claim.mode = ZK4_PREDICATE;
  MUST(zk_parse_predicate("length=1..63",&v_claim.as.predicate) == ZK_OK);
  exchange_pair(&offer,&p_claim,&input,NULL,&offer,&v_claim,CLEAN,ZK_HEADER);
}

int main(int argc, char **argv) {
  MUST(signal(SIGPIPE,SIG_IGN) != SIG_ERR);
  prepare();
  records();
  identifiers();
  statement_refusals();
  equations();
  ptz4_verify_lane();
  full_table();
  printf("PTZ4 commitments, generator and equations, %u checks\n",checks);
  fflush(stdout);
  if (argc == 2 && !strcmp(argv[1],"--relations")) return 0;
  MUST(argc == 1);
  prepare();
  api_refusals();
  channel_contract();
  header_mismatches();
  exchange(CLEAN,ZK_OK);
  exchange(HEADER,ZK_HEADER);
  exchange(SHORT,ZK_CHANNEL);
  exchange(FIELD,ZK_FIELD);
  claim.mode = ZK4_COMMITTED;
  MUST(zk4_commit_output(&target.as.packed.program,&offer,&input,&result,
                         &claim.as.commitment) == ZK_OK);
  exchange(CLEAN,ZK_OK);
  exchange(BATCH_TAIL,ZK_FIELD);
  exchange(POINT_FIELD,ZK_FIELD);
  exchange(POINT_VEC,ZK_RECORD);
  exchange(REPLY_FOLD_BLEND,ZK_FOLD);
  exchange(REPLY_AIR,ZK_AIR);
  claim.mode = ZK4_PREDICATE;
  MUST(zk_parse_predicate("nonempty",&claim.as.predicate) == ZK_OK);
  exchange(CLEAN,ZK_OK);
  exchange(POINT,ZK_RECORD);
  exchange(REPLY,ZK_SUM);
  exchange(REPLY_B_FIELD,ZK_FIELD);
  exchange(REPLY_F_FIELD,ZK_FIELD);
  exchange(REPLY_FOLD_DEG,ZK_FOLD);
  exchange(SECOND,ZK_RECORD);
  exchange(OLD_COINS,ZK_RECORD);
  exchange(SECOND_BATCH_FIELD,ZK_FIELD);
  exchange(SECOND_AIR,ZK_AIR);
  exchange(SECOND_SEND_FAIL,ZK_CHANNEL);
  exchange(SECOND_SEND_TWO,ZK_CHANNEL);
  exchange(SECOND_SEND_NEG,ZK_CHANNEL);
  exchange(SECOND_RECV_FAIL,ZK_CHANNEL);
  exchange(SECOND_RECV_TWO,ZK_CHANNEL);
  exchange(SECOND_RECV_NEG,ZK_CHANNEL);
  printf("PTZ4 live sessions, %u checks\n",checks);
  return 0;
}

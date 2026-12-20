/* Exercise all three statements on one checked table. The verifier never
   receives the selected token, the result opening or its nonce. */
#include "stark_hash_oracle.h"

static ZkCommittedProof hidden;
static ZkPredicateProof limited;

static void result_case(const RomProgram *p, const LookupOutput *expected) {
  ZkCommittedClaim c;
  ZkOutputOpening result;
  LookupOutput revealed;
  uint8_t id[96], value[96], digest[96], blind[67] = {0};
  c.input = claim.input;
  MUST(zk_prove_committed(&target,&opening,&result,&c.output,&hidden) == ZK_OK);
  MUST(sizeof result.bytes == 128 && sizeof hidden.bytes == 6021520);
  MUST(!memcmp(hidden.bytes,"PTZ\2\0\1\0\0",8));
  MUST(hidden.bytes[296] == 1 && blank(hidden.bytes+297,7));
  MUST(!memcmp(hidden.bytes+304,c.output.bytes,96));
  MUST(zk_verify_committed(&target,&c,hidden.bytes,sizeof hidden.bytes) == ZK_OK);
  MUST(zk_open_output(p,&c.output,&result,&revealed) == ZK_OK);
  MUST(revealed.length == expected->length &&
       !memcmp(revealed.bytes,expected->bytes,expected->length));
  MUST(result.bytes[0] == expected->length);
  MUST(!memcmp(result.bytes+1,expected->bytes,expected->length));
  MUST(blank(result.bytes+1+expected->length,63-expected->length));

  /* Recompute both levels without the production sponge or prover. */
  reference_hash(id,1,p->key,32,p->table->wire,p->table->size);
  reference_hash(value,40,id,96,result.bytes,64);
  memcpy(blind+3,result.bytes+64,64);
  reference_hash(digest,41,value,96,blind,67);
  MUST(!memcmp(c.output.bytes,digest,96));
  MUST(!contains(hidden.bytes,sizeof hidden.bytes,value,96));
  MUST(!contains(hidden.bytes,sizeof hidden.bytes,opening.bytes+2,64));
  MUST(!contains(hidden.bytes,sizeof hidden.bytes,result.bytes+64,64));
  result.bytes[127] ^= 1;
  MUST(zk_open_output(p,&c.output,&result,&revealed) == ZK_OPENING);
  MUST(blank(revealed.bytes,sizeof revealed.bytes) && !revealed.length);
  result.bytes[127] ^= 1;
  result.bytes[63] ^= 1;
  MUST(zk_open_output(p,&c.output,&result,&revealed) == ZK_OPENING);
  result.bytes[63] ^= 1;
  result.bytes[0] = 64;
  MUST(zk_open_output(p,&c.output,&result,&revealed) == ZK_OPENING);
  {
    ZkOutputOpening absent = {{0}};
    ZkOutputCommitment absent_id;
    uint8_t absent_value[96], absent_blind[67] = {0};
    absent.bytes[0] = 1;
    absent.bytes[1] = 1;
    absent.bytes[64] = 9;
    reference_hash(absent_value,40,id,96,absent.bytes,64);
    memcpy(absent_blind+3,absent.bytes+64,64);
    reference_hash(absent_id.bytes,41,absent_value,96,absent_blind,67);
    memset(&revealed,0x5a,sizeof revealed);
    MUST(zk_open_output(p,&absent_id,&absent,&revealed) == ZK_OPENING);
    MUST(blank(revealed.bytes,sizeof revealed.bytes) && !revealed.length);
  }
  MUST(zk_open_output(NULL,&c.output,&result,&revealed) == ZK_TARGET);
  MUST(zk_open_output(p,NULL,&result,&revealed) == ZK_OPENING);
  MUST(zk_open_output(p,&c.output,NULL,&revealed) == ZK_OPENING);
  MUST(zk_open_output(p,&c.output,&result,NULL) == ZK_OPENING);
  hidden.bytes[296] ^= 1;
  MUST(zk_verify_committed(&target,&c,hidden.bytes,sizeof hidden.bytes) == ZK_HEADER);
  hidden.bytes[296] ^= 1;
  hidden.bytes[297] ^= 1;
  MUST(zk_verify_committed(&target,&c,hidden.bytes,sizeof hidden.bytes) == ZK_HEADER);
  hidden.bytes[297] ^= 1;
  {
    size_t wide_at = z_layout(Z_COMMITTED,Z_LEGACY).open + Z_SALT + 4*(Z_MAX_COLS - 1);
    uint8_t saved[4];
    memcpy(saved,hidden.bytes+wide_at,4);
    z_store(hidden.bytes+wide_at,Z_P);
    MUST(zk_verify_committed(&target,&c,hidden.bytes,sizeof hidden.bytes) == ZK_FIELD);
    memcpy(hidden.bytes+wide_at,saved,4);
  }
  c.output.bytes[0] ^= 1;
  MUST(zk_verify_committed(&target,&c,hidden.bytes,sizeof hidden.bytes) == ZK_HEADER);
  hidden.bytes[304] ^= 1;
  MUST(zk_verify_committed(&target,&c,hidden.bytes,sizeof hidden.bytes) == ZK_ROOT);
  hidden.bytes[304] ^= 1;
  c.output.bytes[0] ^= 1;
  c.input.bytes[0] ^= 1;
  MUST(zk_verify_committed(&target,&c,hidden.bytes,sizeof hidden.bytes) == ZK_HEADER);
  c.input.bytes[0] ^= 1;
  hidden.bytes[sizeof hidden.bytes-1] ^= 1;
  MUST(zk_verify_committed(&target,&c,hidden.bytes,sizeof hidden.bytes) == ZK_ROOT);
  hidden.bytes[sizeof hidden.bytes-1] ^= 1;
  MUST(zk_verify(&target,&claim,hidden.bytes,sizeof hidden.bytes) == ZK_SIZE);
  MUST(zk3_verify_committed(&target,&c,hidden.bytes,sizeof hidden.bytes) == ZK_SIZE);
  MUST(zk_verify_committed(&target,&c,proof.bytes,sizeof proof.bytes) == ZK_SIZE);
  MUST(zk_verify_committed(&target,&c,hidden.bytes,sizeof hidden.bytes-1) == ZK_SIZE);
  MUST(zk_verify_committed(&target,&c,hidden.bytes,sizeof hidden.bytes+1) == ZK_SIZE);
  MUST(zk_verify_committed(&target,NULL,hidden.bytes,sizeof hidden.bytes) == ZK_INPUT);
  MUST(zk_verify_committed(NULL,&c,hidden.bytes,sizeof hidden.bytes) == ZK_TARGET);
  {
    ZkOpening bad_secret = opening;
    ZkPredicate bad_pred;
    memset(&bad_pred,0,sizeof bad_pred);
    bad_secret.bytes[0] = 1;
    bad_secret.bytes[1] = 0; /* token 256: not in table */
    cert.bytes[cert.size-1] ^= 1;
    memset(&stale,1,sizeof stale);
    MUST(zk_prove(&target,&bad_secret,&stale) == ZK_TARGET);
    MUST(blank(stale.bytes,sizeof stale.bytes));
    MUST(zk_prove_committed(&target,&bad_secret,&result,&c.output,&hidden) == ZK_TARGET);
    MUST(blank(result.bytes,sizeof result.bytes) && blank(c.output.bytes,sizeof c.output.bytes) &&
         blank(hidden.bytes,sizeof hidden.bytes));
    cert.bytes[cert.size-1] ^= 1;
    bad_pred.kind = (ZkPredicateKind)1000;
    memset(&limited,1,sizeof limited);
    MUST(zk_prove_predicate(&target,&bad_secret,&bad_pred,&limited) == ZK_PREDICATE);
    MUST(blank(limited.bytes,sizeof limited.bytes));
  }
  zk_forget(&result,sizeof result);
}

/* Mix valid permutations *before* hashing. This checks that the input
   selects the exact output, even when each separate digest is valid. */
static void shared_selector(void) {
  static ZPoint second[Z_K];
  ZStatement s;
  ZClaim input = {0}, out = {0};
  ZkOutputOpening first, next;
  ZkOpening choice;
  ZkCommitment id;
  LookupAddress a;
  unsigned i, j;
  const unsigned tokens[] = {65535,258,513};
  const RomProgram *p = &target.as.packed.program;
  input.mode = out.mode = Z_COMMITTED;
  memset(trace,0,sizeof trace);
  MUST(z_claim(&s,&target,&opening,&a,&input,&first) == ZK_OK);
  MUST(a.row == 0 && z_witness(trace,&s,&opening,a,&first));
  prepare_weights(&s);
  MUST(!total());
  for (j = 0; j < Z_SELECT; j++) {
    unsigned at = 64*(j%64)+(j%24);
    Zp before = term(at);
    trace[at].v[Z_WIDTH+j] ^= 1;
    MUST(term(at) != before);
    trace[at].v[Z_WIDTH+j] ^= 1;
  }
  for (i = 0; i < 3; i++) {
    MUST(zk_commit(p,tokens[i],&choice,&id) == ZK_OK);
    MUST(z_claim(&s,&target,&choice,&a,&out,&next) == ZK_OK);
    MUST(z_witness(second,&s,&choice,a,&next));
    MUST(memcmp(first.bytes+64,next.bytes+64,64));
    for (j = 0; j < Z_K; j++)
      memcpy(trace[j].v+Z_WIDTH,second[j].v+Z_WIDTH,Z_SELECT*sizeof(Zp));
    input.as.commitment = out.as.commitment;
    MUST(z_statement(&s,&target,&input) == ZK_OK);
    prepare_weights(&s);
    /* Same bytes at another address work. A one-byte or empty result
       from another row fails, despite its correct nonce and hash. */
    MUST((total() == 0) == (i == 0));
  }
  input.mode = Z_PREDICATE;
  MUST(zk_parse_predicate("empty",&input.as.predicate) == ZK_OK);
  MUST(z_statement(&s,&target,&input) == ZK_OK);
  MUST(!s.allowed[0] && !s.allowed[1] && s.allowed[2] && !s.allowed[3]);
  memset(trace,0,sizeof trace);
  a.row = 0;
  a.token = 257;
  MUST(z_witness(trace,&s,&opening,a,NULL));
  prepare_weights(&s);
  MUST(total() != 0);
  zk_forget(&first,sizeof first);
  zk_forget(&next,sizeof next);
  zk_forget(&choice,sizeof choice);
  zk_forget(trace,sizeof trace);
  zk_forget(second,sizeof second);
}

/* A full list occupies all 2048 bytes of the condition encoding. */
static void full_list(void) {
  static const char hex[] = "0123456789abcdef";
  char text[7+32*127+3] = "one-of=";
  uint8_t bytes[32*64], expected[96], kind = 7;
  StarkDigest hash;
  ZkPredicate q;
  unsigned i, j, pos = 7;
  for (i = 0; i < 32; i++) {
    if (i) text[pos++] = ',';
    bytes[i*64] = 63;
    for (j = 0; j < 63; j++) {
      uint8_t v = (uint8_t)(i+j);
      bytes[i*64+1+j] = v;
      text[pos++] = hex[v>>4];
      text[pos++] = hex[v&15];
    }
  }
  text[pos] = 0;
  MUST(zk_parse_predicate(text,&q) == ZK_OK);
  MUST(q.as.set.count == 32 && z_matches(&q,&q.as.set.values[31]));
  MUST(z_policy(&hash,&q));
  reference_hash(expected,43,&kind,1,bytes,sizeof bytes);
  MUST(!memcmp(hash.bytes,expected,sizeof expected));
  memcpy(text+pos,",00",4);
  MUST(zk_parse_predicate(text,&q) == ZK_PREDICATE);
}

static void conditions(void) {
  /* Rows are 00ff, 00ff, empty, 00 and an interior binary match. */
  static const struct { const char *spec; unsigned mask; } cases[] = {
    {"empty",4},{"nonempty",27},{"length=0..63",31},{"length=1..2",11},
    {"length=2..2",3},{"prefix=00",11},{"prefix=00ff",3},{"suffix=ff",3},
    {"contains=00ff",19},{"contains=ff00",16},{"one-of=00,00ff,empty",15},
    {"one-of=empty",4},{"one-of=00ff",3}
  };
  static const LookupOutput extra = {4,{255,0,255,1}};
  ZkPredicate q;
  unsigned i, j;
  for (i = 0; i < sizeof cases/sizeof *cases; i++) {
    MUST(zk_parse_predicate(cases[i].spec,&q) == ZK_OK);
    for (j = 0; j < 5; j++) {
      const LookupOutput *row = j == 4 ? &extra : &table.records[j].payload;
      MUST(z_matches(&q,row) == (int)((cases[i].mask>>j)&1));
    }
  }
  q.kind = ZK_ONE_OF;
  q.as.set.count = LOOKUP_ROWS+1;
  MUST(!z_policy(NULL,&q));
  q.as.set.count = 1;
  q.as.set.values[0].length = LOOKUP_BOUND+1;
  MUST(!z_policy(NULL,&q));
  q.kind = (ZkPredicateKind)1000;
  MUST(!z_policy(NULL,&q));
  MUST(zk_parse_predicate(NULL,&q) == ZK_PREDICATE);
  MUST(zk_parse_predicate("nonempty",NULL) == ZK_PREDICATE);
}

static void disclosures(void) {
  ZkPredicateClaim c;
  ZkPredicate q;
  unsigned i;
  static const char *bad[] = {"","nonemptyx","length=2..1","length=1..64","length=01..2",
    "prefix=","suffix=ff0","contains=FF","one-of=","one-of=00,","one-of=00,00"};
  const RomProgram *p = &target.as.packed.program;
  MUST(zk_commit(p,257,&opening,&claim.input) == ZK_OK);
  claim.output = table.records[0].payload;
  shared_selector();
  result_case(p,&claim.output);
  for (i = 0; i < sizeof bad/sizeof *bad; i++)
    MUST(zk_parse_predicate(bad[i],&q) == ZK_PREDICATE);
  conditions();
  full_list();
  MUST(zk_parse_predicate("nonempty",&c.predicate) == ZK_OK);
  c.input = claim.input;
  MUST(zk_prove_predicate(&target,&opening,&c.predicate,&limited) == ZK_OK);
  MUST(sizeof limited.bytes == 4751760);
  MUST(!memcmp(limited.bytes,"PTZ\2\0\1\0\0",8));
  MUST(limited.bytes[296] == 2 && blank(limited.bytes+297,7));
  {
    const uint8_t kind = 2;
    uint8_t expected[96];
    reference_hash(expected,43,&kind,1,NULL,0);
    MUST(!memcmp(limited.bytes+304,expected,sizeof expected));
  }
  MUST(!contains(limited.bytes,sizeof limited.bytes,opening.bytes+2,64));
  MUST(zk_verify_predicate(&target,&c,limited.bytes,sizeof limited.bytes) == ZK_OK);
  MUST(zk_verify_predicate(&target,&c,limited.bytes,sizeof limited.bytes-1) == ZK_SIZE);
  MUST(zk_verify_predicate(&target,&c,limited.bytes,sizeof limited.bytes+1) == ZK_SIZE);
  MUST(zk_verify_predicate(&target,NULL,limited.bytes,sizeof limited.bytes) == ZK_INPUT);
  MUST(zk_verify_predicate(NULL,&c,limited.bytes,sizeof limited.bytes) == ZK_TARGET);
  MUST(zk_verify_predicate(&target,&c,hidden.bytes,sizeof hidden.bytes) == ZK_SIZE);
  MUST(zk3_verify_predicate(&target,&c,limited.bytes,sizeof limited.bytes) == ZK_SIZE);
  MUST(zk_verify(&target,&claim,limited.bytes,sizeof limited.bytes) == ZK_SIZE);
  MUST(zk_parse_predicate("length=1..63",&c.predicate) == ZK_OK);
  MUST(zk_verify_predicate(&target,&c,limited.bytes,sizeof limited.bytes) == ZK_HEADER);
  {
    const uint8_t kind = 3, range[2] = {1,63};
    reference_hash(limited.bytes+304,43,&kind,1,range,2);
    MUST(zk_verify_predicate(&target,&c,limited.bytes,sizeof limited.bytes) == ZK_ROOT);
  }
  MUST(zk_parse_predicate("empty",&q) == ZK_OK);
  MUST(zk_prove_predicate(&target,&opening,&q,&limited) == ZK_PREDICATE);
  MUST(blank(limited.bytes,sizeof limited.bytes));
}

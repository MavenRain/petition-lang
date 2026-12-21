/* A byte-oriented generator and field record calculation independent of
   the live implementation. The permutation derives rotations and iota. */
#include "stark_hash_oracle.h"
#include "zk_work.h"

static void reference_pad(uint8_t *out, unsigned purpose, const uint8_t *seed) {
  uint8_t block[112] = {'P','T','Z',4,0,80};
  uint64_t a[25] = {0};
  unsigned i, j, n = purpose == 3 ? 2688 : 224;
  block[4] = (uint8_t)purpose;
  block[6] = (uint8_t)(n>>8);
  block[7] = (uint8_t)n;
  memcpy(block+8,seed,80);
  block[88] = 1;
  block[111] = 128;
  for (j = 0; j < 112; j++) a[j/8] |= (uint64_t)block[j]<<(8*(j%8));
  for (i = 0; i < n; i += 112) {
    reference_permute(a);
    for (j = 0; j < 112; j++) out[i+j] = (uint8_t)(a[j/8]>>(8*(j%8)));
  }
}

static void records(void) {
  uint8_t seed[80], tape[4096], expected[2688], actual[2688], record[Z4_RECORD];
  unsigned j, i, n, at;
  Z4Key key;
  Zp pad[399];
  ZPoint point;
  for (i = 0; i < 80; i++) seed[i] = (uint8_t)(i*73+59);
  for (i = 1; i <= 3; i++) {
    reference_pad(expected,i,seed);
    z4_expand(actual,(Z4Purpose)i,seed);
    MUST(!memcmp(expected,actual,i == 3 ? 2688 : 224));
  }
  /* The last pad is for the field vector. */
  for (i = 0, at = 0; i < 399; at += 4) {
    uint32_t x;
    MUST(at+4 <= sizeof expected);
    x = (uint32_t)expected[at]<<23 | (uint32_t)expected[at+1]<<15 |
        (uint32_t)expected[at+2]<<7 | (expected[at+3]>>1);
    if (x < Z_P) pad[i++] = x;
  }
  memset(tape,255,sizeof tape);
  MUST(!z4_key(&key,tape,Z4_MAX_COLS));
  MUST(!z4_key(&key,tape,0) && !z4_key(&key,tape,Z4_MAX_COLS+1));
  for (i = 0; i < 398; i++) ref_size(tape+8+4*i,2*(Z_P-1-i));
  for (i = 0; i < 343; i++) point.v[i] = Z_P-1-i*101;
  for (n = 188; n <= 343; n += 155) {
    MUST(z4_key(&key,tape,n));
    for (i = 0; i < n+55; i++) MUST(key.h[i] == Z_P-1-i);
    MUST(z4_record(record,&key,&point,n,seed));
    for (i = 0; i < n+56; i++) {
      uint64_t x = pad[i];
      uint8_t word[4];
      if (i < n) x += point.v[i];
      else for (j = 0; j < n; j++)
        x = (x+(uint64_t)point.v[j]*(Z_P-1-(i-n+j)))%Z_P;
      ref_size(word,(size_t)(x%Z_P));
      MUST(!memcmp(record+4*i,word,4));
    }
  }
  MUST(!z4_record(record,&key,&point,0,seed) &&
       !z4_record(record,&key,&point,Z4_MAX_COLS+1,seed));
}

static int zero_bytes(const void *data, size_t n) {
  const uint8_t *p = data;
  while (n) if (p[--n]) return 0;
  return 1;
}

static void identifiers(void) {
  static LookupTable narrow_table;
  const RomProgram *p = &target.as.packed.program;
  RomProgram empty, narrow_prog;
  Zk4Offer other, fresh_offer;
  Zk4InputId in;
  Zk4OutputId out;
  Zk4Opening opening, bad_in;
  Zk4OutputOpening r;
  uint8_t pad[224];
  LookupOutput v;
  unsigned i, j;
  MUST(sizeof(Z4Header) == 752 && sizeof(Zk4Offer) == 14440);
  MUST(zk4_offer(p,NULL) == ZK_OFFER);
  memset(&other,0x5a,sizeof other);
  MUST(zk4_offer(NULL,&other) == ZK_TARGET && zero_bytes(&other,sizeof other));
  memset(&empty,0,sizeof empty);
  memset(&other,0x5a,sizeof other);
  MUST(zk4_offer(&empty,&other) == ZK_TARGET && zero_bytes(&other,sizeof other));
  MUST(zk4_offer(p,&other) == ZK_OK && memcmp(&other,&offer,sizeof offer));
  fresh_offer = other;
  other.header[3] = 3;
  memset(&opening,0x5a,sizeof opening);
  memset(&in,0x5a,sizeof in);
  MUST(zk4_commit(p,&other,257,&opening,&in) == ZK_OFFER);
  MUST(zero_bytes(&opening,sizeof opening) && zero_bytes(&in,sizeof in));
  other = offer;
  other.program[95] ^= 1;
  memset(&opening,0x5a,sizeof opening);
  memset(&in,0x5a,sizeof in);
  MUST(zk4_commit(p,&other,257,&opening,&in) == ZK_OFFER);
  MUST(zero_bytes(&opening,sizeof opening) && zero_bytes(&in,sizeof in));
  memset(&opening,0x5a,sizeof opening);
  memset(&in,0x5a,sizeof in);
  MUST(zk4_commit(p,&offer,256,&opening,&in) == ZK_INPUT);
  MUST(zero_bytes(&opening,sizeof opening) && zero_bytes(&in,sizeof in));
  memset(&opening,0x5a,sizeof opening);
  memset(&in,0x5a,sizeof in);
  MUST(zk4_commit(p,&offer,65536,&opening,&in) == ZK_INPUT);
  MUST(zero_bytes(&opening,sizeof opening) && zero_bytes(&in,sizeof in));
  memset(&opening,0x5a,sizeof opening);
  memset(&in,0x5a,sizeof in);
  MUST(zk4_commit(NULL,&offer,257,&opening,&in) == ZK_TARGET);
  MUST(zero_bytes(&opening,sizeof opening) && zero_bytes(&in,sizeof in));
  memset(&opening,0x5a,sizeof opening);
  memset(&in,0x5a,sizeof in);
  MUST(zk4_commit(p,NULL,257,&opening,&in) == ZK_OFFER);
  MUST(zero_bytes(&opening,sizeof opening) && zero_bytes(&in,sizeof in));
  memset(&in,0x5a,sizeof in);
  MUST(zk4_commit(p,&offer,257,NULL,&in) == ZK_INPUT && zero_bytes(&in,sizeof in));
  memset(&opening,0x5a,sizeof opening);
  MUST(zk4_commit(p,&offer,257,&opening,NULL) == ZK_INPUT && zero_bytes(&opening,sizeof opening));
  for (i = 0; i < table.n; i++) {
    const LookupOutput *value = &table.records[i].payload;
    unsigned label = i == 1 ? 0 : i;
    MUST(zk4_commit(p,&offer,table.records[i].token,&opening,&in) == ZK_OK);
    reference_pad(pad,1,opening.bytes+2);
    for (j = 0; j < 224; j++) MUST((pad[j]^offer.input[i][j]) == in.bytes[j]);
    MUST(zk4_commit_output(p,&offer,&opening,&r,&out) == ZK_OK);
    reference_pad(pad,2,r.bytes+64);
    for (j = 0; j < 224; j++) MUST((pad[j]^offer.output[label][j]) == out.bytes[j]);
    MUST(zk4_open_output(p,&offer,&out,&r,&v) == ZK_OK);
    MUST(v.length == value->length && !memcmp(v.bytes,value->bytes,v.length));
    memset(&v,0x5a,sizeof v);
    r.bytes[63] = 1;
    MUST(zk4_open_output(p,&offer,&out,&r,&v) == ZK_OPENING && zero_bytes(&v,sizeof v));
    r.bytes[63] = 0;
    memset(&v,0x5a,sizeof v);
    r.bytes[value->length+1] = 1;
    MUST(zk4_open_output(p,&offer,&out,&r,&v) == ZK_OPENING && zero_bytes(&v,sizeof v));
    r.bytes[value->length+1] = 0;
    memset(&v,0x5a,sizeof v);
    r.bytes[143] ^= 1;
    MUST(zk4_open_output(p,&offer,&out,&r,&v) == ZK_OPENING);
    MUST(zero_bytes(&v,sizeof v));
    r.bytes[143] ^= 1;
    memset(&v,0x5a,sizeof v);
    out.bytes[0] ^= 1;
    MUST(zk4_open_output(p,&offer,&out,&r,&v) == ZK_OPENING && zero_bytes(&v,sizeof v));
    out.bytes[0] ^= 1;
    memset(&v,0x5a,sizeof v);
    r.bytes[0] = (uint8_t)(p->table->bound+1);
    MUST(zk4_open_output(p,&offer,&out,&r,&v) == ZK_OPENING && zero_bytes(&v,sizeof v));
    memset(&v,0x5a,sizeof v);
    r.bytes[0] = (uint8_t)(LOOKUP_BOUND+1);
    MUST(zk4_open_output(p,&offer,&out,&r,&v) == ZK_OPENING && zero_bytes(&v,sizeof v));
    memset(&v,0x5a,sizeof v);
    r.bytes[0] = 255;
    MUST(zk4_open_output(p,&offer,&out,&r,&v) == ZK_OPENING && zero_bytes(&v,sizeof v));
    r.bytes[0] = value->length;
  }
  memset(&r,0,sizeof r);
  r.bytes[0] = 1;
  r.bytes[1] = 39;
  z4_seal(out.bytes,Z4_RESULT,offer.output[0],r.bytes+64);
  memset(&v,0x5a,sizeof v);
  MUST(zk4_open_output(p,&offer,&out,&r,&v) == ZK_OPENING && zero_bytes(&v,sizeof v));

  /* Negative and error-precedence tests for zk4_commit_output and zk4_open_output. */
  memset(&bad_in,0,sizeof bad_in);
  bad_in.bytes[0] = 1;
  bad_in.bytes[1] = 0; /* token 256: not in table */
  MUST(zk4_commit(p,&offer,257,&opening,&in) == ZK_OK);

  memset(&out,0x5a,sizeof out);
  MUST(zk4_commit_output(p,&offer,&bad_in,NULL,&out) == ZK_OPENING);
  MUST(zero_bytes(&out,sizeof out));
  memset(&r,0x5a,sizeof r);
  MUST(zk4_commit_output(p,&offer,&bad_in,&r,NULL) == ZK_OPENING);
  MUST(zero_bytes(&r,sizeof r));
  memset(&out,0x5a,sizeof out);
  MUST(zk4_commit_output(p,&offer,NULL,NULL,&out) == ZK_OPENING);
  MUST(zero_bytes(&out,sizeof out));

  memset(&r,0x5a,sizeof r);
  memset(&out,0x5a,sizeof out);
  MUST(zk4_commit_output(NULL,&offer,&bad_in,&r,&out) == ZK_TARGET);
  MUST(zero_bytes(&r,sizeof r) && zero_bytes(&out,sizeof out));
  memset(&r,0x5a,sizeof r);
  memset(&out,0x5a,sizeof out);
  MUST(zk4_commit_output(p,NULL,&bad_in,&r,&out) == ZK_OFFER);
  MUST(zero_bytes(&r,sizeof r) && zero_bytes(&out,sizeof out));
  other = offer;
  other.header[3] = 3;
  memset(&r,0x5a,sizeof r);
  memset(&out,0x5a,sizeof out);
  MUST(zk4_commit_output(p,&other,&bad_in,&r,&out) == ZK_OFFER);
  MUST(zero_bytes(&r,sizeof r) && zero_bytes(&out,sizeof out));
  memset(&r,0x5a,sizeof r);
  memset(&out,0x5a,sizeof out);
  MUST(zk4_commit_output(p,&offer,NULL,&r,&out) == ZK_INPUT);
  MUST(zero_bytes(&r,sizeof r) && zero_bytes(&out,sizeof out));
  memset(&r,0x5a,sizeof r);
  memset(&out,0x5a,sizeof out);
  MUST(zk4_commit_output(p,&offer,&bad_in,&r,&out) == ZK_INPUT);
  MUST(zero_bytes(&r,sizeof r) && zero_bytes(&out,sizeof out));
  memset(&out,0x5a,sizeof out);
  MUST(zk4_commit_output(p,&offer,&opening,NULL,&out) == ZK_OPENING);
  MUST(zero_bytes(&out,sizeof out));
  memset(&r,0x5a,sizeof r);
  MUST(zk4_commit_output(p,&offer,&opening,&r,NULL) == ZK_OPENING);
  MUST(zero_bytes(&r,sizeof r));

  narrow_table = table;
  narrow_table.bound = 1;
  narrow_prog = *p;
  narrow_prog.table = &narrow_table;
  memset(&r,0x5a,sizeof r);
  memset(&out,0x5a,sizeof out);
  MUST(zk4_commit_output(&narrow_prog,&offer,&opening,&r,&out) == ZK_INPUT);
  MUST(zero_bytes(&r,sizeof r) && zero_bytes(&out,sizeof out));
  narrow_table.bound = LOOKUP_BOUND+1;
  memset(&r,0x5a,sizeof r);
  memset(&out,0x5a,sizeof out);
  MUST(zk4_commit_output(&narrow_prog,&offer,&opening,&r,&out) == ZK_TARGET);
  MUST(zero_bytes(&r,sizeof r) && zero_bytes(&out,sizeof out));
  narrow_table.bound = 1;

  MUST(zk4_commit_output(p,&offer,&opening,&r,&out) == ZK_OK);
  memset(&v,0x5a,sizeof v);
  MUST(zk4_open_output(NULL,&offer,&out,&r,&v) == ZK_TARGET && zero_bytes(&v,sizeof v));
  memset(&v,0x5a,sizeof v);
  MUST(zk4_open_output(p,NULL,&out,&r,&v) == ZK_OFFER && zero_bytes(&v,sizeof v));
  memset(&v,0x5a,sizeof v);
  MUST(zk4_open_output(p,&other,&out,&r,&v) == ZK_OFFER && zero_bytes(&v,sizeof v));
  memset(&v,0x5a,sizeof v);
  MUST(zk4_open_output(p,&fresh_offer,&out,&r,&v) == ZK_OPENING && zero_bytes(&v,sizeof v));
  memset(&v,0x5a,sizeof v);
  MUST(zk4_open_output(p,&offer,NULL,&r,&v) == ZK_OPENING && zero_bytes(&v,sizeof v));
  memset(&v,0x5a,sizeof v);
  MUST(zk4_open_output(p,&offer,&out,NULL,&v) == ZK_OPENING && zero_bytes(&v,sizeof v));
  MUST(zk4_open_output(p,&offer,&out,&r,NULL) == ZK_OPENING);
  /* Row 0 length is 2, exceeding narrow_table.bound == 1 while still in table. */
  memset(&v,0x5a,sizeof v);
  MUST(zk4_open_output(&narrow_prog,&offer,&out,&r,&v) == ZK_OPENING && zero_bytes(&v,sizeof v));
}

static void statement_refusals(void) {
  ZStatement s;
  struct Z4Boundary bound;
  ForwardTarget bad_target, routed;
  Zk4Offer bad_offer;
  Zk4Claim c = claim;
  MUST(z4_statement(&s,&bound,NULL,&offer,&c) == ZK_TARGET);
  bad_target = target;
  bad_target.as.packed.program.table = NULL;
  MUST(z4_statement(&s,&bound,&bad_target,&offer,&c) == ZK_TARGET);
  cert.bytes[cert.size-1] ^= 1;
  MUST(z4_statement(&s,&bound,&target,&offer,&c) == ZK_TARGET);
  cert.bytes[cert.size-1] ^= 1;
  weights.bytes[weights.size-1] ^= 1;
  MUST(z4_statement(&s,&bound,&target,&offer,&c) == ZK_TARGET);
  weights.bytes[weights.size-1] ^= 1;
  memset(&routed,0,sizeof routed);
  routed.kind = FORWARD_GGUF;
  routed.as.gguf.id = 1;
  MUST(z4_statement(&s,&bound,&routed,&offer,&c) == ZK_ROUTE);
  MUST(z4_statement(&s,&bound,&target,&offer,NULL) == ZK_INPUT);
  MUST(z4_statement(&s,&bound,&target,NULL,&c) == ZK_OFFER);
  bad_offer = offer;
  bad_offer.header[3] = 3;
  MUST(z4_statement(&s,&bound,&target,&bad_offer,&c) == ZK_OFFER);
  bad_offer = offer;
  bad_offer.program[95] ^= 1;
  MUST(z4_statement(&s,&bound,&target,&bad_offer,&c) == ZK_OFFER);
  c.mode = (Zk4Mode)99;
  MUST(z4_statement(&s,&bound,&target,&offer,&c) == ZK_HEADER);
  c = claim;
  c.mode = ZK4_PUBLIC;
  c.as.output.length = (uint8_t)(table.bound+1);
  MUST(z4_statement(&s,&bound,&target,&offer,&c) == ZK_OUTPUT);
  memset(&c.as.output,0,sizeof c.as.output);
  c.as.output.length = 1;
  c.as.output.bytes[0] = 0xfe;
  MUST(z4_statement(&s,&bound,&target,&offer,&c) == ZK_OUTPUT);
  c = claim;
  c.mode = ZK4_PREDICATE;
  memset(&c.as.predicate,0,sizeof c.as.predicate);
  c.as.predicate.kind = (ZkPredicateKind)1000;
  MUST(z4_statement(&s,&bound,&target,&offer,&c) == ZK_PREDICATE);
  MUST(zk_parse_predicate("prefix=ff",&c.as.predicate) == ZK_OK);
  MUST(z4_statement(&s,&bound,&target,&offer,&c) == ZK_PREDICATE);
}

static ZDomain domain;
static ZChallenge challenge;
static ZPoint trace[Z_K];
static ZFirst first;

static void circuit_constants(void) {
  unsigned i, j, x = 1, y = 0, state = 1;
  MUST(!z_rotation[0] && !z_pi(0));
  for (i = 0; i < 24; i++) {
    unsigned next = (2*x+3*y)%5;
    uint64_t rc = 0;
    MUST(z_rotation[5*y+x] == ((i+1)*(i+2)/2)%64 && z_pi(5*y+x) == 5*next+y);
    x = y;
    y = next;
    for (j = 0; j < 7; j++) {
      if (state&1) rc |= UINT64_C(1)<<((1u<<j)-1);
      state = ((state<<1) ^ (state&128 ? 0x71u : 0u))&255;
    }
    MUST(z_round[i] == rc);
  }
}

/* Project onto just one link equation at a time. No chi or final
   output constraint can mask a missing link in this test. */
static void squeeze_links(void) {
  unsigned side, b, i;
  memset(&challenge,0,sizeof challenge);
  challenge.width = Z_WIDE;
  challenge.lanes = Z4_LANES;
  for (side = 0; side < 2; side++) {
    ZCircuit *a = side ? &challenge.output : &challenge.input;
    unsigned base = side ? Z_WIDTH : 0;
    a->live = 1;
    for (b = 0; b < 64; b++) {
      unsigned t = 64*b+23, j = t*(Z_N/Z_K), k = j+Z_N/Z_K;
      a->row[j] = 1;
      a->iota[j] = (unsigned)(UINT64_C(0x8000000080008008)>>b)&1;
      for (i = 0; i < 25; i++) {
        Zp before, *bit = &trace[t+1].v[base+Z_A+i];
        a->gate[Z_A+i] = 1;
        before = z_residual(&challenge,&trace[t],j,0);
        MUST(!zp_add(before,z_residual(&challenge,&trace[t+1],k,0)));
        *bit ^= 1;
        MUST(zp_add(before,z_residual(&challenge,&trace[t+1],k,0)));
        *bit ^= 1;
        a->gate[Z_A+i] = 0;
      }
      a->row[j] = a->iota[j] = 0;
    }
  }
}

static void on_trace(Zp *v) {
  unsigned i;
  z_interpolate(&domain,v,Z_N);
  for (i = 1; i < Z_N; i++) v[i] = zp_mul(v[i],domain.root[2*Z_N-i]);
  z_evaluate(&domain,v,Z_N);
}

static void on_domain(ZCircuit *a) {
  on_trace(a->row);
  on_trace(a->first);
  on_trace(a->middle);
  on_trace(a->last);
  on_trace(a->iota);
  on_trace(a->select);
}

static Zp residual_sum(void) {
  unsigned i;
  Zp r = 0;
  for (i = 0; i < Z_K; i++)
    r = zp_add(r,z_residual(&challenge,&trace[i],i*(Z_N/Z_K),0));
  return r;
}

static void build_challenge(const ZStatement *s, unsigned lane) {
  MUST(z_challenge(&challenge,&domain,s,&first,lane));
  on_domain(&challenge.input);
  if (s->layout.width == Z_WIDE) on_domain(&challenge.output);
}

static void check_blocks(const uint8_t *seed, unsigned purpose, unsigned offset) {
  uint8_t one[112] = {'P','T','Z',4,0,80,0,224};
  uint64_t expected[25] = {0};
  unsigned i, j, b;
  one[4] = (uint8_t)purpose;
  memcpy(one+8,seed,80);
  one[88] = 1;
  one[111] = 128;
  for (i = 0; i < sizeof one; i++) expected[i/8] |= (uint64_t)one[i]<<(8*(i%8));
  for (j = 0; j < 2; j++) {
    for (i = 0; i < 25; i++)
      for (b = 0; b < 64; b++)
        MUST(trace[64*b+24*j].v[offset+Z_A+i] == ((expected[i]>>b)&1));
    reference_permute(expected);
    for (i = 0; i < 25; i++) {
      uint64_t w = expected[i]^(i == 0 ? UINT64_C(0x8000000080008008) : 0);
      for (b = 0; b < 64; b++)
        MUST(trace[64*b+24*j+23].v[offset+Z_O+i] == ((w>>b)&1));
    }
  }
}

static void equations(void) {
  ZStatement s;
  struct Z4Boundary bound;
  Zk4Claim c = claim;
  Zk4OutputOpening out;
  unsigned i, j;
  uint8_t offer_hash[96];
  c.mode = ZK4_COMMITTED;
  MUST(zk4_commit_output(&target.as.packed.program,&offer,&input,&out,&c.as.commitment) == ZK_OK);
  MUST(z4_statement(&s,&bound,&target,&offer,&c) == ZK_OK);
  reference_hash(offer_hash,64,&offer,sizeof offer,NULL,0);
  MUST(!memcmp(offer_hash,bound.header.offer,sizeof offer_hash));
  MUST(!memcmp(bound.header.input,c.input.bytes,224));
  MUST(!memcmp(bound.header.claim,c.as.commitment.bytes,224));
  MUST(!memcmp(bound.output.block[0],bound.output.block[1],sizeof bound.output.block[0]));
  MUST(z4_witness(trace,&s,&input,0,&out));
  check_blocks(input.bytes+2,1,0);
  check_blocks(out.bytes+64,2,Z_WIDTH);
  circuit_constants();
  squeeze_links();
  MUST(z_domain(&domain));
  for (i = 0; i < Z4_FIRST/4; i++) ref_size(first.bytes+4*i,2u*(i+1));
  build_challenge(&s,0);
  MUST(!residual_sum());
  for (i = 0; i < 64; i++) {
    unsigned at = (64*i+23)*(Z_N/Z_K), next = at+24*(Z_N/Z_K);
    for (j = 0; j < 2; j++) {
      ZCircuit *a = j ? &challenge.output : &challenge.input;
      MUST(a->middle[at] == a->row[at] && a->middle[at] && !a->last[at]);
      MUST(a->last[next] == a->row[next] && a->last[next] && !a->middle[next]);
      MUST(a->iota[at] == (z_bit(z_round[23],i) ? a->row[at] : 0) && !a->iota[next]);
    }
  }
  /* Discard one side of a capacity bit at the squeeze boundary. The
     second permutation must receive that bit from round 23. Also perturb round 47. */
  for (j = 0; j < 2; j++) {
    unsigned base = j ? Z_WIDTH : 0;
    for (i = 0; i < 25; i++) {
      Zp *bit = &trace[64*i+23].v[base+Z_O+i];
      bit[0] ^= 1;
      MUST(residual_sum());
      bit[0] ^= 1;
      bit = &trace[64*i+47].v[base+Z_O+i];
      bit[0] ^= 1;
      MUST(residual_sum());
      bit[0] ^= 1;
    }
  }
  /* Verify both verifier-side residual_sum() and prover-side z4_witness()
     reject bit-63 block mutations in round 23 and round 47 on both circuits. */
  for (i = 0; i < 2; i++) {
    uint64_t *word = &bound.input.block[0][i][13];
    *word ^= UINT64_C(1)<<63;
    build_challenge(&s,0);
    MUST(residual_sum());
    MUST(!z4_witness(trace,&s,&input,0,&out));
    *word ^= UINT64_C(1)<<63;
    MUST(z4_witness(trace,&s,&input,0,&out));
    word = &bound.output.block[0][i][13];
    *word ^= UINT64_C(1)<<63;
    build_challenge(&s,0);
    MUST(residual_sum());
    MUST(!z4_witness(trace,&s,&input,0,&out));
    *word ^= UINT64_C(1)<<63;
    MUST(z4_witness(trace,&s,&input,0,&out));
  }
  build_challenge(&s,0);
  MUST(!residual_sum());
  /* Check round-0 fixed header, padding, capacity words and unconstrained seed words. */
  for (i = 1; i <= ZK4_SEED/8; i++) {
    MUST(!challenge.input.initial[i]);
    MUST(!challenge.output.initial[i]);
  }
  for (j = 0; j < 2; j++) {
    Z4Stops *stops = j ? &bound.output : &bound.input;
    for (i = 0; i < 25; i++) {
      uint64_t mask = i == Z4_WORDS-1 ? UINT64_C(1)<<63 : UINT64_C(1);
      stops->initial[i] ^= mask;
      build_challenge(&s,0);
      MUST(i >= 1 && i <= ZK4_SEED/8 ? !residual_sum() : residual_sum());
      stops->initial[i] ^= mask;
    }
  }
  build_challenge(&s,0);
  MUST(!residual_sum());
  /* Isolate a->first * a->initial[i] without theta gates masking missing terms. */
  memset(challenge.input.gate,0,sizeof challenge.input.gate);
  memset(challenge.input.binary,0,sizeof challenge.input.binary);
  memset(challenge.input.block,0,sizeof challenge.input.block);
  memset(challenge.input.select,0,sizeof challenge.input.select);
  memset(challenge.output.gate,0,sizeof challenge.output.gate);
  memset(challenge.output.binary,0,sizeof challenge.output.binary);
  memset(challenge.output.block,0,sizeof challenge.output.block);
  memset(challenge.output.select,0,sizeof challenge.output.select);
  for (j = 0; j < 2; j++) {
    unsigned base = j ? Z_WIDTH : 0;
    unsigned bi;
    static const unsigned bits[2] = {0,63};
    for (bi = 0; bi < 2; bi++) {
      unsigned slot = 64*bits[bi], idx = slot*(Z_N/Z_K);
      for (i = 0; i < 25; i++) {
        Zp before = z_residual(&challenge,&trace[slot],idx,0), after;
        trace[slot].v[base+Z_A+i] ^= 1;
        after = z_residual(&challenge,&trace[slot],idx,0);
        MUST((after != before) == (i == 0 || i > ZK4_SEED/8));
        trace[slot].v[base+Z_A+i] ^= 1;
      }
    }
  }
  /* Isolate a->first * a->binary[i] with gates zeroed, then verify full equations too. */
  build_challenge(&s,0);
  memset(challenge.input.gate,0,sizeof challenge.input.gate);
  memset(challenge.output.gate,0,sizeof challenge.output.gate);
  MUST(!residual_sum());
  for (j = 0; j < 2; j++) {
    unsigned base = j ? Z_WIDTH : 0;
    for (i = 1; i <= ZK4_SEED/8; i++) {
      Zp old = trace[64*i].v[base+Z_A+i];
      trace[64*i].v[base+Z_A+i] = 2;
      MUST(residual_sum());
      trace[64*i].v[base+Z_A+i] = old;
    }
  }
  build_challenge(&s,0);
  MUST(!residual_sum());
  for (j = 0; j < 2; j++) {
    unsigned base = j ? Z_WIDTH : 0;
    for (i = 1; i <= ZK4_SEED/8; i++) {
      Zp old = trace[64*i].v[base+Z_A+i];
      trace[64*i].v[base+Z_A+i] = 2;
      MUST(residual_sum());
      trace[64*i].v[base+Z_A+i] = old;
    }
  }
  /* Selector binary, sum-preserving non-binary, missing, wrong-row, and duplicate checks. */
  trace[0].v[Z_SELECT] = 2;
  MUST(residual_sum());
  trace[64].v[Z_SELECT] = Z_P-1;
  MUST(residual_sum());
  trace[0].v[Z_SELECT] = 1;
  trace[64].v[Z_SELECT] = 0;
  MUST(!residual_sum());
  trace[0].v[Z_SELECT] = 0;
  MUST(residual_sum());
  trace[64].v[Z_SELECT] = 1;
  MUST(residual_sum());
  trace[0].v[Z_SELECT] = 1;
  MUST(residual_sum());
  trace[64].v[Z_SELECT] = 0;
  MUST(!residual_sum());
  /* Rounds 48 through 63 are unconstrained mask slots. */
  for (i = 0; i < Z_WIDE; i++) {
    trace[48].v[i] = 123;
    trace[63].v[i] = 456;
    trace[64*63+48].v[i] = 789;
    trace[64*63+63].v[i] = 999;
  }
  MUST(!residual_sum());
  for (i = 0; i < Z_WIDE; i++) {
    trace[48].v[i] = 0;
    trace[63].v[i] = 0;
    trace[64*63+48].v[i] = 0;
    trace[64*63+63].v[i] = 0;
  }
  /* Shared selector: check matching nonzero rows and cross-row output splicing. */
  {
    ZPoint *saved_trace = calloc(Z_K,sizeof *saved_trace);
    Zk4OutputId orig_id = c.as.commitment;
    unsigned row, k;
    MUST(saved_trace != NULL);
    memcpy(saved_trace,trace,sizeof trace);
    for (row = 1; row < table.n; row++) {
      Zk4Opening other_in;
      Zk4OutputOpening other_out;
      Zk4Claim oc;
      ZStatement os;
      struct Z4Boundary obound;
      memset(&oc,0,sizeof oc);
      oc.mode = ZK4_COMMITTED;
      MUST(zk4_commit(&target.as.packed.program,&offer,table.records[row].token,
                      &other_in,&oc.input) == ZK_OK);
      MUST(zk4_commit_output(&target.as.packed.program,&offer,&other_in,
                             &other_out,&oc.as.commitment) == ZK_OK);
      MUST(z4_statement(&os,&obound,&target,&offer,&oc) == ZK_OK);
      memset(trace,0,sizeof trace);
      MUST(z4_witness(trace,&os,&other_in,row,&other_out));
      build_challenge(&os,0);
      MUST(!residual_sum());
      for (k = 0; k < Z_K; k++)
        memcpy(trace[k].v,saved_trace[k].v,Z_WIDTH*sizeof(Zp));
      c.as.commitment = oc.as.commitment;
      MUST(z4_statement(&s,&bound,&target,&offer,&c) == ZK_OK);
      build_challenge(&s,0);
      MUST((residual_sum() == 0) == (row == 1));
    }
    c.as.commitment = orig_id;
    MUST(z4_statement(&s,&bound,&target,&offer,&c) == ZK_OK);
    memcpy(trace,saved_trace,sizeof trace);
    free(saved_trace);
    build_challenge(&s,0);
    MUST(!residual_sum());
  }
  s.allowed[0] = 0;
  build_challenge(&s,0);
  MUST(residual_sum());
  s.allowed[0] = 1;
  /* F-03: circuit() must refuse lane >= Z4_LANES, NULL s->live, and PTZ3 lane >= Z3_LANES. */
  MUST(!z_challenge(&challenge,&domain,&s,&first,Z4_LANES));
  s.live = NULL;
  MUST(!z_challenge(&challenge,&domain,&s,&first,0));
  s.live = &bound;
  {
    ZStatement s3;
    memset(&s3,0,sizeof s3);
    s3.layout = z_layout(Z_PUBLIC,Z_PTZ3);
    MUST(!z_challenge(&challenge,&domain,&s3,&first,Z3_LANES));
  }
  /* Require both the input and output strips even in the last lane. */
  memset(first.bytes+Z4_FIRST-Z4_COINS,255,Z4_COINS);
  MUST(!z_challenge(&challenge,&domain,&s,&first,Z4_LANES-1));
  memset(first.bytes,0,Z4_FIRST);
  MUST(!z_challenge(&challenge,&domain,&s,&first,0));
}

/* Exercise every verify_lane() fault class on PTZ4 lane Z4_LANES - 1 directly,
   including Z4_BETA exact bounds and fold-canceling degree K+1 isolation. */
static void ptz4_verify_lane(void) {
  ZProver *p = calloc(1,sizeof *p);
  ZVerifier *v = calloc(1,sizeof *v);
  uint8_t *replies = malloc(Z4_REPLY);
  uint8_t *saved = malloc(Z_STRIDE);
  Zp *delta = malloc(Z_N*sizeof *delta);
  ZStatement s;
  struct Z4Boundary bound;
  Zk4Claim c = claim;
  Zk4OutputOpening out;
  uint8_t saved_beta[Z4_BETA];
  uint8_t *reply, *beta_slice;
  unsigned col, b, t, i, j, lane, last = Z4_LANES-1;
  MUST(p && v && replies && saved && delta);
  c.mode = ZK4_COMMITTED;
  MUST(zk4_commit_output(&target.as.packed.program,&offer,&input,&out,&c.as.commitment) == ZK_OK);
  MUST(z4_statement(&s,&bound,&target,&offer,&c) == ZK_OK);
  p->shape = s.layout;
  MUST(z_domain(&p->domain) && z_domain(&v->domain));
  MUST(z4_witness(p->point,&s,&input,0,&out));
  for (col = 0; col < s.layout.width; col++) {
    for (b = 0; b < 64; b++) {
      for (t = 0; t < Z4_ROUNDS; t++) p->v[64*b+t] = p->point[64*b+t].v[col];
      for (t = Z4_ROUNDS; t < 64; t++) p->v[64*b+t] = (Zp)((col*31+b*17+t)%Z_P);
    }
    z_extend(&p->domain,p->v);
    for (j = 0; j < Z_N; j++) p->point[j].v[col] = p->v[j];
  }
  for (lane = 0; lane < s.layout.lanes; lane++) {
    for (i = 0; i < Z_K; i++) p->v[i] = (Zp)((1+lane*13+i)%Z_P);
    memset(p->v+Z_K,0,(Z_N-Z_K)*sizeof *p->v);
    z_evaluate(&p->domain,p->v,Z_N);
    for (j = 0; j < Z_N; j++) p->point[j].v[s.layout.width+lane] = p->v[j];
    for (i = 1; i < 3*Z_K; i++) p->v[i] = (Zp)((2+lane*19+i)%Z_P);
    p->v[0] = zp_sub(0,zp_add(p->v[Z_K],p->v[2*Z_K]));
    memset(p->v+3*Z_K,0,(Z_N-3*Z_K)*sizeof *p->v);
    z_evaluate(&p->domain,p->v,Z_N);
    for (j = 0; j < Z_N; j++) p->point[j].v[s.layout.width+s.layout.lanes+lane] = p->v[j];
  }
  for (i = 0; i < Z4_FIRST/4; i++) z_store(p->seed.bytes+4*i,2u*(i+1));
  memcpy(v->seed.bytes,p->seed.bytes,Z4_FIRST);
  MUST(z_replies(p,&s,replies) == ZK_OK);
  for (i = 0; i < Z4_Q; i++) v->response.bytes[i] = (uint8_t)((i*7+3)&31);
  for (i = 0; i < (Z4_LANES*Z4_BETA)/4; i++)
    z_store(v->response.bytes+Z4_Q+4*i,2u*(3u+5u*i));
  z4_indices(v->index,&v->response);
  for (i = 0; i < Z4_Q; i++) v->point[i] = p->point[v->index[i]];
  MUST(z_check_replies(v,&s,replies) == ZK_OK);

  reply = replies+last*Z_STRIDE;
  beta_slice = v->response.bytes+Z4_Q+last*Z4_BETA;
  memcpy(saved,reply,Z_STRIDE);
  memcpy(saved_beta,beta_slice,sizeof saved_beta);

  /* Pin exact lane-15 Z4_BETA offset and 384-byte length. */
  for (i = 0; i < 16; i++) z_store(v->response.bytes+Z4_FINAL+4*i,2u*(i+1));
  memset(beta_slice,255,Z4_BETA);
  MUST(z_check_replies(v,&s,replies) == ZK_BUDGET);
  for (i = 0; i < Z_LOG-1; i++) z_store(beta_slice+4*i,2u*(i+3));
  z_store(beta_slice+Z4_BETA-4,2u*99);
  MUST(z_check_replies(v,&s,replies) == ZK_OK);
  memset(beta_slice+Z4_BETA-4,255,4);
  MUST(z_check_replies(v,&s,replies) == ZK_BUDGET);
  memcpy(beta_slice,saved_beta,sizeof saved_beta);
  memset(v->response.bytes+Z4_FINAL,0,64);

  /* Non-canonical field elements in B and F. */
  z_store(reply+8*Z_K-4,Z_P);
  MUST(z_check_replies(v,&s,replies) == ZK_FIELD);
  memcpy(reply,saved,Z_STRIDE);
  z_store(reply+20*Z_K-4,Z_P);
  MUST(z_check_replies(v,&s,replies) == ZK_FIELD);
  memcpy(reply,saved,Z_STRIDE);

  /* High-degree B rejected by z_fold. */
  MUST(z_read(p->v,reply,2*Z_K));
  z_interpolate(&v->domain,p->v,2*Z_K);
  p->v[Z_K] = zp_add(p->v[Z_K],1);
  z_evaluate(&v->domain,p->v,2*Z_K);
  z_write(reply,p->v,2*Z_K);
  MUST(z_check_replies(v,&s,replies) == ZK_FOLD);
  memcpy(reply,saved,Z_STRIDE);

  /* Fold-canceling degree K+1 delta added to both B and lane-15 mask R:
     z_fold and z_blend pass, strictly isolating z_low_degree for Z_PTZ4. */
  {
    ZCoins coins;
    Zp beta[Z_LOG];
    z_stream(&coins,beta_slice,Z4_BETA);
    MUST(z_sample(&coins,beta,Z_LOG));
    memset(delta,0,Z_N*sizeof *delta);
    delta[Z_K] = zp_sub(0,beta[0]);
    delta[Z_K+1] = 1;
    z_evaluate(&v->domain,delta,Z_N);
    MUST(z_read(p->v,reply,2*Z_K));
    for (i = 0; i < 2*Z_K; i++) p->v[i] = zp_add(p->v[i],delta[4*i]);
    memcpy(v->folded,p->v,sizeof v->folded);
    MUST(z_fold(&v->domain,v->folded,beta));
    z_write(reply,p->v,2*Z_K);
    for (i = 0; i < Z4_Q; i++)
      v->point[i].v[s.layout.width+last] =
        zp_add(v->point[i].v[s.layout.width+last],delta[v->index[i]]);
    MUST(z_check_replies(v,&s,replies) == ZK_FOLD);
    memcpy(reply,saved,Z_STRIDE);
    for (i = 0; i < Z4_Q; i++)
      v->point[i].v[s.layout.width+last] = p->point[v->index[i]].v[s.layout.width+last];
  }

  /* Constant +1 shift in B passes z_fold and z_low_degree, caught by z_blend. */
  MUST(z_read(p->v,reply,2*Z_K));
  for (i = 0; i < 2*Z_K; i++) p->v[i] = zp_add(p->v[i],1);
  z_write(reply,p->v,2*Z_K);
  MUST(z_check_replies(v,&s,replies) == ZK_FOLD);
  memcpy(reply,saved,Z_STRIDE);

  /* F[0] += 1 caught by ZK_SUM; F[1] += 1 caught by ZK_AIR. */
  MUST(z_read(p->v,reply+8*Z_K,3*Z_K));
  p->v[0] = zp_add(p->v[0],1);
  z_write(reply+8*Z_K,p->v,3*Z_K);
  MUST(z_check_replies(v,&s,replies) == ZK_SUM);
  memcpy(reply,saved,Z_STRIDE);
  MUST(z_read(p->v,reply+8*Z_K,3*Z_K));
  p->v[1] = zp_add(p->v[1],1);
  z_write(reply+8*Z_K,p->v,3*Z_K);
  MUST(z_check_replies(v,&s,replies) == ZK_AIR);
  memcpy(reply,saved,Z_STRIDE);

  MUST(z_check_replies(v,&s,replies) == ZK_OK);
  free(delta);
  free(saved);
  free(replies);
  free(v);
  free(p);
}

/* Select every row. Zero strings of different lengths must have distinct
   labels. Rows 0 and 30 share the empty result and its canonical label. */
static void full_table(void) {
  Repository repo = {1,1,{'a'},{'x'}};
  LookupBudget limits = {1,64,64,557};
  char frame[LOOKUP_FRAME+1] = "PIT1/1/1|https://github.com/a/x/issues|203f";
  size_t n = strlen(frame);
  StarkTarget *pair = &target.as.packed;
  ZStatement s;
  struct Z4Boundary bound;
  Zk4Claim c = {0};
  Zk4OutputOpening out;
  LookupOutput value;
  unsigned i, j;
  for (i = 0; i < 32; i++) {
    unsigned len = i == 31 ? 63 : i%30;
    MUST(n+6+2*len <= LOOKUP_FRAME);
    MUST(snprintf(frame+n,sizeof frame-n,"%04x%02x",65504u+i,len) == 6);
    n += 6;
    memset(frame+n,'0',2*len);
    n += 2*len;
  }
  MUST(lookup_prepare(&table,&repo,32,63,(const uint8_t *)frame,n,limits) == LK_OK);
  MUST(rom_compile(&pair->program,&weights,&cert) == ROM_OK);
  pair->nw = weights.size;
  pair->nc = cert.size;
  MUST(zk4_offer(&pair->program,&offer) == ZK_OK);
  for (i = 0; i < 32; i++) {
    const LookupOutput *row = &table.records[i].payload;
    unsigned canonical = LOOKUP_ROWS;
    MUST(z4_value_row(&table,row,&canonical) && canonical == (i == 30 ? 0 : i));
    MUST(zk4_commit(&pair->program,&offer,65504u+i,&input,&c.input) == ZK_OK);
    c.mode = ZK4_COMMITTED;
    MUST(zk4_commit_output(&pair->program,&offer,&input,&out,&c.as.commitment) == ZK_OK);
    MUST(zk4_open_output(&pair->program,&offer,&c.as.commitment,&out,&value) == ZK_OK);
    MUST(value.length == row->length && !memcmp(value.bytes,row->bytes,row->length));
    MUST(z4_statement(&s,&bound,&target,&offer,&c) == ZK_OK);
    MUST(z4_witness(trace,&s,&input,i,&out));
    for (j = 0; j < 64; j++) MUST(trace[64*j].v[Z_SELECT] == (j == i));
    if (i == 30 || i == 31) {
      c.mode = ZK4_PUBLIC;
      c.as.output = *row;
      MUST(z4_statement(&s,&bound,&target,&offer,&c) == ZK_OK);
      for (j = 0; j < 32; j++) MUST(s.allowed[j] == (j == i || (i == 30 && j == 0)));
      MUST(z4_witness(trace,&s,&input,i,NULL));
    }
  }
}

/* PTF1 wire checks. Keep the expected claim outside every proof. */
#include "forward.h"
#include "rom_internal.h"
#include "stark_internal.h"
#include "store/hash.h"
#include "gguf_oracle.h"

static unsigned checks, refusals, issued, rebuilt, visits, predictions;
static ForwardProof proof, replay;
static ForwardTarget packed;
static StarkClaim claim;
static LookupTable table;
static RomWeights w;
static RomCertificate c;

static void must(int ok, int line, const char *what) {
  checks++;
  if (!ok) {
    fprintf(stderr,"S12 test line %d, %s\n",line,what);
    exit(1);
  }
}
#define MUST(x) must((x),__LINE__,#x)
#include "forward_integer.h"
#include "forward_oracle.h"

static void rejected(ForwardError got, ForwardError expected, int line) {
  if (got != expected || expected == FW_OK) {
    fprintf(stderr,"S12 test line %d, got %s, expected %s\n",
            line,forward_code(got),forward_code(expected));
    exit(1);
  }
  refusals++;
}
#define REFUSE(x,e) rejected((x),(e),__LINE__)

typedef enum { REPEATED, OCTETS } Contents;

static void setup(unsigned n, unsigned bound, unsigned length, Contents contents) {
  char frame[4405];
  Repository repo = {1,1,{'a'},{'x'}};
  LookupBudget limits = {1,64,64,557};
  StarkTarget *t = &packed.as.packed;
  unsigned i, j;
  size_t at = (size_t)snprintf(frame,sizeof frame,
    "PIT1/1/1|https://github.com/a/x/issues|%02x%02x",n,bound);
  MUST(length <= bound && n <= 32 && bound <= 63);
  for (j = 0; j < n; j++) {
    unsigned used = contents == OCTETS && j == 4 ? 4 : length;
    MUST(at+6+2*used < sizeof frame);
    at += (size_t)snprintf(frame+at,sizeof frame-at,"%04x%02x",
                           j+1 == n ? 65535u : 257+31*j,used);
    for (i = 0; i < used; i++) {
      unsigned b = contents == OCTETS ? 63*j+i :
                   i == 0 ? 0 : i == 1 ? 255 : (j*13+i*17)%256;
      at += (size_t)snprintf(frame+at,sizeof frame-at,"%02x",b);
    }
  }
  MUST(lookup_prepare(&table,&repo,n,bound,(const uint8_t *)frame,at,limits) == LK_OK);
  packed.kind = FORWARD_PACKED;
  t->program.table = &table;
  for (i = 0; i < 32; i++) t->program.key[i] = (uint8_t)(3+i);
  MUST(rom_compile(&t->program,&w,&c) == ROM_OK);
  t->weights = w.bytes;
  t->nw = w.size;
  t->certificate = c.bytes;
  t->nc = c.size;
}

static ForwardError check(const ForwardTarget *target, const ForwardProof *p) {
  return forward_verify(target,&claim,p->bytes,sizeof p->bytes);
}

static void run(const ForwardTarget *target, unsigned row) {
  unsigned token = table.records[row].token;
  StarkTarget *t = &packed.as.packed;
  MUST(stark_input(&t->program,token,&claim.input) == SP_OK);
  claim.output = table.records[row].payload;
  {
    ForwardError status = forward_prove(target,token,&proof);
    if (status != FW_OK)
      fprintf(stderr,"token %u prove %s, %s\n",token,forward_code(status),forward_cause(status));
    MUST(status == FW_OK);
    status = check(target,&proof);
    if (status != FW_OK)
      fprintf(stderr,"token %u verify %s\n",token,forward_code(status));
    MUST(status == FW_OK);
  }
  issued++;
  integer_oracle(t,token,proof.bytes);
}

static void flip(size_t index, ForwardError expected) {
  proof.bytes[index] ^= 1;
  REFUSE(check(&packed,&proof),expected);
  proof.bytes[index] ^= 1;
}

static void field_at(size_t at) {
  uint8_t original[32];
  memcpy(original,proof.bytes+at,32);
  memset(proof.bytes+at,0,32);
  proof.bytes[at] = 8;
  proof.bytes[at+7] = 17;
  proof.bytes[at+31] = 1;
  REFUSE(check(&packed,&proof),FW_FIELD);
  memcpy(proof.bytes+at,original,32);
}

static void statements(void) {
  StarkTarget *t = &packed.as.packed;
  StarkProof machine;
  StarkClaim saved = claim;
  static const unsigned header[] = {0,3,4,5,6,7,8,103,104,199,200,295,296,297,298,359};
  unsigned i;
  MUST(stark_prove(t,257,&machine) == SP_OK);
  REFUSE(forward_verify(&packed,&claim,machine.bytes,sizeof machine.bytes),FW_SIZE);
  MUST(stark_verify(t,&claim,proof.bytes,FORWARD_SIZE) == SP_SIZE);
  MUST(stark_verify(t,&claim,proof.bytes,STARK_SIZE) == SP_HEADER);
  REFUSE(forward_verify(&packed,&claim,proof.bytes,FORWARD_SIZE-1),FW_SIZE);
  REFUSE(forward_verify(&packed,&claim,proof.bytes,FORWARD_SIZE+1),FW_SIZE);
  REFUSE(forward_verify(&packed,&claim,NULL,FORWARD_SIZE),FW_SIZE);
  REFUSE(forward_verify(&packed,NULL,proof.bytes,FORWARD_SIZE),FW_INPUT);
  REFUSE(check(NULL,&proof),FW_TARGET);
  REFUSE(forward_prove(&packed,256,&replay),FW_INPUT);
  REFUSE(forward_prove(&packed,65536,&replay),FW_INPUT);
  REFUSE(forward_prove(&packed,258,&replay),FW_INPUT);
  REFUSE(forward_prove(&packed,257,NULL),FW_SIZE);
  for (i = 0; i < sizeof header/sizeof *header; i++) flip(header[i],FW_HEADER);
  claim.input.bytes[11] ^= 64;
  REFUSE(check(&packed,&proof),FW_INPUT);
  /* Identical payloads on two different addresses. */
  MUST(stark_input(&t->program,table.records[1].token,&claim.input) == SP_OK);
  REFUSE(check(&packed,&proof),FW_HEADER);
  claim = saved;
  claim.output.length = 255;
  REFUSE(check(&packed,&proof),FW_OUTPUT);
  claim = saved;
  claim.output.bytes[1] = 0;
  REFUSE(check(&packed,&proof),FW_OUTPUT);
  claim = saved;
  t->program.key[5] ^= 1;
  REFUSE(check(&packed,&proof),FW_TARGET);
  t->program.key[5] ^= 1;
  t->nw--;
  REFUSE(check(&packed,&proof),FW_TARGET);
  t->nw++;
  t->nc++;
  REFUSE(check(&packed,&proof),FW_TARGET);
  t->nc--;
  table.records[0].payload.bytes[0] ^= 1;
  REFUSE(check(&packed,&proof),FW_TARGET);
  table.records[0].payload.bytes[0] ^= 1;
  c.bytes[128+12*8+6] ^= 1;
  REFUSE(check(&packed,&proof),FW_TARGET);
  c.bytes[128+12*8+6] ^= 1;
  /* Include an unselected token, all 13 tensors and the final stop.
     Refresh the PTW digest. A stale digest must not decide these cases. */
  for (i = 0; i < 23; i++) {
    const unsigned fields[] = {4,5,8,10,11,14,15,16,84,101};
    unsigned at = i < 10 ? fields[i] : be(w.bytes+96+2*table.n+20*(i-10)+8,4);
    MUST(at < w.size);
    w.bytes[at] ^= 1;
    store_digest(w.bytes,w.size,c.bytes+96);
    REFUSE(check(&packed,&proof),FW_TARGET);
    w.bytes[at] ^= 1;
  }
  store_digest(w.bytes,w.size,c.bytes+96);
}

/* Row 1 consumes 00 and emits ff. Check the signs before changing
   the rounded lanes. Both signs of a half must round to even. */
static void half_ties(void) {
  static const struct {
    unsigned source, result;
    int numerator, rounded;
  } ties[] = {
    {56,358,1,0}, {57,359,-1,0},
    {340,367,3,2}, {348,375,-3,-2}
  };
  const uint8_t *row = proof.bytes+360+1270;
  unsigned i;
  MUST(be(row+4,2) == 0 && be(row+6,2) == 255 && be(row+2*350,2) == 2);
  for (i = 0; i < sizeof ties/sizeof *ties; i++) {
    MUST(be(row+2*ties[i].source,2) == (uint16_t)ties[i].numerator &&
         be(row+2*ties[i].result,2) == (uint16_t)ties[i].rounded);
    flip(360+1270+2*ties[i].result+1,FW_AIR);
  }
}

static void openings(void) {
  static const unsigned cells[] = {
    0,1,2,3,4,5,6,7,13,14,22,23,24,25,32,40,41,42,43,44,45,46,47,48,49,
    50,64,65,66,67,74,82,83,84,85,86,88,147,148,149,211,212,213,275,276,
    277,339,340,348,349,350,351,352,366,367,375,376,377,504,631,632,633,634
  };
  unsigned i;
  for (i = 0; i < sizeof cells/sizeof *cells; i++) flip(361+2*cells[i],FW_AIR);
  flip(360+1270+5,FW_AIR);       /* Feedback after zero. */
  half_ties();
  flip(360+1270+2*212+3,FW_AIR); /* Second activation. */
  flip(360+2540+6,FW_AIR);       /* Missing stop. */
  flip(360+2540+9,FW_AIR);       /* Restart after stop. */
  flip(360+3810+1,FW_AIR);
  flip(ODD-1,FW_AIR);
  field_at(ODD);
  field_at(QUOTIENT+32);
  field_at(FOLDS+32);
  flip(ODD+31,FW_ROOT);
  flip(QUOTIENT+63,FW_ROOT);
  flip(FOLDS+31,FW_ROOT);
  for (i = 0; i < 9; i++) flip(ROOT+96*i+17,FW_ROOT);
}

static void fresh_roots(void) {
  static const ForwardError errors[] = {
    FW_OK, FW_AIR, FW_DEGREE, FW_QUOTIENT, FW_DEGREE, FW_FOLD, FW_FINAL
  };
  int change;
  for (change = GOLD; change <= ALTER_END; change++) {
    reconstruct(&packed.as.packed,0,NULL,change);
    if (change == GOLD) MUST(check(&packed,&replay) == FW_OK);
    else REFUSE(check(&packed,&replay),errors[change]);
    if (change == ALTER_ROW) replay.bytes[360+2*212+1] ^= 1;
  }
}

static void inserted(void) {
  static uint8_t base[8192], data[1048576], expected[1048576];
  Fixture f = fixture(base,64);
  Sample samples[4];
  Expected cuts;
  GgufRequest req = {0};
  GgufError err;
  unsigned i;
  size_t size;
  ForwardTarget target = {0};
  StarkTarget *t = &packed.as.packed;
  req.count = 4;
  for (i = 0; i < 4; i++) {
    GgufRoute *r = req.entries+i;
    r->id = i == 3 ? 255 : i+1;
    r->slot = i == 3 ? 8192 : 5+i;
    r->program = t->program;
    r->weights.data = w.bytes;
    r->weights.size = w.size;
    r->certificate.data = c.bytes;
    r->certificate.size = c.size;
    samples[i].id = r->id;
    samples[i].slot = r->slot;
    samples[i].w = w.bytes;
    samples[i].c = c.bytes;
    samples[i].nw = w.size;
    samples[i].nc = c.size;
  }
  target.kind = FORWARD_GGUF;
  target.as.gguf.request = &req;
  target.as.gguf.id = 255;
  target.as.gguf.base.data = base;
  target.as.gguf.base.size = f.size;
  target.as.gguf.file.data = data;
  MUST(gguf_encode(target.as.gguf.base,&req,data,sizeof data,&size,&err));
  target.as.gguf.file.size = size;
  cuts = expected_file(expected,sizeof expected,base,&f,samples,4);
  MUST(cuts.size == size && !memcmp(expected,data,size));
  run(&target,2);
  reconstruct(t,2,&target.as.gguf,GOLD);
  MUST(!memcmp(proof.bytes,"PTF\1\4\377\40\0",8));
  for (i = 0; i < 13; i++) {
    size_t pos = cuts.cuts[3].begin[i];
    data[pos] ^= 1;
    store_digest(data+pos,cuts.cuts[3].length[i],data+cuts.cuts[3].info+104+32*i);
    REFUSE(check(&target,&proof),FW_ROUTE);
    memcpy(data,expected,size);
  }
  REFUSE(check(&packed,&proof),FW_HEADER);
  target.as.gguf.id = 2;
  REFUSE(check(&target,&proof),FW_HEADER);
  target.as.gguf.id = 7;
  REFUSE(check(&target,&proof),FW_ROUTE);
  target.as.gguf.id = 255;
  req.entries[3].slot--;
  REFUSE(check(&target,&proof),FW_ROUTE);
  req.entries[3].slot++;
  req.count = 3;
  REFUSE(check(&target,&proof),FW_ROUTE);
  req.count = 4;
  data[size-1] ^= 1;
  REFUSE(check(&target,&proof),FW_ROUTE);
  data[size-1] ^= 1;
  base[f.data] ^= 1;
  REFUSE(check(&target,&proof),FW_ROUTE);
  /* A second valid image with the same additions must not replay. */
  MUST(gguf_encode(target.as.gguf.base,&req,data,sizeof data,&size,&err));
  target.as.gguf.file.size = size;
  REFUSE(check(&target,&proof),FW_HEADER);
  base[f.data] ^= 1;
  req.entries[0].slot = 19;
  MUST(gguf_encode(target.as.gguf.base,&req,data,sizeof data,&size,&err));
  target.as.gguf.file.size = size;
  REFUSE(check(&target,&proof),FW_HEADER);
}

static void alphabet(void) {
  unsigned next = 0, j, p;
  setup(5,63,63,OCTETS);
  for (j = 0; j < 5; j++) {
    run(&packed,j);
    for (p = 0; p < claim.output.length; p++) {
      const uint8_t *row = proof.bytes+360+1270*p;
      MUST(be(row+6,2) == next && be(row+1270+4,2) == next);
      MUST(be(row+2*(376+next),2) == 18);
      next++;
    }
    MUST(be(proof.bytes+360+1270*p+6,2) == 256);
  }
  MUST(next == 256);
}

int main(void) {
  MUST(FORWARD_SIZE == 1399240u && sizeof proof.bytes == FORWARD_SIZE);
  setup(3,4,2,REPEATED);
  run(&packed,0);
  statements();
  openings();
  fresh_roots();
  inserted();
  setup(1,0,0,REPEATED);
  run(&packed,0);
  reconstruct(&packed.as.packed,0,NULL,GOLD);
  setup(1,63,1,REPEATED);
  run(&packed,0);
  alphabet();
  setup(32,63,63,REPEATED);
  MUST(w.size == 40590 && c.size == 24704);
  run(&packed,31);
  flip(360+63*1270+2*339+1,FW_AIR);
  flip(360+63*1270+2*632+1,FW_AIR);
  printf("S12 forward %u checks, %u proofs, %u refusals, %u reconstructions, "
         "%u predictions, %u hidden visits, 256 feedback bytes\n",
         checks,issued,refusals,rebuilt,predictions,visits);
  return 0;
}

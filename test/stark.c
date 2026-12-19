/* Public inputs, complete openings and checked target pairs. */
#include "stark_internal.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static unsigned checks, refused, proofs, reconstructions;
static LookupTable table;
static RomWeights ptw;
static RomCertificate ptc;
static StarkTarget target;
static StarkProof actual, other;
static StarkClaim claim;

static void must(int ok, unsigned line, const char *what) {
  checks++;
  if (!ok) {
    fprintf(stderr,"STARK check %u failed at line %u, %s\n",checks,line,what);
    exit(1);
  }
}
#define MUST(x) must((x),__LINE__,#x)
#include "stark_oracle.h"

static void fixture(unsigned rows, unsigned bound, unsigned length) {
  Repository repo = {1,1,{'a'},{'x'}};
  LookupBudget limits = {1,64,64,557};
  char frame[4405];
  int n;
  unsigned i, j;
  if (rows == 32) {
    repo.owner_size = 39;
    repo.name_size = 100;
    memset(repo.owner,'a',39);
    memset(repo.name,'x',100);
  }
  n = snprintf(frame,sizeof frame,"PIT1/1/1|https://github.com/%.*s/%.*s/issues|%02x%02x",
               (int)repo.owner_size,(char *)repo.owner,(int)repo.name_size,(char *)repo.name,rows,bound);
  MUST(n > 0 && n <= 180 && length <= bound);
  for (j = 0; j < rows; j++) {
    unsigned token = j+1 == rows ? 65535 : 257+9*j;
    /* The first two addresses in a short table can have the same payload. */
    MUST(n <= 4404-6-2*(int)length);
    n += snprintf(frame+n,sizeof frame-(size_t)n,"%04x%02x",token,length);
    for (i = 0; i < length; i++) {
      unsigned byte = i == 0 ? 0 : i == 1 ? 255 : (i+73*j)%256;
      n += snprintf(frame+n,sizeof frame-(size_t)n,"%02x",byte);
    }
  }
  MUST(n <= 4404 && (rows != 32 || n == 4404));
  MUST(lookup_prepare(&table,&repo,rows,bound,(uint8_t *)frame,(size_t)n,limits) == LK_OK);
  target.program.table = &table;
  for (i = 0; i < 32; i++) target.program.key[i] = (uint8_t)(i*11+13);
  MUST(rom_compile(&target.program,&ptw,&ptc) == ROM_OK);
  target.weights = ptw.bytes;
  target.nw = ptw.size;
  target.certificate = ptc.bytes;
  target.nc = ptc.size;
}

static StarkError verify(const StarkProof *p, size_t n) {
  return stark_verify(&target,&claim,p->bytes,n);
}

static void reject(StarkError got, StarkError want, int line) {
  if (got != want || want == SP_OK) {
    fprintf(stderr,"line %d got %s expected %s\n",line,stark_code(got),stark_code(want));
    exit(1);
  }
  refused++;
}
#define REFUSE(got,want) reject((got),(want),__LINE__)

static void prove(unsigned j, int compare) {
  unsigned token = table.records[j].token;
  MUST(stark_input(&target.program,token,&claim.input) == SP_OK);
  claim.output = table.records[j].payload;
  MUST(stark_prove(&target,token,&actual) == SP_OK);
  MUST(verify(&actual,sizeof actual.bytes) == SP_OK);
  proofs++;
  if (compare) {
    oracle(&target,&claim,&other,EXACT);
    if (memcmp(other.bytes,actual.bytes,28168)) {
      size_t i;
      for (i = 0; i < 28168 && actual.bytes[i] == other.bytes[i]; i++) {}
      fprintf(stderr,"first different proof byte %zu\n",i);
      exit(1);
    }
    MUST(verify(&other,28168) == SP_OK);
    reconstructions++;
  }
}

static void flip(size_t at, StarkError want) {
  MUST(at < 28168);
  actual.bytes[at] ^= 1;
  REFUSE(verify(&actual,28168),want);
  actual.bytes[at] ^= 1;
}

static void alternate(int kind, StarkError want) {
  oracle(&target,&claim,&other,kind);
  REFUSE(verify(&other,28168),want);
}

static void mutations(void) {
  static const unsigned bad_field[] = {808,11048,11080,20104,28136};
  static const unsigned cuts[] = {0,1,359,360,807,808,11047,11048,19239,19240,
                                  20103,20104,28167,28169};
  static const uint8_t p[32] = {8,0,0,0,0,0,0,17,0,0,0,0,0,0,0,0,
                                0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1};
  unsigned i;
  StarkClaim saved;
  fixture(2,4,2);
  prove(0,1);
  saved = claim;
  for (i = 0; i < sizeof cuts/sizeof cuts[0]; i++)
    REFUSE(verify(&actual,cuts[i]),SP_SIZE);
  REFUSE(verify(&actual,SIZE_MAX),SP_SIZE);
  for (i = 0; i < 360; i++) flip(i,SP_HEADER);
  for (i = 0; i < 7*4; i++) flip(360+i,SP_AIR);
  flip(807,SP_AIR);
  for (i = 0; i < 9; i++) flip(REF_ROOT+96*i+i,SP_ROOT);
  for (i = 0; i < sizeof bad_field/sizeof bad_field[0]; i++) {
    other = actual;
    memcpy(other.bytes+bad_field[i],p,32);
    REFUSE(verify(&other,28168),SP_FIELD);
  }
  alternate(BAD_FEEDBACK,SP_AIR);
  alternate(BAD_LDE,SP_DEGREE);
  alternate(BAD_Q_DEGREE,SP_DEGREE);
  alternate(BAD_DIVISION,SP_QUOTIENT);
  alternate(BAD_FOLD,SP_FOLD);
  alternate(BAD_CONSTANT,SP_FINAL);
  claim.input.bytes[0] ^= 1;
  REFUSE(verify(&actual,28168),SP_INPUT);
  MUST(stark_input(&target.program,65535,&claim.input) == SP_OK);
  REFUSE(verify(&actual,28168),SP_HEADER);
  claim = saved;
  claim.output.bytes[1] ^= 1;
  REFUSE(verify(&actual,28168),SP_OUTPUT);
  claim.output.length = 255;
  REFUSE(verify(&actual,28168),SP_OUTPUT);
  claim = saved;
  REFUSE(stark_input(&target.program,0,&claim.input),SP_INPUT);
  REFUSE(stark_prove(&target,258,&other),SP_INPUT);
  REFUSE(stark_prove(&target,65536+257,&other),SP_INPUT);
  claim = saved;
  target.program.key[15] ^= 1;
  REFUSE(verify(&actual,28168),SP_TARGET);
  REFUSE(stark_prove(&target,257,&other),SP_TARGET);
  target.program.key[15] ^= 1;
  target.nc--;
  REFUSE(verify(&actual,28168),SP_TARGET);
  target.nc++;
  ptc.bytes[target.nc-1] ^= 1;
  REFUSE(stark_prove(&target,257,&other),SP_TARGET);
  REFUSE(verify(&actual,28168),SP_TARGET);
  ptc.bytes[target.nc-1] ^= 1;
  ptw.bytes[target.nw-1] ^= 1;
  REFUSE(verify(&actual,28168),SP_TARGET);
  REFUSE(stark_prove(&target,257,&other),SP_TARGET);
  ptw.bytes[target.nw-1] ^= 1;
  MUST(verify(&actual,28168) == SP_OK);
  MUST(stark_prove(&target,257,&other) == SP_OK);
  MUST(!memcmp(actual.bytes,other.bytes,28168));
}

int main(void) {
  unsigned i;
  MUST(STARK_SIZE == 28168 && sizeof actual.bytes == 28168);
  fixture(1,0,0);
  prove(0,1);
  mutations();
  for (i = 0; i <= 63; i++) {
    fixture(1,63,i);
    prove(0,i == 0 || i == 1 || i == 31 || i == 63);
  }
  fixture(32,63,63);
  for (i = 0; i < 32; i++) prove(i,i == 0 || i == 31);
  printf("S9 checks=%u proofs=%u refusals=%u reconstructions=%u bytes=%u\n",
         checks,proofs,refused,reconstructions,(unsigned)STARK_SIZE);
  return 0;
}

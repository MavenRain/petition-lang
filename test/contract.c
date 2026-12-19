/* Independent finite checks of the public C boundary. */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "front/check.h"
#include "front/front.h"
#include "json.h"
#include "kernel/url.h"
#include "kernel/kernel.h"

typedef struct {
  Arena arena;
  Diag diag;
  Machine m;
} Fixture;

static unsigned maps, points, calls;
static char program[16384];
static size_t length;

static void expect(int ok, const char *what) {
  if (!ok) {
    fprintf(stderr, "FAIL contract %s\n%s\n", what, program);
    exit(1);
  }
}

static void emit(const char *format, ...) {
  va_list args;
  int n;
  va_start(args, format);
  n = vsnprintf(program + length, sizeof program - length, format, args);
  va_end(args);
  expect(n > 0 && (size_t)n < sizeof program - length, "fixture bound");
  length += (size_t)n;
}

static int prepare(Fixture *f, size_t arena_bytes) {
  DeclList declarations;
  arena_init(&f->arena, arena_bytes);
  diag_init(&f->diag);
  if (!front_load(&f->arena, "contract.lang", program, length, &declarations, &f->diag)) return 0;
  return check_program(&f->arena, &declarations, &f->m, &f->diag);
}

static void accept(Fixture *f) {
  const char *doc = NULL;
  size_t n = 0;
  if (!prepare(f, (size_t)1 << 26)) {
    diag_print(&f->diag, stderr);
    expect(0, "prepare");
  }
  expect(f->m.checked && !f->diag.set, "positive decision");
  expect(json_document(&f->m, &doc, &n) && n && doc == f->m.document &&
         n == f->m.document_len && n < DOCUMENT_BYTES && !doc[n], "published checked buffer");
}

static void unapproved(void) {
  Fixture f;
  const char *doc = NULL;
  size_t n = 0;
  FILE *stream = tmpfile();
  expect(stream != NULL, "stream");
  length = 0;
  emit("def bad : Nat -> Nat := fun n => natAdd n 1\n");
  expect(!prepare(&f, (size_t)1 << 26) && f.diag.set && !f.m.checked, "unsafe arithmetic");
  expect(!json_document(&f.m, &doc, &n) && !doc && !n, "JSON after a refusal");
  expect(!f.m.document && !f.m.document_len, "no pending output on refusal");
  expect(eval_command(&f.m, "bad", NULL, 0, stream, stderr) == 1 && !ftell(stream), "eval after refusal");
  arena_release(&f.arena);
  expect(!fclose(stream), "stream close");
  expect(!prepare(&f, 256) && f.diag.set, "insufficient checking space");
  arena_release(&f.arena);
}

static void permutation(unsigned n, const unsigned *p) {
  Fixture f;
  unsigned i;
  length = 0;
  emit("def A : U 0 := fiber 1 %u\ndef B : U 0 := fiber 2 %u\n", n, n);
  emit("def e : Equiv A B := iso A B");
  for (i = 0; i < n; i++) emit(" %u", p[i]);
  emit("\ndef p : Path (U 0) A B := ua e\n");
  emit("def direct : Path (U 0) A B := line (fun i => Glue B (patch (is0 i) A e empty))\n");
  emit("def beta : Path (Equiv A B) (pathEquiv p) e := refl\n");
  emit("def eta : Path (Path (U 0) A B) (ua (pathEquiv direct)) direct := refl\n");
  emit("def back : Path (U 0) B A := line (fun i => fill (fun j => U 0) A (side (is0 i) (fun j => at p j) empty) 1)\n");
  for (i = 0; i < n; i++) {
    emit("def image%u : El B := coe p 0 1 (point A %u)\n", i, i);
    emit("def round%u : Path (El A) (coe back 0 1 (point B %u)) (point A %u) := refl\n", i, p[i], i);
    emit("def section%u : PathP (fun i => El (at p i)) (point A %u) (point B %u) := line (fun i => coe p 0 i (point A %u))\n",
         i, i, p[i], i);
  }
  accept(&f);
  for (i = 0; i < n; i++) {
    char row[160];
    snprintf(row, sizeof row, "\"name\":\"image%u\",\"type\":\"El (fiber 2 %u)\",\"normal\":\"point (fiber 2 %u) %u\"", i, n, n, p[i]);
    expect(strstr(f.m.document, row) != NULL, "point and family match the independent table");
    points++;
  }
  arena_release(&f.arena);
  maps++;
}

static void enumerate(unsigned n, unsigned *p, unsigned next, unsigned used) {
  unsigned i;
  if (n == next) {
    permutation(n, p);
    return;
  }
  for (i = 0; i < n; i++) {
    if (used & (1u << i)) continue;
    p[next] = i;
    enumerate(n, p, next + 1, used | (1u << i));
  }
}

static void evaluate(Fixture *f, const char *name, char **args, int count, uint64_t expected) {
  FILE *stream = tmpfile();
  char got[64], want[64];
  expect(stream != NULL, "evaluation file");
  snprintf(want, sizeof want, "%llu\n", (unsigned long long)expected);
  expect(!eval_command(&f->m, name, args, count, stream, stderr), "eval");
  rewind(stream);
  expect(fgets(got, sizeof got, stream) && !strcmp(got, want) && fgetc(stream) == EOF, "exact result");
  expect(!fclose(stream), "evaluation close");
  calls++;
}

static void scalar_inputs(void) {
  static const uint64_t xs[] = {0, 1, 2, 7, 10, 4294967295u, UINT64_C(4294967296), UINT64_MAX-1, UINT64_MAX};
  Fixture f;
  unsigned i, j, b;
  char first[32], second[32], flag[2];
  char *args[] = {first, second, flag};
  size_t used;
  length = 0;
  emit("def pick : Nat -> Nat -> Flag -> Nat := fun a b c => flagIf c (natSub a b) (natSub b a)\n");
  emit("def leq : Nat -> Nat -> Flag := fun a b => natLe a b\n");
  emit("def eq : Nat -> Nat -> Flag := fun a b => natEq a b\n");
  emit("def repeated : Nat -> Nat -> Nat := fun a b => fold (fun (n : Nat) => natAdd n 3) 4 (flagIf (natLe a b) 7 2)\n");
  emit("def limit : Nat -> Nat := fun n => fold (fun (x : Nat) => natAdd x 0) n 4096\n");
  accept(&f);
  used = f.arena.used_bytes;
  f.m.fuel = 0;
  for (i = 0; i < sizeof xs / sizeof xs[0]; i++) {
    snprintf(first, sizeof first, "%llu", (unsigned long long)xs[i]);
    evaluate(&f, "limit", args, 1, xs[i]);
    for (j = 0; j < sizeof xs / sizeof xs[0]; j++) {
      snprintf(second, sizeof second, "%llu", (unsigned long long)xs[j]);
      for (b = 0; b <= 1; b++) {
        uint64_t a = b ? xs[i] : xs[j], d = b ? xs[j] : xs[i];
        flag[0] = (char)('0' + b);
        flag[1] = 0;
        evaluate(&f, "pick", args, 3, a < d ? 0 : a - d);
      }
      evaluate(&f, "leq", args, 2, xs[i] <= xs[j]);
      evaluate(&f, "eq", args, 2, xs[i] == xs[j]);
      evaluate(&f, "repeated", args, 2, xs[i] <= xs[j] ? 25 : 10);
    }
  }
  expect(f.arena.used_bytes == used && f.m.fuel == 0, "no further normalization");
  arena_release(&f.arena);
}

static void source_limit(void) {
  Arena a;
  DeclList decls;
  Diag diag;
  char *spaces = malloc(SOURCE_MAX_BYTES + 1u);
  expect(spaces != NULL, "allocate source");
  memset(spaces, ' ', SOURCE_MAX_BYTES + 1u);
  arena_init(&a, (size_t)1 << 27);
  diag_init(&diag);
  expect(front_load(&a, "fits", spaces, SOURCE_MAX_BYTES, &decls, &diag), "maximum source");
  arena_release(&a);
  expect(!front_load(&a, "too-long", spaces, SOURCE_MAX_BYTES + 1u, &decls, &diag) &&
         diag.set && !strcmp(diag.code, "IO_SIZE"), "reject large source at C boundary");
  arena_release(&a);
  free(spaces);
}

/* Independent reference calculations. Use the public display of a closed
   class. Do not use the kernel's table accessors or its numbering. */
static void pair_result(const Fixture *f, unsigned i, int dual, unsigned a, unsigned b) {
  char normal[64];
  const DefInfo *d = &f->m.defs[f->m.def_count-8+i];
  snprintf(normal, sizeof normal, "%s (fiber 40 2) %u %u", dual ? "dual" : "cell", a, b);
  expect(d->normal && !strcmp(d->normal, normal), "both observations");
}

static void presentation(const unsigned *front, const unsigned *rear) {
  unsigned i;
  length = 0;
  emit("def A : U 0 := fiber 40 2\ndef V : View A := views A (row");
  for (i = 0; i < 8; i++) emit(" %u", front[i]);
  emit(") (row");
  for (i = 0; i < 8; i++) emit(" %u", rear[i]);
  emit(")\n");
}

static void all_views(void) {
  unsigned sequence, count = 0;
  Fixture f;
  for (sequence = 0; sequence < 65536; sequence++) {
    unsigned front[8], rear[8], uses[2][2] = {{0}}, i;
    for (i = 0; i < 8; i++) {
      front[i] = (sequence >> i) & 1;
      rear[i] = (sequence >> (8+i)) & 1;
      uses[front[i]][rear[i]]++;
    }
    if (uses[0][0] != 2 || uses[0][1] != 2 || uses[1][0] != 2 || uses[1][1] != 2)
      continue;
    presentation(front, rear);
    for (i = 0; i < 8; i++)
      emit("def q%u : CellQ V := classOf V %u\n", i, i);
    accept(&f);
    for (i = 0; i < 8; i++) pair_result(&f, i, 0, front[i], rear[i]);
    arena_release(&f.arena);
    count++;
  }
  expect(count == 2520, "every balanced pair of observation tables");
  printf("S4 views %u presentations, %u positions\n", count, 8*count);
}

static void raw_tables(void) {
  const unsigned a[] = {1,0,1,0,1,1,0,0}, b[] = {1,1,1,0,0,0,1,0};
  unsigned x, y, i, j, mask, total = 0;
  Fixture f;
  for (x = 0; x < 8; x++) {
    for (y = 0; y < 8; y++) {
      presentation(a, b);
      emit("def step : Step A V := steps A V (row %u %u)\n", x, y);
      for (i = 0; i < 8; i++)
        emit("def q%u : CellQ V := bindCell (classOf V %u) step\n", i, i);
      accept(&f);
      for (i = 0; i < 8; i++) pair_result(&f, i, 0, a[a[i] ? y : x], b[b[i] ? y : x]);
      arena_release(&f.arena);
    }
  }
  for (mask = 0; mask < 256; mask++) {
    int respects = 1;
    unsigned bit[8];
    presentation(a, b);
    emit("def read : Probe V A := probeOf V A (row");
    for (i = 0; i < 8; i++) {
      bit[i] = (mask >> i) & 1;
      emit(" %u", bit[i]);
      for (j = 0; j < i; j++)
        if (a[i] == a[j] && b[i] == b[j] && bit[i] != bit[j]) respects = 0;
    }
    emit(")\n");
    for (i = 0; i < 8; i++)
      emit("def d%u : DualQ V := extendCell (dualOf V %u) V read\n", i, i);
    if (respects) {
      accept(&f);
      for (i = 0; i < 8; i++)
        pair_result(&f, i, 1, bit[i], a[i] == b[i] ? bit[i] : 1-bit[i]);
      total++;
    } else {
      expect(!prepare(&f, (size_t)1 << 26) && !f.m.checked && !f.m.document &&
             !f.m.document_len && !strcmp(f.diag.code, "K_DESCENT"), "unobservable class choice");
    }
    arena_release(&f.arena);
  }
  expect(total == 16, "exact descent domain");
  printf("S4 tables 64 raw continuations, 256 probes, %u accepted, %u refused\n",
         total, 256-total);
}

/* On two elements a fixed unit determines three products. The fourth
   either gives the group or an absorbing point. Both are associative.
   The only involution that fixes the chosen unit is the identity. */
static void two_element_tables(void) {
  unsigned bits, unit, star, admitted = 0, product_errors = 0, twist_errors = 0;
  for (bits = 0; bits < 16; bits++) {
    for (unit = 0; unit < 2; unit++) {
      for (star = 0; star < 4; star++) {
        unsigned aa = bits & 1, ab = (bits >> 1) & 1;
        unsigned ba = (bits >> 2) & 1, bb = bits >> 3;
        int has_unit = unit ? !ab && !ba && bb : !aa && ab && ba;
        Fixture f;
        length = 0;
        emit("def G : U 0 := fiber 50 2\ndef M : Monoid G := monoidOf G %u ", unit);
        emit("(rows (row %u %u) (row %u %u)) (row %u %u)\n",
             aa, ab, ba, bb, star & 1, star >> 1);
        if (has_unit && star == 2) {
          accept(&f);
          admitted++;
        } else {
          expect(!prepare(&f, (size_t)1 << 26) && !f.m.checked && !f.m.document &&
                 !f.m.document_len && !strcmp(f.diag.code, has_unit ? "K_TWIST" : "K_MONOID"),
                 "binary multiplication or twist");
          if (has_unit) twist_errors++;
          else product_errors++;
        }
        arena_release(&f.arena);
      }
    }
  }
  expect(admitted == 4 && product_errors == 112 && twist_errors == 12, "binary table counts");
  printf("S4 monoids %u accepted, %u bad products, %u bad twists\n",
         admitted, product_errors, twist_errors);
}

/* Cyclic addition checks every supported table size. The inverse
   is computed independently from the product and member operations. */
static void cyclic_tables(void) {
  unsigned n, i, j;
  Fixture f;
  for (n = 1; n <= 6; n++) {
    length = 0;
    emit("def G : U 0 := fiber 52 %u\ndef M : Monoid G := monoidOf G 0 (rows", n);
    for (i = 0; i < n; i++) {
      emit(" (row");
      for (j = 0; j < n; j++) emit(" %u", (i+j) % n);
      emit(")");
    }
    emit(") (row");
    for (i = 0; i < n; i++) emit(" %u", (n-i) % n);
    emit(")\ndef inverse : Path (On (Member M) (Together (Member M) (Member M))) "
         "(fun x => together (times (twist x) x) (times x (twist x))) "
         "(fun x => together (unitOf M) (unitOf M)) := refl\n");
    for (i = 0; i < n; i++)
      for (j = 0; j < n; j++)
        emit("def product%u%u : Path (Member M) (times (member M %u) (member M %u)) "
             "(member M %u) := refl\n", i, j, i, j, (i+j) % n);
    accept(&f);
    arena_release(&f.arena);
  }
  puts("S4 cyclic orders 1 through 6, 91 products");
}

static void failed_link(void) {
  Fixture f;
  const char *doc = NULL;
  size_t n = 0;
  FILE *output = tmpfile(), *diagnostic = tmpfile();
  expect(output && diagnostic, "refusal streams");
  length = 0;
  emit("def earlier : Codebase := codebase \"https://github.com/a/b\"\n");
  emit("def link : Issues earlier := issuesOf earlier\n");
  emit("def failed : Path (Parsed (Issues earlier)) (ok link) "
       "(parseIssues earlier \"https://github.com/a/fork/issues\") := refl\n");
  expect(!prepare(&f, (size_t)1 << 26) && f.diag.set &&
         !strcmp(f.diag.code, "K_ENDPOINT") && !f.m.checked, "dependent law refused");
  expect(!json_document(&f.m, &doc, &n) && !doc && !n &&
         !f.m.document && !f.m.document_len, "no earlier link report");
  expect(eval_command(&f.m, "link", NULL, 0, output, diagnostic) == 1 &&
         !ftell(output), "no earlier link value");
  expect(!fclose(output) && !fclose(diagnostic), "close refusal streams");
  arena_release(&f.arena);
}

static void later_failure(void) {
  Fixture f;
  const char *doc = NULL;
  size_t n = 0;
  emit("def a : Address t := address t 257\n"
       "def bad : Path (Position a) (COUNT (SELECT a)) (position a 1) := refl\n");
  expect(!prepare(&f, (size_t)1 << 26) && f.diag.set && !strcmp(f.diag.code, "K_ENDPOINT"),
         "later dependent failure");
  expect(!f.m.checked && !kernel_table(&f.m, "t", NULL, NULL) &&
         !json_document(&f.m, &doc, &n) && !doc && !n, "no table after refusal");
  arena_release(&f.arena);
}

static void lookup_boundary(int longest) {
  Fixture f, limited;
  const LookupTable *t;
  char owner[40], name[101];
  int line = 0, col = 0;
  size_t needed, base_size, table_size;
  unsigned i, j, base_work;
  memset(owner, 'a', 39);
  memset(name, 'x', 100);
  owner[longest ? 39 : 1] = 0;
  name[longest ? 100 : 1] = 0;
  length = 0;
  emit("def base : Codebase := codebase \"https://github.com/%s/%s\"\n"
       "def c : Issues base := issuesOf base\n"
       "def t : IssueTable c 32 63 := tableOf c 32 63 \"PIT1/1/1|https://github.com/%s/%s/issues|203f",
       owner, name, owner, name);
  for (i = 0; i < 32; i++) {
    emit("%04x3f", 257+i);
    for (j = 0; j < 63; j++) emit("%02x", (i*63+j)%256);
  }
  emit("\"\n");
  table_size = length;
  emit("def allRuns : (addr : Address t) ->\n"
       " Path (Prod (Output addr) (Prod (State addr) (Trace addr)))\n"
       " (pair (outputOf (runTrace addr)) (pair (finalOf (runTrace addr)) (runTrace addr)))\n"
       " (pair (outputOf (recordTrace addr)) (pair (halted addr) (recordTrace addr)))\n"
       " := fun chosen => refl\n");
  accept(&f);
  t = kernel_table(&f.m, "t", &line, &col);
  expect(t && line == 3 && col == 1 && t->size == (longest ? 4404u : 4267u),
         "checked table at its declaration");
  expect(!kernel_table(&f.m, "c", &line, &col) && !kernel_table(&f.m, "allRuns", &line, &col),
         "no table from a link or a proof");
  needed = f.arena.used_bytes;
  printf("S6 cost full32 frame=%zu work=%u report=%zu arena=%zu\n",
         t->size, f.m.kernel_work, f.m.document_len, needed);
  base_work = f.m.kernel_work;
  base_size = length;
  arena_release(&f.arena);
  memset(&limited, 0, sizeof limited);
  expect(needed && !prepare(&limited, needed-1) && limited.diag.set &&
         !strcmp(limited.diag.code, "OOM") && !limited.m.checked &&
         !kernel_table(&limited.m, "t", &line, &col) && !limited.m.document,
         "one byte below the required arena gives no table or report");
  arena_release(&limited.arena);
  expect(prepare(&limited, needed) && limited.m.checked &&
         limited.arena.used_bytes == needed, "exact arena fits all addresses");
  arena_release(&limited.arena);
  emit("def layer : Rom t := romOf t\n"
       "def last : Address t := address t 288\n"
       "def lastRun : Path (Trace last) (romTrace layer last) (recordTrace last) := refl\n");
  accept(&f);
  t = kernel_table(&f.m, "t", &line, &col);
  expect(t && f.m.kernel_work >= base_work + 200704u && f.m.kernel_work <= 1000000u,
         "full layer charge with the last trace and all S6 obligations");
  expect(!kernel_table(&f.m, "layer", &line, &col), "the observation is not an entry");
  needed = f.arena.used_bytes;
  printf("S7 cost full32 frame=%zu work=%u report=%zu arena=%zu\n",
         t->size, f.m.kernel_work, f.m.document_len, needed);
  arena_release(&f.arena);
  memset(&limited,0,sizeof limited);
  expect(needed && !prepare(&limited,needed-1) && limited.diag.set &&
         !strcmp(limited.diag.code,"OOM") && !limited.m.checked &&
         !kernel_table(&limited.m,"t",NULL,NULL) && !limited.m.document,
         "no layer, table or report one byte below the full layer limit");
  arena_release(&limited.arena);
  expect(prepare(&limited,needed) && limited.m.checked && limited.arena.used_bytes == needed,
         "exact arena for the full layer");
  arena_release(&limited.arena);
  emit("def excess : GgufBlock t 1 := storeBlock layer 1\n");
  expect(!prepare(&limited,(size_t)1 << 26) && limited.diag.set &&
         !strcmp(limited.diag.code,"K_BOUND") && !limited.m.checked &&
         !kernel_table(&limited.m,"t",NULL,NULL) && !limited.m.document,
         "the two large bundles together exceed the work cap");
  arena_release(&limited.arena);
  length = base_size;
  program[length] = 0;
  later_failure();
  length = table_size;
  program[length] = 0;
  emit("def layer : Rom t := romOf t\n"
       "def stored : GgufBlock t 255 := storeBlock layer 255\n"
       "def loaded : Rom t := loadBlock stored\n"
       "def roundTrip : Path (Rom t) loaded layer := refl\n"
       "def decisions : (addr : Address t) ->\n"
       " Path (Prod (Trace addr) (Prod (Output addr) (Prod (State addr) (Prod (Symbol addr) (State addr)))))\n"
       " (pair (romTrace loaded addr) (pair (outputOf (romTrace loaded addr))\n"
       "   (pair (finalOf (romTrace loaded addr)) (stepAt (romTrace loaded addr) (position addr 63)))))\n"
       " (pair (recordTrace addr) (pair (outputOf (recordTrace addr))\n"
       "   (pair (halted addr) (pair (stopSymbol (stopAt addr)) (halted addr)))))\n"
       " := fun chosen => refl\n");
  accept(&f);
  t = kernel_table(&f.m,"t",&line,&col);
  expect(t && f.m.kernel_work >= 200704u+214728u && f.m.kernel_work <= 1000000u &&
         !kernel_table(&f.m,"stored",NULL,NULL),"stored layer and every last decision");
  needed = f.arena.used_bytes;
  printf("S8 cost full32 frame=%zu work=%u report=%zu arena=%zu\n",
         t->size,f.m.kernel_work,f.m.document_len,needed);
  arena_release(&f.arena);
  expect(needed && !prepare(&limited,needed-1) && limited.diag.set &&
         !strcmp(limited.diag.code,"OOM") && !limited.m.checked &&
         !kernel_table(&limited.m,"t",NULL,NULL) && !limited.m.document,
         "no converted layer with one byte too little");
  arena_release(&limited.arena);
  expect(prepare(&limited,needed) && limited.m.checked && limited.arena.used_bytes == needed,
         "exact arena for the full stored layer and its proofs");
  arena_release(&limited.arena);
  later_failure();
}

static void costs(void) {
  static const char *const paths[] = {
    "examples/cells.lang", "test/finite/monad.lang", "test/finite/dual.lang",
    "test/finite/action.lang", "test/finite/interval.lang", "test/finite/varying.lang",
    "test/finite/projection.lang", "examples/links.lang", "test/links/laws.lang",
    "test/links/boundaries.lang", "test/links/parse.lang", "test/links/substitution.lang",
    "examples/lookup.lang", "test/lookup/laws.lang", "test/lookup/transport.lang",
    "test/store/lookup.lang", "test/store/lookup-vector.lang",
    "test/weights/laws.lang", "test/weights/transport.lang",
    "test/gguf/laws.lang", "test/gguf/transport.lang"
  };
  unsigned i;
  for (i = 0; i < sizeof paths / sizeof *paths; i++) {
    Fixture f;
    FILE *in = fopen(paths[i], "rb");
    expect(in != NULL, "finite input");
    length = fread(program, 1, sizeof program, in);
    expect(length < sizeof program && feof(in) && !ferror(in) && !fclose(in), "bounded read");
    program[length] = 0;
    accept(&f);
    expect(f.m.kernel_work > 0 && f.m.kernel_work <= 1000000, "charged kernel work");
    if (!strcmp(paths[i], "test/links/laws.lang"))
      expect(f.m.kernel_work >= URL_PROOF_COST, "structural work included");
    printf("S%u cost %s work=%u report=%zu arena=%zu\n",
           strstr(paths[i], "gguf") ? 8u : strstr(paths[i], "weights") ? 7u :
           strstr(paths[i], "lookup") ? 6u :
           strstr(paths[i], "links") ? 5u : 4u, paths[i],
           f.m.kernel_work, f.m.document_len, f.arena.used_bytes);
    arena_release(&f.arena);
  }
}

int main(void) {
  unsigned i, p[8] = {7, 3, 1, 4, 0, 6, 2, 5};
  unapproved();
  failed_link();
  lookup_boundary(0);
  lookup_boundary(1);
  source_limit();
  scalar_inputs();
  permutation(8, p);
  for (i = 0; i <= 5; i++) enumerate(i, p, 0, 0);
  expect(maps == 155 && points == 727 && calls == 414, "case count");
  printf("contracts: %u bijections, %u transported points, %u scalar calls\n", maps, points, calls);
  costs();
  two_element_tables();
  cyclic_tables();
  raw_tables();
  all_views();
  return 0;
}

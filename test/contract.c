/* Independent finite checks of the public C boundary. */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "front/check.h"
#include "front/front.h"
#include "json.h"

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

int main(void) {
  unsigned i, p[8] = {7, 3, 1, 4, 0, 6, 2, 5};
  unapproved();
  source_limit();
  scalar_inputs();
  permutation(8, p);
  for (i = 0; i <= 5; i++) enumerate(i, p, 0, 0);
  expect(maps == 155 && points == 727 && calls == 414, "case count");
  printf("contracts: %u bijections, %u transported points, %u scalar calls\n", maps, points, calls);
  return 0;
}

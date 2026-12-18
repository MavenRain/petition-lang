/* Check the public commands in a fresh directory under build. */
#define _DARWIN_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#include <dirent.h>
#include <errno.h>
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

extern char **environ;
#define CLI "build/langc"
#define MAX_N "18446744073709551615"
#define CAP (1024 * 1024 + 1)
static char out[CAP], err[CAP], buf[CAP], previous[4096];
static char tmp[] = "build/s2-XXXXXX", dst[128], src[128];
static const char sentinel[] = "existing destination\n\0tail";
static unsigned cases, failures, refusals, examples;
static int baseline;

static void need(int ok, const char *what) {
  if (!ok) {
    fprintf(stderr, "test setup failed, %s\n", what);
    exit(2);
  }
}

static size_t read_all(FILE *f, char *data) {
  size_t n;
  need(f != NULL && fseek(f, 0, SEEK_SET) == 0, "seek");
  n = fread(data, 1, CAP, f);
  need(n < CAP && !ferror(f) && fclose(f) == 0, "read");
  data[n] = 0;
  return n;
}

static int run(char *const args[]) {
  FILE *o = tmpfile(), *e = tmpfile();
  posix_spawn_file_actions_t act;
  pid_t child;
  int status;
  size_t n, m;
  need(o && e && !posix_spawn_file_actions_init(&act), "spawn actions");
  need(!posix_spawn_file_actions_adddup2(&act, fileno(o), 1), "redirect stdout");
  need(!posix_spawn_file_actions_adddup2(&act, fileno(e), 2), "redirect stderr");
  need(!posix_spawn(&child, CLI, &act, NULL, args, environ), "spawn");
  posix_spawn_file_actions_destroy(&act);
  need(waitpid(child, &status, 0) == child && WIFEXITED(status), "child signal");
  n = read_all(o, out);
  m = read_all(e, err);
  need(n == strlen(out) && m == strlen(err), "unexpected NUL");
  cases++;
  return WEXITSTATUS(status);
}

static void verify(int ok, const char *file, const char *mode, const char *want) {
  if (ok) return;
  failures++;
  fprintf(stderr, "FAIL %s %s expected %s, stdout %.180s stderr %.240s\n", file, mode, want, out, err);
}

static void refused(char *file, char *code) {
  char *check[] = {CLI, "check", file, NULL};
  char *eval[] = {CLI, "eval", file, "bad", NULL};
  char *build[] = {CLI, "build", file, NULL};
  char *write[] = {CLI, "build", file, "-o", dst, NULL};
  char prefix[96];
  FILE *f;
  int line = 0, col = 0;
  int rc = run(check);
  int loc = sscanf(err, "langc: %*[^:]: %*[^:]: %d:%d:", &line, &col);
  snprintf(prefix, sizeof prefix, "langc: %s: ", code);
  printf("%s check=%d out=%zu %s", file, rc, strlen(out), err);
  if (!*err) printf("%s", out);
  verify(rc == 1 && !out[0] && !strncmp(err, prefix, strlen(prefix))
         && loc == 2 && line > 0 && col > 0, file, "check", code);
  if (!strcmp(file, "test/safety/domain.lang"))
    verify(line == 1 && strstr(err, "domain/domain.lang:11:24") != NULL, file, "location", "call and domain sites");
  refusals++;
  /* The old kit can start an unbounded run on these inputs. */
  if (baseline) return;
  need(strlen(err) < sizeof previous, "diagnostic size");
  strcpy(previous, err);
  verify(run(eval) == 1 && !out[0] && !strcmp(err, previous), file, "eval", code);
  verify(run(build) == 1 && !out[0] && !strcmp(err, previous), file, "build", code);
  f = fopen(dst, "wb");
  need(f && fwrite(sentinel, 1, sizeof sentinel, f) == sizeof sentinel && !fclose(f), "sentinel");
  verify(run(write) == 1 && !out[0] && !strcmp(err, previous), file, "-o existing", code);
  verify(read_all(fopen(dst, "rb"), buf) == sizeof sentinel && !memcmp(buf, sentinel, sizeof sentinel),
         file, "destination", "unchanged");
  need(!unlink(dst), "unlink sentinel");
  verify(run(write) == 1 && !out[0] && !strcmp(err, previous), file, "-o new", code);
  verify(access(dst, F_OK) && errno == ENOENT, file, "destination", "absent");
}

static void suite(const char *dir) {
  char path[256], file[96], code[64];
  FILE *f;
  snprintf(path, sizeof path, "%s/expect.txt", dir);
  f = fopen(path, "r");
  need(f != NULL, "open expectations");
  while (fscanf(f, "%95s %63s", file, code) == 2) {
    snprintf(path, sizeof path, "%s/%s", dir, file);
    refused(path, code);
  }
  need(feof(f) && !fclose(f), "read expectations");
}

static void value(char *file, char *name, char *a, char *b, char *c, char *want) {
  char *args[] = {CLI, "eval", file, name, a, b, c, NULL};
  verify(run(args) == 0 && !err[0] && !strcmp(out, want), file, name, want);
}

static void entry_call(char *name, char *a, char *b) {
  char *args[] = {CLI, "eval", "examples/entries.lang", name, a, b, NULL};
  const char *prefix = "langc: EVAL_OVERFLOW: addPrice: ";
  verify(run(args) == 1 && !out[0] && !strncmp(err, prefix, strlen(prefix)), args[2], name, prefix);
}

static void positives(void) {
  char *f = "test/safety/variable-safe.lang";
  char *p = "test/kernel/computation.lang";
  char *q = "test/safety/controls.lang";
  char *paths[] = {p, "test/kernel/execution.lang", "test/kernel/overlap.lang", q, f,
                   "probe/indexed.lang", "test/safety/type-field.lang", "test/kernel/substitution.lang"};
  size_t i;
  for (i = 0; i < sizeof paths / sizeof *paths; i++) {
    char *check[] = {CLI, "check", paths[i], NULL};
    char *build[] = {CLI, "build", paths[i], NULL};
    char *write[] = {CLI, "build", paths[i], "-o", dst, NULL};
    verify(run(check) == 0 && !err[0] && !strcmp(out, "ok\n"), paths[i], "check", "ok");
    if (baseline) continue;
    verify(run(build) == 0 && !err[0] && *out, paths[i], "build", "document");
    if (!strncmp(paths[i], "test/kernel/", 12))
      verify(strstr(out, "\"petition-kernel\":1") != NULL, paths[i], "proof", "kernel document");
    if (!strcmp(paths[i], "test/safety/type-field.lang"))
      verify(strstr(out, "\"first\":{\"type\":\"Nat\"}") && strstr(out, "\"first\":{\"type\":\"Type 0\"}"),
             paths[i], "type field", "quoted normal forms");
    strcpy(buf, out);
    verify(run(write) == 0 && !err[0] && !out[0], paths[i], "-o", "empty stdout");
    read_all(fopen(dst, "rb"), out);
    verify(!strcmp(buf, out), paths[i], "-o", "identical document");
    need(!unlink(dst), "remove output");
  }
  if (baseline) return;
  value(p, "image", NULL, NULL, NULL, "point (fiber 18 2) 1\n");
  value(p, "p", NULL, NULL, NULL, "ua (iso (fiber 17 2) (fiber 18 2) 1 0)\n");
  value(p, "constant", NULL, NULL, NULL, "point (fiber 18 2) 1\n");
  value(p, "local", NULL, NULL, NULL, "squash (fiber 18 2)\n");
  value("test/kernel/substitution.lang", "erased", NULL, NULL, NULL,
        "line [point (fiber 3 2) 1, point (fiber 4 2) 0]\n");
  value("probe/indexed.lang", "selectedLot", NULL, NULL, NULL, "makeLot 3 250\n");
  value(q, "edge", NULL, NULL, NULL, MAX_N "\n");
  value(q, "zero", NULL, NULL, NULL, "0\n");
  value(q, "end", NULL, NULL, NULL, MAX_N "\n");
  value(q, "okAdd", MAX_N, NULL, NULL, MAX_N "\n");
  value(q, "okMul", MAX_N, NULL, NULL, MAX_N "\n");
  value(q, "capped", "0", NULL, NULL, "1\n");
  value(q, "capped", MAX_N, NULL, NULL, MAX_N "\n");
  value(f, "squared", "0", NULL, NULL, "9\n");
  value(f, "squared", "1", NULL, NULL, "49\n");
  value(f, "exact", "1", NULL, NULL, MAX_N "\n");
  value(f, "exact", "0", NULL, NULL, "0\n");
  value(f, "small", "4", NULL, NULL, "0\n");
  value(f, "small", "3", NULL, NULL, "1\n");
  value(f, "subtract", "3", "5", NULL, "0\n");
  value(f, "yes", MAX_N, NULL, NULL, "1\n");
  value(f, "choose", "1", "3", MAX_N, "3\n");
  value(f, "choose", "0", "3", MAX_N, MAX_N "\n");
  value(f, "loopZero", NULL, NULL, NULL, MAX_N "\n");
}

/* The JSON byte cap applies to the whole document, including its terminator. */
static void limits(void) {
  FILE *f = fopen(src, "w");
  int i;
  need(f != NULL, "output-size fixture");
  fprintf(f, "def list : List Nat := fold (fun (xs : List Nat) => cons " MAX_N " xs) nil 128\n");
  for (i = 0; i < 120; i++)
    fprintf(f, "def line%d : List Nat := list\n", i);
  need(!fclose(f), "fixture close");
  refused(src, "JSON_SIZE");
  f = fopen(src, "w");
  need(f != NULL, "depth fixture");
  fprintf(f, "def fn0 : Nat -> Nat := fun n => n\n");
  for (i = 1; i <= 600; i++)
    fprintf(f, "def fn%d : Nat -> Nat := fun n => fn%d n\n", i, i - 1);
  fprintf(f, "def bad : Nat := fn600 1\n");
  need(!fclose(f), "depth fixture close");
  refused(src, "EVAL_DEPTH");
  f = fopen(src, "w");
  need(f != NULL, "declaration fixture");
  for (i = 0; i < 4097; i++) fprintf(f, "def n%d : Nat := 1\n", i);
  need(!fclose(f), "declaration fixture close");
  refused(src, "DECL_LIMIT");
  need(!unlink(src), "fixture removal");
}

static void golden(const char *name) {
  char file[256], path[256];
  char *check[] = {CLI, "check", file, NULL};
  char *build[] = {CLI, "build", file, NULL};
  char *suffix;
  need(strlen(name) < 128, "example name");
  snprintf(file, sizeof file, "examples/%s", name);
  snprintf(path, sizeof path, "test/json/%s", name);
  suffix = strrchr(path, '.');
  if (!suffix || strcmp(suffix, ".lang")) return;
  strcpy(suffix, ".json");
  if (!strcmp(name, "entries.lang")) return;
  verify(run(check) == 0 && !strcmp(out, "ok\n") && !*err, file, "check", "ok");
  read_all(fopen(path, "rb"), buf);
  verify(run(build) == 0 && !*err && !strcmp(out, buf), file, "build", path);
  examples++;
}

static void invalid(char *name, char *a, char *b, char *c, int status, char *code) {
  char *args[] = {CLI, "eval", "examples/bounded.lang", name, a, b, c, NULL};
  char prefix[128];
  snprintf(prefix, sizeof prefix, "langc: %s: %s: ", code, name);
  verify(run(args) == status && !*out && !strncmp(err, prefix, strlen(prefix)), args[2], name, prefix);
}

static void kit(void) {
  DIR *dir = opendir("examples");
  struct dirent *d;
  char *scalars[] = {CLI, "build", "test/safety/scalars.lang", NULL};
  char *private_call[] = {CLI, "eval", "examples/inventory.lang", "lineTotal", NULL};
  need(dir != NULL, "examples");
  while ((d = readdir(dir)) != NULL)
    golden(d->d_name);
  need(!closedir(dir) && examples >= 10, "kit examples");
  read_all(fopen("test/json/entries.json", "rb"), buf);
  verify(run(scalars) == 0 && !*err && !strcmp(out, buf), scalars[2], "build", "original function-only JSON");
  value(scalars[2], "addPrice", MAX_N, NULL, NULL, MAX_N "\n");
  value(scalars[2], "scale", MAX_N, "0", NULL, "0\n");
  value(scalars[2], "scale", MAX_N, "1", NULL, MAX_N "\n");
  value(scalars[2], "square", "1", NULL, NULL, "49\n");
  verify(run(private_call) == 1 && !*out && strstr(err, "EVAL_ENTRY") != NULL,
         "examples/inventory.lang", "domain evaluation", "private helper");
  entry_call("addPrice", MAX_N, "1");
  entry_call("addPrice", MAX_N, "0");
  entry_call("addPrice", "2", "3");
  entry_call("scale", "4294967296", "4294967296");
  entry_call("square", "7", NULL);
  entry_call("discount", "3", "5");
  entry_call("addPrice", "1", NULL);
  entry_call("addPrice", "x", "1");
  entry_call("addPrice", "18446744073709551616", "1");
  invalid("discount", "1", NULL, NULL, 2, "EVAL_ARGS");
  invalid("discount", "x", "1", NULL, 2, "EVAL_ARGS");
  invalid("discount", "", "0", NULL, 2, "EVAL_ARGS");
  invalid("discount", "-1", "0", NULL, 2, "EVAL_ARGS");
  invalid("discount", " 2", "0", NULL, 2, "EVAL_ARGS");
  invalid("discount", "000000000000000000001", "0", NULL, 2, "EVAL_ARGS");
  invalid("discount", "18446744073709551616", "1", NULL, 2, "EVAL_ARGS");
  invalid("pick", "2", "4", "9", 2, "EVAL_ARGS");
  invalid("nope", NULL, NULL, NULL, 1, "EVAL_ENTRY");
}

int main(int argc, char **argv) {
  baseline = argc == 2 && !strcmp(argv[1], "--baseline");
  need(argc == 1 || baseline, "usage");
  need(mkdtemp(tmp) != NULL, "test directory");
  snprintf(dst, sizeof dst, "%s/out.json", tmp);
  snprintf(src, sizeof src, "%s/output.lang", tmp);
  suite("test/safety");
  suite("test/emit");
  suite("test/kernel");
  refused("examples/entries.lang", "EVAL_OVERFLOW");
  limits();
  positives();
  if (!baseline)
    kit();
  need(!rmdir(tmp), "test directory removal");
  printf("S2 %u commands, %u refusal fixtures, %u golden examples, %u failures\n",
         cases, refusals, examples, failures);
  return failures != 0;
}

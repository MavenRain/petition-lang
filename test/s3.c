/* Public commands and laws over content keys and dependency queries. */
#define _DARWIN_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

extern char **environ;
static char dir[] = "build/s3-XXXXXX", db[128], moved[128];
static char out[65536], err[65536];
static unsigned commands, refused;
typedef struct { char hex[65]; } Key;
typedef struct { const char *name, *rest; } Row;

static void require(int ok, const char *law) {
  if (!ok) {
    fprintf(stderr, "S3 failure at %s, command %u\nout %.500s\nerr %.500s\n",
            law, commands, out, err);
    exit(1);
  }
}

static void collect(FILE *f, char *s) {
  size_t n;
  require(!fseek(f, 0, SEEK_SET), "seek capture");
  n = fread(s, 1, sizeof out, f);
  require(n < sizeof out && !ferror(f) && !fclose(f), "read capture");
  s[n] = 0;
  require(strlen(s) == n, "no embedded zero on CLI");
}

static int command(char **args) {
  FILE *o = tmpfile(), *e = tmpfile();
  posix_spawn_file_actions_t acts;
  pid_t child;
  int status;
  commands++;
  require(o && e && !posix_spawn_file_actions_init(&acts), "capture");
  require(!posix_spawn_file_actions_adddup2(&acts, fileno(o), 1) &&
          !posix_spawn_file_actions_adddup2(&acts, fileno(e), 2), "streams");
  require(!posix_spawn(&child, args[0], &acts, NULL, args, environ), "launch");
  posix_spawn_file_actions_destroy(&acts);
  require(waitpid(child, &status, 0) == child && WIFEXITED(status), "no signal");
  collect(o, out);
  collect(e, err);
  return WEXITSTATUS(status);
}

#define CLI "build/langc"
#define DB(...) command((char *[]){CLI, "--db", db, __VA_ARGS__, NULL})
#define INPUT(s) "test/store/" s ".lang"
#define OK(...) require(DB(__VA_ARGS__) == 0 && !err[0], #__VA_ARGS__)

static Key lookup(char *name) {
  char owner[64];
  Key k;
  OK("query", "name", name);
  require(sscanf(out, "%63s %64[0-9a-f]", owner, k.hex) == 2 &&
          !strcmp(owner, name) && strlen(k.hex) == 64, "name and SHA-256");
  return k;
}

static int same(Key a, Key b) {
  return !strcmp(a.hex, b.hex);
}

/* Give the hint that the store prints for a code. */
static const char *advice(const char *code) {
  static const char *const known[][2] = {
    {"TYPE_MISMATCH", "check the declared type and its resolved indices"},
    {"REFUSE_REC", "refer to an earlier slot"},
    {"EVAL_OVERFLOW", "bound each intermediate over the complete input type"},
    {"TYPE_REFL", "check the exact family, proof and endpoints"},
    {"K_ENDPOINT", "check the exact family, proof and endpoints"},
    {"K_SCOPE", "check the exact family, proof and endpoints"},
    {"STORE_PROOF", "check the exact family, proof and endpoints"},
    {"STORE_TEST", "satisfy the test on the proposed input"},
    {"STORE_CONTRACT", "keep the subject and satisfy the contract"},
    {"STORE_NAME", "use a unique nonreserved name of at most 63 bytes"},
    {"STORE_TARGET", "certify this exact issue table before a target request"}
  };
  size_t i;
  for (i = 0; i < sizeof known / sizeof known[0]; i++)
    if (!strcmp(code, known[i][0])) return known[i][1];
  require(0, "known code");
  return "";
}

/* Compare the code, name, span, source, path and hint exactly. The text
   must be one line. A null span leaves the position and the source open. */
static void reject(int status, const char *code, const char *name, const char *span,
                   const char *source, const char *path) {
  char head[160], tail[400];
  int l, c, end_l, end_c;
  size_t n = strlen(err);
  size_t h = (size_t)snprintf(head, sizeof head, "langc: %s: %s: %s%s", code, name,
                              span ? span : "", span ? ": " : "");
  size_t t = (size_t)snprintf(tail, sizeof tail, "%s%s %s hint=%s\n",
                              source ? " source=" : "", source ? source : "", path,
                              advice(code));
  require(status == 1 && !*out && h < sizeof head && t < sizeof tail && h + t <= n &&
          !strncmp(err, head, h) && !strcmp(err + n - t, tail) &&
          strchr(err, '\n') == err + n - 1, code);
  if (span)
    require(source || !strstr(err, " source="), code);
  else
    require(sscanf(err + h, "%d:%d-%d:%d", &l, &c, &end_l, &end_c) == 4 &&
            l > 0 && c > 0 && end_l == l && end_c > c, code);
  printf("refused %s", err);
  refused++;
}

/* Require exactly these rows in this order. A key can change. */
static void rows(const Row *want, size_t count, const char *law) {
  const char *p = out;
  size_t i, n;
  for (i = 0; i < count; i++) {
    n = strlen(want[i].name);
    require(!strncmp(p, want[i].name, n) && p[n] == ' ' &&
            strspn(p + n + 1, "0123456789abcdef") == 64, law);
    p += n + 65;
    n = strlen(want[i].rest);
    require(!strncmp(p, want[i].rest, n) && p[n] == '\n', law);
    p += n + 1;
  }
  require(!*p, law);
}

#define ROWS(want, law) rows(want, sizeof want / sizeof want[0], law)

static void rollback(void) {
  /* Each span covers one token. The end column is exclusive. A failed
     caller gives its own source. A role refusal gives the def token. */
  static const struct { char *input, *code, *name, *span, *source, *path; } bad[] = {
    {INPUT("bad-type"), "TYPE_MISMATCH", "units", "1:20-1:27", INPUT("bad-type"), "path=units"},
    {INPUT("forward"), "REFUSE_REC", "units", "1:20-1:28", INPUT("forward"), "path=units"},
    {INPUT("conversion"), "TYPE_MISMATCH", "shipment", "11:25-11:32", INPUT("kit"),
     "path=bound -> Index -> shipment"},
    {INPUT("unsafe"), "EVAL_OVERFLOW", "scaleBy", "13:38-13:44", INPUT("kit"),
     "path=factor -> scaleBy"},
    {INPUT("proof"), "TYPE_REFL", "proof", "8:34-8:38", INPUT("kit"),
     "path=fixed -> indirect -> proof"},
    {INPUT("kernel-fail"), "K_ENDPOINT", "transportLaw", "8:54-8:58", INPUT("kernel"),
     "path=swap -> along -> moved -> transportLaw"},
    {INPUT("test"), "STORE_TEST", "within", "3:1-3:4", INPUT("kit"),
     "path=units -> subtotal -> within"},
    {INPUT("contract"), "STORE_CONTRACT", "minimum", "4:1-4:4", INPUT("kit"),
     "path=units -> minimum"},
    {INPUT("detach"), "STORE_CONTRACT", "minimum", "1:1-1:4", INPUT("detach"), "path=minimum"},
    {INPUT("bad-role"), "STORE_PROOF", "proof", "1:1-1:4", INPUT("bad-role"), "path=proof"}
  };
  /* The slot distinct has the key of subtotal. It does not call units. */
  static const Row direct[] = {
    {"arithmetic", " kit proof"}, {"eitherSide", " kit definition"},
    {"minimum", " kit contract units"}, {"subtotal", " kit definition"}
  };
  Key before = lookup("units"), caller = lookup("subtotal");
  Key proof = lookup("proof"), ty = lookup("shipment"), law = lookup("transportLaw");
  char callers[2048];
  size_t i;
  OK("query", "callers", "units");
  require(strlen(out) < sizeof callers, "query size");
  ROWS(direct, "direct callers once in name order");
  strcpy(callers, out);
  for (i = 0; i < sizeof bad / sizeof bad[0]; i++) {
    reject(DB("update", bad[i].input), bad[i].code, bad[i].name, bad[i].span,
           bad[i].source, bad[i].path);
    require(same(before, lookup("units")) && same(caller, lookup("subtotal")) &&
            same(proof, lookup("proof")) && same(ty, lookup("shipment")) &&
            same(law, lookup("transportLaw")), "prior bindings after failure");
    OK("query", "callers", "units");
    require(!strcmp(out, callers), "prior caller query after failure");
    OK("query", "hash", before.hex);
    require(strstr(out, "units ") && strstr(out, "alias "), "prior hash after failure");
    OK("verify");
  }
}

static void identity(void) {
  static const Row renamed[] = {
    {"arithmetic", " kit proof"}, {"eitherSide", " kit definition"},
    {"minimum", " kit contract quantity"}, {"subtotal", " kit definition"}
  };
  Key old = lookup("units"), caller = lookup("subtotal"), ty = lookup("preserve");
  Key transport = lookup("liftLaw"), next;
  char links[2048];
  require(same(old, lookup("alias")) && same(caller, lookup("distinct")),
          "equal content independent of name and slot");
  require(!same(lookup("firstOf"), lookup("lastOf")), "de Bruijn indices differ");
  OK("update", INPUT("alpha"));
  require(same(ty, lookup("preserve")), "alpha conversion in Pi and lambda");
  OK("update", INPUT("kernel-alpha"));
  require(same(transport, lookup("liftLaw")), "alpha conversion in PathP");
  OK("update", INPUT("success"));
  printf("kit edit %s", out);
  require(strstr(out, "affected=6 ") && strstr(out, "types_reused=19 ") &&
          strstr(out, "bodies_checked=6 ") && strstr(out, "tests=1 ") &&
          strstr(out, "contracts=1 ") && strstr(out, "proofs=1 "), "edit counts");
  next = lookup("units");
  require(!same(next, old) && !same(caller, lookup("subtotal")) &&
          same(old, lookup("alias")) && same(caller, lookup("distinct")),
          "change one of two equal slots");
  caller = lookup("subtotal");
  /* This refusal gives a stored position and no source. Do not pin them. */
  reject(DB("rename", "units", "alias"), "STORE_NAME", "units", NULL, NULL, "path=units");
  reject(DB("rename", "units", "refl"), "STORE_NAME", "units", NULL, NULL, "path=units");
  reject(DB("rename", "units", "x.y"), "STORE_NAME", "units", NULL, NULL, "path=units");
  OK("rename", "units", "quantity");
  require(same(next, lookup("quantity")) && same(caller, lookup("subtotal")),
          "rename holds key and caller");
  /* An absent name has no slot and no source. The span is the default. */
  reject(DB("query", "name", "units"), "STORE_NAME", "units", "1:1-1:2", NULL, "path=units");
  OK("query", "hash", next.hex);
  require(strstr(out, "quantity ") && !strstr(out, "units "), "hash after rename");
  OK("update", INPUT("renamed"));
  require(!strcmp(out, "ok affected=6 types_reused=19 bodies_checked=6 tests=1 "
                       "contracts=1 proofs=1 slots=29\n"), "edit counts after rename");
  require(!same(caller, lookup("subtotal")), "stored call survives rename");
  next = lookup("quantity");
  OK("query", "callers", "quantity");
  require(strlen(out) < sizeof links, "query size");
  ROWS(renamed, "renamed links and contract subject");
  strcpy(links, out);
  /* A rename cannot remove an obligation. */
  reject(DB("update", INPUT("renamed-contract")), "STORE_CONTRACT", "minimum", "4:1-4:4",
         INPUT("kit"), "path=quantity -> minimum");
  require(same(next, lookup("quantity")), "prior binding after refused edit");
  OK("query", "callers", "quantity");
  require(!strcmp(out, links), "prior callers after refused edit");
  OK("verify");
  reject(DB("target", "quantity"), "STORE_TARGET", "quantity", "1:1-1:4", INPUT("renamed"),
         "path=quantity");
  /* A binder can have the new spelling. It must stay local on replay. */
  OK("rename", "Left", "s");
  OK("verify");
  require(same(transport, lookup("liftLaw")), "no capture by rename");
  /* This input passed before the rename. Its binder s now hides s. */
  reject(DB("update", INPUT("kernel-alpha")), "K_SCOPE", "liftLaw", "1:26-1:27",
         INPUT("kernel-alpha"), "path=liftLaw");
  require(same(transport, lookup("liftLaw")), "no capture by new input");
  OK("verify");
}

static void reopen(void) {
  Key qty = lookup("quantity"), law = lookup("along"), caller = lookup("subtotal");
  char side[160], previous[2048];
  const char *suffix[] = {"-journal", "-wal", "-shm"};
  size_t i;
  OK("verify");
  OK("query", "callers", "quantity");
  require(strlen(out) < sizeof previous, "query size");
  strcpy(previous, out);
  for (i = 0; i < sizeof suffix / sizeof suffix[0]; i++) {
    snprintf(side, sizeof side, "%s%s", db, suffix[i]);
    require(access(side, F_OK) != 0 && errno == ENOENT, "clean close");
  }
  require(!rename(db, moved), "move closed main file");
  strcpy(db, moved);
  OK("verify");
  require(same(qty, lookup("quantity")) && same(law, lookup("along")) &&
          same(caller, lookup("subtotal")), "reopened hashes");
  OK("query", "callers", "quantity");
  require(!strcmp(out, previous), "reopened caller edges");
  OK("query", "hash", law.hex);
  require(strstr(out, "along ") != NULL, "reopened hash query");
}

int main(void) {
  require(mkdtemp(dir) != NULL, "private directory");
  snprintf(db, sizeof db, "%s/store.db", dir);
  snprintf(moved, sizeof moved, "%s/closed.db", dir);
  require(!command((char *[]){CLI, "check", INPUT("kit"), NULL}) &&
          !strcmp(out, "ok\n"), "kit law");
  require(!command((char *[]){CLI, "check", INPUT("kernel"), NULL}) &&
          !strcmp(out, "ok\n"), "kernel laws");
  require(DB("add", "examples/entries.lang") == 1 && !*out &&
          strstr(err, "EVAL_OVERFLOW"), "no unsafe import");
  require(DB("add", "test/emit/trap.lang") == 1 && !*out &&
          strstr(err, "EVAL_OVERFLOW"), "no trapped document");
  OK("add", INPUT("kit"), "test", "within", "contract", "minimum", "units");
  OK("add", INPUT("kernel"));
  OK("verify");
  rollback();
  identity();
  reopen();
  require(!unlink(db) && !rmdir(dir), "no side files");
  printf("S3 CLI %u commands, %u diagnostic checks, closed reopen ok\n", commands, refused);
  return 0;
}

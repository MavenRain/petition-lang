/* Check the real CLI. SQLite reads the JSON independently. */
#define _DARWIN_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#include <spawn.h>
#include <sqlite3.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

extern char **environ;
#define CLI "build/langc"
#define MIB (1024u * 1024u)
#define LENGTH(a) (sizeof(a) / sizeof((a)[0]))
#define RUN(want, ...) run(want, (char *[]){CLI, __VA_ARGS__, NULL}, NULL, 0)
#define REQUIRE(x) require_at(!!(x), #x, __LINE__)

static char tmp[] = "build/tools-XXXXXX", input[96], formatted[96];
static char output[8*MIB], errors[8192], source[MIB+2], saved[2*MIB];
static size_t used;
static sqlite3 *reader;
static unsigned calls, checks, rounds, reports, frames;
static const char *task = "setup";

static void require_at(int ok, const char *test, int line) {
  checks++;
  if (ok) return;
  fprintf(stderr,"tools: %s at %d failed %s\nout %.280s\nerr %.280s\n",
          task,line,test,output,errors);
  exit(1);
}

static size_t read_all(FILE *f, char *dst, size_t cap) {
  size_t n;
  REQUIRE(f && !fseek(f,0,SEEK_SET));
  n = fread(dst,1,cap,f);
  REQUIRE(n < cap && !ferror(f) && !fclose(f));
  dst[n] = 0;
  return n;
}

static void write_file(const char *p, const char *bytes, size_t n) {
  FILE *f = fopen(p,"wb");
  REQUIRE(f && fwrite(bytes,1,n,f) == n && !fclose(f));
}

static void run(int want, char *const args[], const char *data, size_t n) {
  FILE *in = tmpfile(), *out = tmpfile(), *err = tmpfile();
  posix_spawn_file_actions_t act;
  int status;
  pid_t child;
  REQUIRE(in && out && err && !posix_spawn_file_actions_init(&act));
  if (n) REQUIRE(fwrite(data,1,n,in) == n);
  REQUIRE(!fseek(in,0,SEEK_SET));
  REQUIRE(!posix_spawn_file_actions_adddup2(&act,fileno(in),0));
  REQUIRE(!posix_spawn_file_actions_adddup2(&act,fileno(out),1));
  REQUIRE(!posix_spawn_file_actions_adddup2(&act,fileno(err),2));
  REQUIRE(!posix_spawn(&child,args[0],&act,NULL,args,environ));
  posix_spawn_file_actions_destroy(&act);
  REQUIRE(waitpid(child,&status,0) == child && WIFEXITED(status));
  REQUIRE(!fclose(in));
  used = read_all(out,output,sizeof output);
  read_all(err,errors,sizeof errors);
  calls++;
  REQUIRE(WEXITSTATUS(status) == want);
  REQUIRE(!strstr(errors,"Sanitizer") && !strstr(errors,"runtime error:"));
}

static void sql(const char *doc, const char *condition) {
  sqlite3_stmt *stmt = NULL;
  char query[2048];
  int n = snprintf(query,sizeof query,"SELECT json_valid(?1) AND (%s)",condition);
  REQUIRE(n > 0 && (size_t)n < sizeof query);
  REQUIRE(sqlite3_prepare_v2(reader,query,-1,&stmt,NULL) == SQLITE_OK);
  REQUIRE(sqlite3_bind_text(stmt,1,doc,-1,SQLITE_STATIC) == SQLITE_OK);
  if (sqlite3_step(stmt) != SQLITE_ROW || sqlite3_column_int(stmt,0) != 1)
    require_at(0,condition,__LINE__);
  REQUIRE(sqlite3_finalize(stmt) == SQLITE_OK);
}

static void json_check(char *path, int rc, const char *profile, unsigned parsed,
                       unsigned typed, unsigned laws, const char *code) {
  char cond[1024];
  task = path;
  RUN(rc,"check","--json",path);
  REQUIRE(used && strlen(output) == used && strchr(output,'\n') == output+used-1);
  snprintf(cond,sizeof cond,
    "json_extract(?1,'$.schema') = 'petition-check-v1' AND "
    "json_type(?1,'$.ok') = '%s' AND json_extract(?1,'$.profile') IS %s AND "
    "json_extract(?1,'$.counts.parsed') = %u AND "
    "json_extract(?1,'$.counts.typed') = %u AND "
    "json_extract(?1,'$.counts.laws_discharged') = %u AND "
    "json_type(?1,'$.diagnostics') = 'array' AND json_array_length(?1,'$.diagnostics') = %d",
    rc ? "false" : "true",profile,parsed,typed,laws,!!rc);
  sql(output,cond);
  if (rc) {
    snprintf(cond,sizeof cond,
      "json_extract(?1,'$.diagnostics[0].code') = '%s' AND "
      "length(json_extract(?1,'$.diagnostics[0].message')) > 0 AND "
      "length(json_extract(?1,'$.diagnostics[0].hint')) > 10 AND "
      "json_type(?1,'$.diagnostics[0].line') = 'integer' AND "
      "json_type(?1,'$.diagnostics[0].col') = 'integer'",code);
    sql(output,cond);
    REQUIRE(strstr(errors,code));
  } else REQUIRE(!errors[0]);
  reports++;
}

#define KIT "'kit'"
#define KERNEL "'kernel'"
#define NONE "NULL"

static void roundtrip(char *path, const char *profile, unsigned defs, unsigned laws,
                      char *name, const char *value) {
  size_t n, report_size, doc_size;
  task = path;
  RUN(0,"check",path);
  REQUIRE(used == 3 && !memcmp(output,"ok\n",3) && !errors[0]);
  json_check(path,0,profile,defs,defs,laws,NULL);
  REQUIRE(used < sizeof saved);
  report_size = used;
  memcpy(saved,output,used);
  RUN(0,"fmt",path);
  REQUIRE(used <= MIB && !errors[0]);
  n = used;
  memcpy(source,output,n);
  write_file(formatted,source,n);
  RUN(0,"fmt",formatted);
  REQUIRE(used == n && !memcmp(output,source,n) && !errors[0]);
  RUN(0,"fmt","--check",formatted);
  REQUIRE(!used && !errors[0]);
  json_check(formatted,0,profile,defs,defs,laws,NULL);
  REQUIRE(used == report_size && !memcmp(output,saved,used));
  task = path;
  RUN(0,"build",path);
  REQUIRE(used > 0 && used < sizeof saved && !errors[0]);
  doc_size = used;
  memcpy(saved,output,used);
  RUN(0,"build",formatted);
  REQUIRE(used == doc_size && !memcmp(output,saved,used) && !errors[0]);
  if (name) {
    RUN(0,"eval",path,name);
    REQUIRE(used && !strcmp(output,value) && !errors[0]);
    RUN(0,"eval",formatted,name);
    REQUIRE(used && !strcmp(output,value) && !errors[0]);
  }
  rounds++;
}

static void canonical(const char *before, const char *after) {
  size_t n = strlen(after);
  task = "canonical forms";
  write_file(input,before,strlen(before));
  RUN(1,"fmt","--check",input);
  REQUIRE(!used && strstr(errors,"FMT_DIFF"));
  RUN(0,"fmt",input);
  REQUIRE(used == n && !memcmp(output,after,n) && !errors[0]);
  write_file(formatted,output,used);
  RUN(0,"fmt","--check",formatted);
  REQUIRE(!used && !errors[0]);
}

static void graded(void) {
  char *price = "examples/skill/discount.lang";
  char *red = "examples/skill/red_stock.lang";
  char *link = "examples/skill/issue_link.lang";
  char *paths[] = {price,red,link,"test/tools/indexed.lang","test/tools/kit.lang"};
  size_t i;
  for (i = 0; i < LENGTH(paths); i++) {
    task = paths[i];
    RUN(0,"fmt","--check",paths[i]);
    REQUIRE(!used && !errors[0]);
  }
  roundtrip(price,KIT,1,0,NULL,NULL);
  RUN(0,"eval",price,"discount","70","12");
  REQUIRE(!strcmp(output,"58\n") && !errors[0]);
  RUN(0,"eval",price,"discount","12","70");
  REQUIRE(!strcmp(output,"0\n") && !errors[0]);
  RUN(0,"eval",price,"discount","18446744073709551615","18446744073709551614");
  REQUIRE(!strcmp(output,"1\n") && !errors[0]);
  roundtrip(red,KIT,1,0,"red_stock","40\n");
  roundtrip(link,KERNEL,2,0,"issue_link","https://github.com/acme/shop/issues\n");
}

static void examples(void) {
  graded();
  roundtrip("test/tools/indexed.lang",KERNEL,5,3,NULL,NULL);
  roundtrip("examples/cells.lang",KERNEL,35,14,NULL,NULL);
  roundtrip("test/finite/monad.lang",KERNEL,19,12,NULL,NULL);
  roundtrip("test/stark/laws.lang",KERNEL,8,2,NULL,NULL);
  roundtrip("test/stark/transport.lang",KERNEL,11,5,NULL,NULL);
  roundtrip("test/gguf/transport.lang",KERNEL,16,8,NULL,NULL);
  roundtrip("examples/functions.lang",KIT,7,0,NULL,NULL);
  roundtrip("examples/sigma.lang",KIT,5,1,NULL,NULL);
  roundtrip("test/tools/kit.lang",KIT,4,2,NULL,NULL);
  roundtrip("examples/inventory.lang",KIT,9,0,"stockTotal","70\n");
  roundtrip("examples/laws.lang",KIT,17,14,NULL,NULL);
  roundtrip("examples/links.lang",KERNEL,16,4,NULL,NULL);
  roundtrip("examples/lookup.lang",KERNEL,13,4,"binaryOutput","output 00ff stop\n");
  roundtrip("test/links/laws.lang",KERNEL,8,8,NULL,NULL);
  roundtrip("test/lookup/laws.lang",KERNEL,14,5,NULL,NULL);
  roundtrip("test/kernel/computation.lang",KERNEL,34,22,"image","point (fiber 18 2) 1\n");
  roundtrip("test/kernel/execution.lang",KERNEL,4,4,NULL,NULL);
  roundtrip("examples/bounded.lang",KIT,6,0,"square","49\n");
  canonical("\tdef  f' : (a b:Nat)-> Nat:=fun (a b:Nat)=> (natSub a) (b)\r\n"
            "def   price' :Nat:= f' 0009 02",
            "def f' : (a : Nat) -> (b : Nat) -> Nat := fun (a : Nat) (b : Nat) => natSub a b\n"
            "def price' : Nat := f' 9 2\n");
  canonical("def pack' : Sigma (x : Nat) (Eq Nat x 005) := (pack 5 refl)",
            "def pack' : (x : Nat) * Eq Nat x 5 := pack 5 refl\n");
  canonical("def pack' : (x:Nat)*Eq Nat x 5:=pack 05 refl",
            "def pack' : (x : Nat) * Eq Nat x 5 := pack 5 refl\n");
  canonical("def p' : (Nat -> Nat) -> Nat :=fun h=>h ((fun (v:Nat)=>v) 7)",
            "def p' : (Nat -> Nat) -> Nat := fun h => h ((fun (v : Nat) => v) 7)\n");
  canonical("  -- keep this\r\n def  repo' : Codebase := (codebase \"https://github.com/Acme/x--y\") -- tail",
            "-- keep this\ndef repo' : Codebase := codebase \"https://github.com/Acme/x--y\"\n-- tail\n");
  canonical("def id' : (A:Type 00) -> A -> A:= fun A=> fun x=>x",
            "def id' : (A : Type 0) -> A -> A := fun A x => x\n");
}

static void refused(char *path, const char *profile, unsigned parsed, unsigned typed,
                    unsigned laws, const char *code) {
  char diag[8192];
  task = path;
  RUN(1,"check",path);
  REQUIRE(!used && strstr(errors,code));
  strcpy(diag,errors);
  RUN(1,"fmt",path);
  REQUIRE(!used && !strcmp(errors,diag));
  RUN(1,"fmt","--check",path);
  REQUIRE(!used && !strcmp(errors,diag));
  json_check(path,1,profile,parsed,typed,laws,code);
  REQUIRE(!strcmp(errors,diag));
  sql(output,"json_extract(?1,'$.diagnostics[0].line') > 0 AND "
             "json_extract(?1,'$.diagnostics[0].col') > 0");
}

static void faults(void) {
  static const char syntax[] = "def kept : Nat := 3\ndef incomplete : Nat :=\n";
  static const char lexical[] = "def kept : Nat := 3\ndef broken : Nat := @\n";
  static const char quoted[] = "def host : Codebase := codebase \"unterminated";
  static const char duplicate[] = "def known : Nat := 0\ndef known : Nat := 1";
  static const char bytes[] = "def seen:Parsed Codebase:=parseCodebase \"--\x00\n\xff\"";
  static const char expected[] = "def seen : Parsed Codebase := parseCodebase \"--\x00\n\xff\"\n";
  refused("test/tools/refuse.lang",KERNEL,5,3,1,"K_ENDPOINT");
  sql(output,"json_extract(?1,'$.diagnostics[0].def') = 'wrong' AND "
             "json_extract(?1,'$.diagnostics[0].line') = 4 AND "
             "json_extract(?1,'$.diagnostics[0].hint') LIKE '%endpoint%'");
  refused("test/kernel/index.lang",KERNEL,6,5,1,"K_TYPE");
  refused("examples/entries.lang",KIT,6,6,0,"EVAL_OVERFLOW");
  write_file(input,syntax,sizeof syntax-1);
  refused(input,NONE,1,0,0,"PARSE_EXPECT");
  write_file(input,lexical,sizeof lexical-1);
  refused(input,NONE,0,0,0,"LEX_CHAR");
  sql(output,"json_extract(?1,'$.diagnostics[0].line') = 2");
  write_file(input,quoted,sizeof quoted-1);
  refused(input,NONE,0,0,0,"LEX_QUOTE");
  write_file(input,duplicate,sizeof duplicate-1);
  refused(input,KIT,2,1,0,"REFUSE_NAME");
  write_file(input,bytes,sizeof bytes-1);
  RUN(0,"fmt",input);
  REQUIRE(used == sizeof expected-1 && !memcmp(output,expected,used));
  write_file(formatted,output,used);
  RUN(0,"fmt","--check",formatted);
  REQUIRE(!used && !errors[0]);
  memset(source,' ',MIB+1);
  write_file(input,source,MIB+1);
  json_check(input,2,NONE,0,0,0,"IO_SIZE");
  RUN(2,"fmt",input);
  REQUIRE(!used && strstr(errors,"IO_SIZE"));
  json_check("build/missing-\"\\\n.lang",2,NONE,0,0,0,"IO");
  RUN(2,"check","--json",input,"extra");
  REQUIRE(!used && strstr(errors,"USAGE"));
}

static void boundaries(void) {
  static const char aliases[] =
    "def witnessType : Type 0 := Eq Nat 7 7\n"
    "def witnessProof : witnessType := refl\n"
    "def boxed : Prod witnessType witnessType := pair refl refl\n"
    "def trivial : (p : witnessType) -> witnessType := fun p => p\n";
  static const char partial[] =
    "def proved : Eq Nat 1 1 := refl\n"
    "def big : Nat -> Nat := fun n => natAdd n 1\n"
    "def pending : Eq Nat 2 2 := refl\n";
  static const char no_body[] = "def val1 : Nat := 5\naxiom skipped : Nat\ndef val2 : Nat := 6\n";
  static const char short_text[] = "def z:Nat:=1\n--";
  static const char no_newline[] = "def z : Nat := 1\n--";
  task = "partial and nested proofs";
  write_file(input,aliases,sizeof aliases-1);
  roundtrip(input,KIT,4,2,NULL,NULL);
  write_file(input,partial,sizeof partial-1);
  refused(input,KIT,3,3,1,"EVAL_OVERFLOW");
  write_file(input,no_body,sizeof no_body-1);
  refused(input,KIT,2,1,0,"REFUSE_AXIOM");
  refused("test/safety/domain.lang",KIT,1,1,0,"EVAL_OVERFLOW");
  sql(output,"json_extract(?1,'$.diagnostics[0].domain.line') = 11 AND "
             "json_extract(?1,'$.diagnostics[0].domain.col') = 24");
  task = "canonical size";
  memset(source,'x',MIB);
  memcpy(source,short_text,sizeof short_text-1);
  write_file(input,source,MIB);
  json_check(input,0,KIT,1,1,0,NULL);
  RUN(1,"fmt",input);
  REQUIRE(!used && strstr(errors,"FMT_SIZE"));
  memcpy(source,no_newline,sizeof no_newline-1);
  write_file(input,source,MIB-1);
  RUN(0,"fmt",input);
  REQUIRE(used == MIB && !memcmp(output,source,MIB-1) && output[MIB-1] == '\n');
  write_file(formatted,output,used);
  RUN(0,"fmt","--check",formatted);
  REQUIRE(!used && !errors[0]);
  write_file(input,"",0);
  json_check(input,0,KIT,0,0,0,NULL);
  RUN(0,"fmt",input);
  REQUIRE(!used && !errors[0]);
  RUN(2,"fmt","--check");
  REQUIRE(!used && strstr(errors,"USAGE"));
  RUN(2,"check","--json");
  REQUIRE(!used && strstr(errors,"USAGE"));
  RUN(2,"mcp","extra");
  REQUIRE(!used && strstr(errors,"usage:"));
}

#include "mcp_cli.h"
#include "service_cli.h"

int main(int argc, char **argv) {
  if (argc != 1) return service_mode(argc,argv);
  REQUIRE(mkdtemp(tmp) != NULL);
  snprintf(input,sizeof input,"%s/before.lang",tmp);
  snprintf(formatted,sizeof formatted,"%s/after.lang",tmp);
  REQUIRE(sqlite3_open(":memory:",&reader) == SQLITE_OK);
  examples();
  faults();
  boundaries();
  protocol();
  REQUIRE(sqlite3_close(reader) == SQLITE_OK);
  REQUIRE(!unlink(input) && !unlink(formatted) && !rmdir(tmp));
  printf("tools: %u CLI runs, %u round trips, %u reports, %u MCP frames, %u checks, 0 failures\n",
         calls,rounds,reports,frames,checks);
  return 0;
}

/* The shared command line for the finite kernel and the JSON kit.
   Exit 0: ok. Exit 1: the program is refused. Exit 2: usage or IO. */
#define _DARWIN_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <string.h>

#include "front/check.h"
#include "front/front.h"
#include "json.h"
#include "kernel/kernel.h"
#ifdef PETITION_STORE
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdlib.h>
#include <unistd.h>
#include "forward.h"
#include "zk.h"
#include "zk4.h"
#include <sys/stat.h>
#include "gguf.h"
#include "store/store.h"
#include "store/target.h"
#include "tools/tools.h"
#endif

#define ARENA_LIMIT_BYTES ((size_t)1 << 30)

typedef enum {
  CMD_CHECK,
  CMD_EVAL,
  CMD_BUILD,
#ifdef PETITION_STORE
  CMD_CHECK_JSON,
  CMD_FMT,
  CMD_FMT_CHECK,
  CMD_WEIGHTS,
  CMD_CERTIFICATE,
  CMD_CHECK_WEIGHTS,
  CMD_TRACE_COMMIT,
  CMD_PROVE_TRACE,
  CMD_VERIFY_TRACE,
  CMD_PROVE_FORWARD,
  CMD_VERIFY_FORWARD,
  CMD_ZK_COMMIT,
  CMD_ZK_OPEN,
  CMD_ZK4,
  CMD_PROVE_ZK,
  CMD_VERIFY_ZK,
  CMD_GGUF,
  CMD_CHECK_GGUF,
#endif
  CMD_TRACE,
  CMD_CHECK_TRACE
} Command;

typedef struct {
  Command command;
  const char *prog_path;
  const char *entry;
  char **args;
  int arg_count;
  const char *out_path; /* NULL: stdout */
#ifdef PETITION_STORE
  enum { PUBLIC_OUTPUT, COMMITTED_OUTPUT, PREDICATE_ONLY } disclosure;
  int ptz3;
  const char *disclosure_arg;
  int target_offset;
#endif
} Options;

static const struct {
  const char *word;
  Command command;
} COMMANDS[] = {
  {"check", CMD_CHECK},
  {"eval", CMD_EVAL},
  {"build", CMD_BUILD},
  {"trace", CMD_TRACE},
  {"check-trace", CMD_CHECK_TRACE},
#ifdef PETITION_STORE
  {"fmt", CMD_FMT},
  {"weights", CMD_WEIGHTS},
  {"certificate", CMD_CERTIFICATE},
  {"check-weights", CMD_CHECK_WEIGHTS},
  {"trace-commit", CMD_TRACE_COMMIT},
  {"prove-trace", CMD_PROVE_TRACE},
  {"verify-trace", CMD_VERIFY_TRACE},
  {"prove-forward", CMD_PROVE_FORWARD},
  {"verify-forward", CMD_VERIFY_FORWARD},
  {"zk-commit", CMD_ZK_COMMIT},
  {"zk-open", CMD_ZK_OPEN},
  {"zk4", CMD_ZK4},
  {"prove-zk", CMD_PROVE_ZK},
  {"verify-zk", CMD_VERIFY_ZK},
  {"gguf", CMD_GGUF},
  {"check-gguf", CMD_CHECK_GGUF},
#endif
};

#ifdef PETITION_STORE
static int parse_live(int argc, char **argv, Options *opt, Diag *diag);
#endif

static int usage(FILE *err) {
  fputs("usage: langc check PROG\n"
        "       langc eval PROG NAME [ARGS...]\n"
        "       langc build PROG [-o OUT]\n"
        "       langc trace PROG TABLE TOKEN [-o OUT]\n"
        "       langc check-trace PROG TABLE TOKEN TRACE\n", err);
#ifdef PETITION_STORE
  fputs("       langc check --json PROG\n"
        "       langc fmt [--check] PROG\n"
        "       langc mcp\n"
        "       langc http --test-provider\n"
        "       langc weights PROG TABLE [-o NEW]\n"
        "       langc certificate PROG TABLE WEIGHTS [-o NEW]\n"
        "       langc check-weights PROG TABLE WEIGHTS CERTIFICATE\n"
        "       langc trace-commit PROG TABLE TOKEN\n"
        "       langc prove-trace PROG TABLE TOKEN PTW PTC [-o NEW]\n"
        "       langc verify-trace PROG TABLE COMMITMENT OUTPUTHEX PTW PTC PROOF\n"
        "       langc prove-forward PROG TABLE TOKEN TARGET [-o NEW]\n"
        "       langc verify-forward PROG TABLE COMMITMENT OUTPUTHEX TARGET PROOF\n"
        "       langc zk-commit PROG TABLE -o NEW_PRIVATE < TOKEN_FILE\n"
        "       langc prove-zk PROG TABLE [--ptz3] [--public | --predicate SPEC] TARGET [-o NEW] < PRIVATE\n"
        "       langc prove-zk PROG TABLE [--ptz3] --committed NEW_OPENING TARGET -o NEW < PRIVATE\n"
        "       langc verify-zk PROG TABLE INPUT [--ptz3] [--public] OUTPUTHEX TARGET PROOF\n"
        "       langc verify-zk PROG TABLE INPUT [--ptz3] --committed OUTPUT_ID TARGET PROOF\n"
        "       langc verify-zk PROG TABLE INPUT [--ptz3] --predicate SPEC TARGET PROOF\n"
        "       langc zk4 PROG TABLE offer -o NEW_OFFER\n"
        "       langc zk4 PROG TABLE commit OFFER -o NEW_INPUT < TOKEN\n"
        "       langc zk4 PROG TABLE result OFFER -o NEW_RESULT < PRIVATE_INPUT\n"
        "       langc zk4 PROG TABLE open OFFER RESULT_ID < PRIVATE_RESULT\n"
        "       langc zk4 PROG TABLE prove OFFER INPUT_ID PRIVATE_INPUT MODE [PRIVATE_RESULT] TARGET\n"
        "       langc zk4 PROG TABLE verify OFFER INPUT_ID MODE TARGET\n"
        "       MODE is --public HEX, --committed RESULT_ID or --predicate SPEC\n"
        "       langc zk-open PROG TABLE OUTPUT_ID < OPENING\n"
        "       TARGET is PTW PTC or --gguf BASE FILE ID TABLE PTW PTC [...]\n"
        "       langc gguf PROG BASE -o NEW ID TABLE PTW PTC [...]\n"
        "       langc check-gguf PROG BASE FILE ID TABLE PTW PTC [...]\n"
        "       langc --db FILE add|update|rename|query|verify|certify|target|certificate [ARGS...]\n"
        "       langc --db FILE bind-gguf|gguf|check-gguf BASE [OUTPUT] ID TABLE [...]\n", err);
#endif
  return 2;
}

static int find_command(const char *word, Command *out) {
  for (size_t i = 0; i < sizeof COMMANDS / sizeof COMMANDS[0]; i++) {
    if (strcmp(COMMANDS[i].word, word) == 0) {
      *out = COMMANDS[i].command;
      return 1;
    }
  }
  return 0;
}

static int parse_build_options(int argc, char **argv, Options *opt, Diag *diag) {
  if (argc == 3) return 1;
  if (argc == 5 && strcmp(argv[3], "-o") == 0) {
    opt->out_path = argv[4];
    return 1;
  }
  return diag_fail(diag, "USAGE", NULL, "build takes PROG and an optional -o OUT");
}

static int parse_options(int argc, char **argv, Options *opt, Diag *diag) {
  memset(opt, 0, sizeof *opt);
  if (argc < 3 || !find_command(argv[1], &opt->command)) {
    diag_fail(diag, "USAGE", NULL, "expected a command and a program path");
    return 0;
  }
  opt->prog_path = argv[2];
#ifdef PETITION_STORE
  if ((opt->command == CMD_CHECK && !strcmp(argv[2],"--json")) ||
      (opt->command == CMD_FMT && !strcmp(argv[2],"--check"))) {
    if (argc != 4) return diag_fail(diag,"USAGE",NULL,"supply one program path");
    opt->command = opt->command == CMD_CHECK ? CMD_CHECK_JSON : CMD_FMT_CHECK;
    opt->prog_path = argv[3];
    return 1;
  }
#endif
  switch (opt->command) {
#ifdef PETITION_STORE
    case CMD_FMT:
    case CMD_FMT_CHECK:
    case CMD_CHECK_JSON:
#endif
    case CMD_CHECK:
      return argc == 3 ? 1 : diag_fail(diag, "USAGE", NULL, "too many arguments");
    case CMD_EVAL:
      if (argc < 4) return diag_fail(diag, "USAGE", NULL, "eval needs a definition name");
      opt->entry = argv[3];
      opt->args = argv + 4;
      opt->arg_count = argc - 4;
      return 1;
    case CMD_BUILD:
      return parse_build_options(argc, argv, opt, diag);
#ifdef PETITION_STORE
    case CMD_TRACE_COMMIT:
    case CMD_PROVE_TRACE:
    case CMD_VERIFY_TRACE: {
      int n = opt->command == CMD_TRACE_COMMIT ? 1 : opt->command == CMD_PROVE_TRACE ? 3 : 5;
      if (opt->command == CMD_PROVE_TRACE && argc == 9 && !strcmp(argv[7],"-o"))
        opt->out_path = argv[8];
      else if (argc != 4+n)
        return diag_fail(diag,"USAGE",NULL,"supply the exact execution arguments");
      opt->entry = argv[3];
      opt->args = argv+4;
      opt->arg_count = n;
      return 1;
    }
    case CMD_GGUF:
    case CMD_CHECK_GGUF:
      opt->args = argv+3;
      opt->arg_count = argc-3;
      return 1;
    case CMD_ZK4:
      return parse_live(argc,argv,opt,diag);
    case CMD_ZK_COMMIT:
      if (argc != 6 || strcmp(argv[4],"-o"))
        return diag_fail(diag,"USAGE",NULL,"supply a table and -o NEW_PRIVATE");
      opt->entry = argv[3];
      opt->out_path = argv[5];
      return 1;
    case CMD_ZK_OPEN:
      if (argc != 5) return diag_fail(diag,"USAGE",NULL,"supply a table and output commitment");
      opt->entry = argv[3];
      opt->disclosure_arg = argv[4];
      return 1;
    case CMD_PROVE_ZK:
    case CMD_VERIFY_ZK:
    case CMD_PROVE_FORWARD:
    case CMD_VERIFY_FORWARD: {
      int verify = opt->command == CMD_VERIFY_FORWARD || opt->command == CMD_VERIFY_ZK;
      int start = 5+verify, count;
      if (opt->command == CMD_PROVE_ZK || opt->command == CMD_VERIFY_ZK) {
        start = 4+verify;
        if (start < argc && !strcmp(argv[start],"--ptz3")) {
          opt->ptz3 = 1;
          start++;
          if (start < argc && !strcmp(argv[start],"--ptz3"))
            return diag_fail(diag,"USAGE",NULL,"select --ptz3 only once");
        }
        if (argc <= start) return diag_fail(diag,"USAGE",NULL,"supply a disclosure and target");
        if (!strcmp(argv[start],"--committed")) {
          opt->disclosure = COMMITTED_OUTPUT;
          start++;
        } else if (!strcmp(argv[start],"--predicate")) {
          opt->disclosure = PREDICATE_ONLY;
          start++;
        } else if (!strcmp(argv[start],"--public")) start++;
        if (verify || opt->disclosure != PUBLIC_OUTPUT) {
          if (argc <= start) return diag_fail(diag,"USAGE",NULL,"missing disclosure argument");
          if (!strcmp(argv[start],"--ptz3") || !strcmp(argv[start],"--public") ||
              !strcmp(argv[start],"--committed") || !strcmp(argv[start],"--predicate") ||
              !strcmp(argv[start],"--gguf") || !strcmp(argv[start],"-o"))
            return diag_fail(diag,"USAGE",NULL,"place --ptz3 before the disclosure and supply its argument");
          opt->disclosure_arg = argv[start++];
        }
        if (start < argc && !strcmp(argv[start],"--ptz3"))
          return diag_fail(diag,"USAGE",NULL,"place --ptz3 before the disclosure");
      }
      if (!verify && argc >= start+4 && !strcmp(argv[argc-2],"-o")) {
        opt->out_path = argv[argc-1];
        argc -= 2;
      }
      count = argc-start-verify;
      if (!verify && opt->disclosure == COMMITTED_OUTPUT && !opt->out_path)
        return diag_fail(diag,"USAGE",NULL,"supply -o NEW for a committed proof");
      if (!verify && opt->disclosure == COMMITTED_OUTPUT && !strcmp(opt->out_path,opt->disclosure_arg))
        return diag_fail(diag,"USAGE",NULL,"use distinct paths for the proof and result opening");
      if (count < 2 || (!strcmp(argv[start],"--gguf") ?
          count < 7 || count > 3+4*(int)GGUF_ROUTES || (count-3)%4 : count != 2))
        return diag_fail(diag,"USAGE",NULL,"supply the exact proof statement and target");
      opt->entry = argv[3];
      opt->target_offset = start-4;
      opt->args = argv+4;
      opt->arg_count = argc-4;
      return 1;
    }
    case CMD_WEIGHTS:
    case CMD_CERTIFICATE:
    case CMD_CHECK_WEIGHTS: {
      int n = opt->command == CMD_WEIGHTS ? 0 : opt->command == CMD_CERTIFICATE ? 1 : 2;
      if (n != 2 && argc == 6+n && !strcmp(argv[4+n], "-o")) opt->out_path = argv[5+n];
      else if (argc != 4+n)
        return diag_fail(diag,"USAGE",NULL,"choose a table and the required target files");
      opt->entry = argv[3];
      opt->args = argv + 4;
      opt->arg_count = n;
      return 1;
    }
#endif
    case CMD_TRACE:
    case CMD_CHECK_TRACE:
      if (argc < 4) return diag_fail(diag, "USAGE", NULL, "supply a table name");
      opt->entry = argv[3];
      opt->args = argv + 4;
      opt->arg_count = argc - 4;
      if (opt->command == CMD_TRACE && argc >= 6 && !strcmp(argv[argc-2], "-o")) {
        opt->out_path = argv[argc-1];
        opt->arg_count -= 2;
      }
      return 1;
  }
  return 0;
}

static int read_source(Arena *arena, const char *path, char **out, size_t *len, Diag *diag) {
  FILE *file = fopen(path, "rb");
  if (file == NULL) return diag_fail(diag, "IO", NULL, "cannot open %s", path);
  char *buf = arena_alloc(arena, SOURCE_MAX_BYTES + 1);
  size_t count = buf == NULL ? 0 : fread(buf, 1, SOURCE_MAX_BYTES + 1, file);
  int read_error = ferror(file);
  fclose(file);
  if (buf == NULL) return diag_fail(diag, "OOM", NULL, "no memory for %s", path);
  if (read_error) return diag_fail(diag, "IO", NULL, "cannot read %s", path);
  if (count > SOURCE_MAX_BYTES) return diag_fail(diag, "IO_SIZE", NULL, "%s is larger than %zu bytes", path, SOURCE_MAX_BYTES);
  *out = buf;
  *len = count;
  return 1;
}

/* A source refusal occurs before this function can open the destination. */
static int write_output(const char *path, const char *text, size_t len, Diag *diag) {
  FILE *file = path == NULL ? stdout : fopen(path, "wb");
  if (file == NULL) return diag_fail(diag, "IO", NULL, "cannot open %s", path);
  size_t count = fwrite(text, 1, len, file);
  int closed = path == NULL ? fflush(file) : fclose(file);
  return count == len && closed == 0 ? 1 : diag_fail(diag, "IO", NULL, "cannot write %s", path == NULL ? "stdout" : path);
}

static int decimal_token(const char *s, unsigned *token) {
  unsigned i, x = 0;
  if (!*s || (*s == '0' && s[1])) return 0;
  for (i = 0; s[i]; i++) {
    if (i >= 5 || s[i] < '0' || s[i] > '9') return 0;
    x = 10*x + (unsigned)(s[i]-'0');
  }
  if (x > UINT16_MAX) return 0;
  *token = x;
  return 1;
}

static int trace_command(const Options *opt, const Machine *m, Diag *diag) {
  int line = 0, col = 0;
  const LookupTable *t = kernel_table(m, opt->entry, &line, &col);
  int checking = opt->command == CMD_CHECK_TRACE;
  unsigned token;
  LookupError e;
  LookupState s;
  if (!t) {
    diag_fail(diag, "K_TYPE", opt->entry, "supply a checked issue table");
    if (line) diag_at(diag, line, col);
    return 1;
  }
  if (opt->arg_count != 1+checking || !decimal_token(opt->args[0], &token)) e = LK_INPUT;
  else e = lookup_select(t, &token, 1, &s);
  if (e == LK_OK && checking) {
    uint8_t bytes[TRACE_LIMIT+1];
    size_t size;
    int error;
    const char *path = opt->args[1];
    FILE *f = fopen(path, "rb");
    if (!f) {
      diag_fail(diag, "IO", opt->entry, "cannot open %s", path);
      return 2;
    }
    size = fread(bytes, 1, lookup_trace_size(t->bound)+1, f);
    error = ferror(f);
    if (fclose(f) || error) {
      diag_fail(diag, "IO", opt->entry, "cannot read %s", path);
      return 2;
    }
    e = lookup_check(t, s.address, bytes, size);
    if (e == LK_OK) return write_output(NULL, "ok\n", 3, diag) ? 0 : 2;
  } else if (e == LK_OK) {
    LookupTrace h;
    e = lookup_run(t, s.address, &h);
    if (e == LK_OK)
      return write_output(opt->out_path, (const char *)h.bytes, h.size, diag) ? 0 : 2;
  }
  diag_fail(diag, lookup_code(e), opt->entry, "%s", lookup_cause(e));
  diag_at(diag, line, col);
  return 1;
}

#ifdef PETITION_STORE
static int publish(const char *path, const uint8_t *p, size_t size, Diag *diag) {
  int fd;
  size_t at = 0;
  ssize_t n;
  if (!path) return write_output(NULL,(const char *)p,size,diag);
  /* Never truncate an input, an alias or an earlier artifact. */
  fd = open(path,O_WRONLY|O_CREAT|O_EXCL,0600);
  if (fd < 0) return diag_fail(diag,"IO",NULL,"cannot create %s",path);
  while (at < size) {
    n = write(fd,p+at,size-at);
    if (n < 0 && errno == EINTR) continue;
    if (n <= 0) break;
    at += (size_t)n;
  }
  if (close(fd) || at != size) {
    unlink(path);
    return diag_fail(diag,"IO",NULL,"cannot write %s",path);
  }
  return 1;
}

static int execution_error(const Options *opt, const Machine *m, Diag *diag, StarkError e) {
  int line = 0, col = 0;
  diag_fail(diag,stark_code(e),opt->entry,"%s",stark_cause(e));
  kernel_table(m,opt->entry,&line,&col);
  if (line) diag_at(diag,line,col);
  return 1;
}

static int hex_output(const uint8_t *bytes, size_t n, Diag *diag) {
  static const char hex[] = "0123456789abcdef";
  char text[2*ZK4_ID+1];
  size_t i;
  int ok;
  if (n > ZK4_ID) return 2;
  for (i = 0; i < n; i++) {
    text[2*i] = hex[bytes[i]>>4];
    text[2*i+1] = hex[bytes[i]&15];
  }
  text[2*n] = '\n';
  ok = write_output(NULL,text,2*n+1,diag);
  zk_forget(text,sizeof text);
  return ok ? 0 : 2;
}

static int verify_execution(const Options *opt, const Machine *m, const StarkTarget *target,
                            Diag *diag) {
  StarkClaim claim = {0};
  const uint8_t *input = (const uint8_t *)opt->args[0];
  const uint8_t *output = (const uint8_t *)opt->args[1];
  const char *path = opt->args[4];
  uint8_t bytes[STARK_SIZE+1];
  size_t n = strlen(opt->args[1]);
  FILE *f;
  int error;
  StarkError e;
  if (strlen(opt->args[0]) != 2*STARK_DIGEST ||
      !lookup_hex(input,2*STARK_DIGEST,claim.input.bytes,STARK_DIGEST))
    return execution_error(opt,m,diag,SP_INPUT);
  if (!lookup_hex(output,n,claim.output.bytes,LOOKUP_BOUND))
    return execution_error(opt,m,diag,SP_OUTPUT);
  claim.output.length = (uint8_t)(n/2);
  if (!gguf_regular(path) || !(f = fopen(path,"rb"))) {
    diag_fail(diag,"IO",opt->entry,"cannot open the proof file");
    return 2;
  }
  n = fread(bytes,1,sizeof bytes,f);
  error = ferror(f);
  if (fclose(f) || error) {
    diag_fail(diag,"IO",opt->entry,"cannot read the proof file");
    return 2;
  }
  e = stark_verify(target,&claim,bytes,n);
  if (e != SP_OK) return execution_error(opt,m,diag,e);
  return write_output(NULL,"ok\n",3,diag) ? 0 : 2;
}

static int execution_command(const Options *opt, Arena *arena, const DeclList *ds,
                             const Machine *m, Diag *diag) {
  int checking = opt->command == CMD_VERIFY_TRACE;
  char **files = opt->command == CMD_TRACE_COMMIT ? NULL : opt->args+1+checking;
  StarkTarget target;
  unsigned token;
  int status;
  StarkError e;
  StarkProof proof;
  if (files && (!gguf_regular(files[0]) || !gguf_regular(files[1]))) {
    diag_fail(diag,"IO",opt->entry,"use regular weight and certificate files");
    return 2;
  }
  status = source_stark(arena,ds,m,opt->entry,files,&target,diag);
  if (status) return status;
  if (checking) return verify_execution(opt,m,&target,diag);
  if (!decimal_token(opt->args[0],&token)) return execution_error(opt,m,diag,SP_INPUT);
  if (opt->command == CMD_TRACE_COMMIT) {
    StarkDigest digest;
    e = stark_input(&target.program,token,&digest);
    if (e != SP_OK) return execution_error(opt,m,diag,e);
    return hex_output(digest.bytes,STARK_DIGEST,diag);
  }
  e = stark_prove(&target,token,&proof);
  if (e != SP_OK) return execution_error(opt,m,diag,e);
  return publish(opt->out_path,proof.bytes,sizeof proof.bytes,diag) ? 0 : 2;
}

static int forward_error(const Options *opt, const Machine *m, Diag *diag, ForwardError e) {
  int line = 0, col = 0;
  diag_fail(diag,forward_code(e),opt->entry,"%s",forward_cause(e));
  kernel_table(m,opt->entry,&line,&col);
  if (line) diag_at(diag,line,col);
  return e == FW_MEMORY ? 2 : 1;
}

static int forward_io(const Options *opt, const Machine *m, const ForwardTarget *target,
                      ForwardProof *proof, Diag *diag) {
  ForwardError e;
  if (opt->command == CMD_PROVE_FORWARD) {
    unsigned token;
    if (!decimal_token(opt->args[0],&token)) return forward_error(opt,m,diag,FW_INPUT);
    e = forward_prove(target,token,proof);
    if (e != FW_OK) return forward_error(opt,m,diag,e);
    return publish(opt->out_path,proof->bytes,sizeof proof->bytes,diag) ? 0 : 2;
  } else {
    StarkClaim claim = {0};
    GgufError error;
    size_t n = strlen(opt->args[1]);
    const char *path = opt->args[opt->arg_count-1];
    if (strlen(opt->args[0]) != 2*STARK_DIGEST ||
        !lookup_hex((const uint8_t *)opt->args[0],2*STARK_DIGEST,claim.input.bytes,STARK_DIGEST))
      return forward_error(opt,m,diag,FW_INPUT);
    if (!lookup_hex((const uint8_t *)opt->args[1],n,claim.output.bytes,LOOKUP_BOUND))
      return forward_error(opt,m,diag,FW_OUTPUT);
    claim.output.length = (uint8_t)(n/2);
    if (!gguf_read_pair(path,proof->bytes,sizeof proof->bytes,&error)) {
      if (!strcmp(error.code,"W_SIZE")) return forward_error(opt,m,diag,FW_SIZE);
      diag_fail(diag,"IO",opt->entry,"cannot read the forward proof");
      return 2;
    }
    e = forward_verify(target,&claim,proof->bytes,sizeof proof->bytes);
    if (e != FW_OK) return forward_error(opt,m,diag,e);
    return write_output(NULL,"ok\n",3,diag) ? 0 : 2;
  }
}

static int zk_error(const Options *opt, Diag *diag, ZkError error) {
  diag_fail(diag,zk_code(error),opt->entry,"%s",zk_cause(error));
  return error == ZK_MEMORY || error == ZK_RANDOM || error == ZK_CHANNEL ? 2 : 1;
}

/* Read a single decimal token, with an optional final LF. Keep the
   token off the command line and never echo a refused spelling.
   Stdin has no buffer, so stdio keeps no copy of the token. Publish
   the opening first. Remove it if the commitment cannot be written. */
static int private_commit(const Options *opt, Arena *arena, const DeclList *ds,
                          const Machine *m, Diag *diag) {
  ZkOpening secret;
  ZkCommitment digest;
  StarkTarget target;
  char text[7];
  size_t n;
  unsigned token;
  ZkError e = ZK_INPUT;
  int status = source_stark(arena,ds,m,opt->entry,NULL,&target,diag);
  if (status) return status;
  setvbuf(stdin,NULL,_IONBF,0);
  n = fread(text,1,sizeof text,stdin);
  if (!ferror(stdin) && n < sizeof text && !memchr(text,0,n)) {
    if (n && text[n-1] == '\n') n--;
    text[n] = 0;
    if (decimal_token(text,&token)) e = zk_commit(&target.program,token,&secret,&digest);
  }
  zk_forget(text,sizeof text);
  zk_forget(&token,sizeof token);
  if (e != ZK_OK) return zk_error(opt,diag,e);
  status = publish(opt->out_path,secret.bytes,sizeof secret.bytes,diag);
  zk_forget(&secret,sizeof secret);
  if (!status) return 2;
  /* A closed pipe gives a write error, not a signal. */
  signal(SIGPIPE,SIG_IGN);
  status = hex_output(digest.bytes,STARK_DIGEST,diag);
  if (status) unlink(opt->out_path);
  return status;
}

static int private_bytes(uint8_t *bytes, size_t n) {
  setvbuf(stdin,NULL,_IONBF,0);
  return fread(bytes,1,n,stdin) == n && fgetc(stdin) == EOF && !ferror(stdin);
}

static int digest_arg(const char *text, uint8_t *bytes) {
  return text && strlen(text) == 2*STARK_DIGEST &&
         lookup_hex((const uint8_t *)text,2*STARK_DIGEST,bytes,STARK_DIGEST);
}

static int private_open(const Options *opt, Arena *arena, const DeclList *ds,
                        const Machine *m, Diag *diag) {
  StarkTarget target;
  ZkOutputCommitment id;
  ZkOutputOpening opening;
  LookupOutput row;
  ZkError e = ZK_OPENING;
  int status = source_stark(arena,ds,m,opt->entry,NULL,&target,diag);
  if (status) return status;
  if (digest_arg(opt->disclosure_arg,id.bytes) && private_bytes(opening.bytes,sizeof opening.bytes))
    e = zk_open_output(&target.program,&id,&opening,&row);
  zk_forget(&opening,sizeof opening);
  if (e != ZK_OK) return zk_error(opt,diag,e);
  signal(SIGPIPE,SIG_IGN);
  setvbuf(stdout,NULL,_IONBF,0);
  status = hex_output(row.bytes,row.length,diag);
  zk_forget(&row,sizeof row);
  return status;
}

typedef union {
  ZkProof public_output;
  ZkCommittedProof committed;
  ZkPredicateProof predicate;
  Zk3Proof public3;
  Zk3CommittedProof committed3;
  Zk3PredicateProof predicate3;
} PrivateProof;

/* Choose the buffer from the caller's options before reading any proof. */
static uint8_t *private_frame(const Options *opt, PrivateProof *proof, size_t *n) {
  if (opt->disclosure == COMMITTED_OUTPUT) {
    *n = opt->ptz3 ? sizeof proof->committed3.bytes : sizeof proof->committed.bytes;
    return opt->ptz3 ? proof->committed3.bytes : proof->committed.bytes;
  }
  if (opt->disclosure == PREDICATE_ONLY) {
    *n = opt->ptz3 ? sizeof proof->predicate3.bytes : sizeof proof->predicate.bytes;
    return opt->ptz3 ? proof->predicate3.bytes : proof->predicate.bytes;
  }
  *n = opt->ptz3 ? sizeof proof->public3.bytes : sizeof proof->public_output.bytes;
  return opt->ptz3 ? proof->public3.bytes : proof->public_output.bytes;
}

/* Only remove paths that this call created. The public output ID goes
   to stdout after both owner-only files have been written. */
static int publish_committed(const Options *opt, const uint8_t *bytes, size_t size,
                             const ZkOutputOpening *opening, const ZkOutputCommitment *id,
                             Diag *diag) {
  int status;
  if (!publish(opt->out_path,bytes,size,diag)) return 2;
  if (!publish(opt->disclosure_arg,opening->bytes,sizeof opening->bytes,diag)) {
    unlink(opt->out_path);
    return 2;
  }
  signal(SIGPIPE,SIG_IGN);
  status = hex_output(id->bytes,STARK_DIGEST,diag);
  if (status) {
    unlink(opt->disclosure_arg);
    unlink(opt->out_path);
  }
  return status;
}

static int private_prove(const Options *opt, const ForwardTarget *target,
                         PrivateProof *proof, Diag *diag) {
  ZkOpening secret;
  ZkOutputOpening opening;
  ZkOutputCommitment id;
  ZkPredicate predicate;
  ZkError e = ZK_INPUT;
  size_t n;
  uint8_t *bytes = private_frame(opt,proof,&n);
  int status;
  if (opt->disclosure == PREDICATE_ONLY &&
      zk_parse_predicate(opt->disclosure_arg,&predicate) != ZK_OK)
    return zk_error(opt,diag,ZK_PREDICATE);
  if (private_bytes(secret.bytes,sizeof secret.bytes)) {
    switch (opt->disclosure) {
      case PUBLIC_OUTPUT:
        e = opt->ptz3 ? zk3_prove(target,&secret,&proof->public3)
                      : zk_prove(target,&secret,&proof->public_output);
        break;
      case COMMITTED_OUTPUT:
        e = opt->ptz3 ? zk3_prove_committed(target,&secret,&opening,&id,&proof->committed3)
                      : zk_prove_committed(target,&secret,&opening,&id,&proof->committed);
        break;
      case PREDICATE_ONLY:
        e = opt->ptz3 ? zk3_prove_predicate(target,&secret,&predicate,&proof->predicate3)
                      : zk_prove_predicate(target,&secret,&predicate,&proof->predicate);
        break;
    }
  }
  zk_forget(&secret,sizeof secret);
  if (e != ZK_OK) return zk_error(opt,diag,e);
  if (opt->disclosure == COMMITTED_OUTPUT) {
    status = publish_committed(opt,bytes,n,&opening,&id,diag);
    zk_forget(&opening,sizeof opening);
    return status;
  }
  return publish(opt->out_path,bytes,n,diag) ? 0 : 2;
}

static int private_verify(const Options *opt, const ForwardTarget *target,
                          PrivateProof *proof, Diag *diag) {
  const char *path = opt->args[opt->arg_count-1];
  const char *arg = opt->disclosure_arg;
  ZkClaim plain = {0};
  ZkCommittedClaim hidden;
  ZkPredicateClaim limited;
  GgufError error;
  size_t n;
  uint8_t *bytes = private_frame(opt,proof,&n);
  ZkError e;
  if (!digest_arg(opt->args[0],plain.input.bytes)) return zk_error(opt,diag,ZK_INPUT);
  if (opt->disclosure == COMMITTED_OUTPUT) {
    hidden.input = plain.input;
    if (!digest_arg(arg,hidden.output.bytes)) return zk_error(opt,diag,ZK_OPENING);
  } else if (opt->disclosure == PREDICATE_ONLY) {
    limited.input = plain.input;
    if (zk_parse_predicate(arg,&limited.predicate) != ZK_OK) return zk_error(opt,diag,ZK_PREDICATE);
  } else {
    size_t length = strlen(arg);
    if (!lookup_hex((const uint8_t *)arg,length,plain.output.bytes,LOOKUP_BOUND))
      return zk_error(opt,diag,ZK_OUTPUT);
    plain.output.length = (uint8_t)(length/2);
  }
  if (!gguf_read_pair(path,bytes,n,&error)) {
    if (!strcmp(error.code,"W_SIZE")) return zk_error(opt,diag,ZK_SIZE);
    diag_fail(diag,"IO",opt->entry,"cannot read the private execution proof");
    return 2;
  }
  if (opt->disclosure == COMMITTED_OUTPUT)
    e = (opt->ptz3 ? zk3_verify_committed : zk_verify_committed)(target,&hidden,bytes,n);
  else if (opt->disclosure == PREDICATE_ONLY)
    e = (opt->ptz3 ? zk3_verify_predicate : zk_verify_predicate)(target,&limited,bytes,n);
  else e = (opt->ptz3 ? zk3_verify : zk_verify)(target,&plain,bytes,n);
  if (e != ZK_OK) return zk_error(opt,diag,e);
  return write_output(NULL,"ok\n",3,diag) ? 0 : 2;
}

#include "tools/zk4_cli.h"

static int forward_command(const Options *opt, Arena *arena, const DeclList *ds,
                           const Machine *m, Diag *diag) {
  int checking = opt->command == CMD_VERIFY_FORWARD || opt->command == CMD_VERIFY_ZK;
  int skip = opt->target_offset;
  int count = opt->arg_count-skip-checking, status;
  char **files = opt->args+skip;
  GgufInput base = {0}, image = {0};
  GgufRequest req;
  ForwardTarget target;
  if (count == 2) {
    if (!gguf_regular(files[0]) || !gguf_regular(files[1])) {
      diag_fail(diag,"IO",opt->entry,"use regular weight and certificate files");
      return 2;
    }
    target.kind = FORWARD_PACKED;
    status = source_stark(arena,ds,m,opt->entry,files,&target.as.packed,diag);
    if (status) return status;
  } else {
    ForwardRoute *r = &target.as.gguf;
    GgufError error;
    target.kind = FORWARD_GGUF;
    status = source_routes(arena,ds,m,opt->entry,count-3,files+3,&req,&r->id,diag);
    if (status) return status;
    if (!gguf_read_images(files[1],files[2],&base,&image,&error)) {
      diag_fail(diag,error.code,opt->entry,"read the complete base and candidate");
      return !strcmp(error.code,"G_SIZE") ? 1 : 2;
    }
    r->request = &req;
    r->base.data = base.data;
    r->base.size = base.size;
    r->file.data = image.data;
    r->file.size = image.size;
  }
  if (opt->command == CMD_ZK4) {
    status = live_exchange(opt,&target,diag);
  } else if (opt->command == CMD_PROVE_ZK || opt->command == CMD_VERIFY_ZK) {
    PrivateProof *proof = malloc(sizeof *proof);
    if (!proof) status = zk_error(opt,diag,ZK_MEMORY);
    else if (checking) status = private_verify(opt,&target,proof,diag);
    else status = private_prove(opt,&target,proof,diag);
    free(proof);
  } else {
    ForwardProof *proof = malloc(sizeof *proof);
    status = proof ? forward_io(opt,m,&target,proof,diag) : forward_error(opt,m,diag,FW_MEMORY);
    free(proof);
  }
  free(base.data);
  free(image.data);
  return status;
}
#endif

static int run(const Options *opt, Arena *arena, Diag *diag) {
  char *text = NULL;
  size_t len = 0;
#ifdef PETITION_STORE
  if ((opt->command == CMD_TRACE_COMMIT || opt->command == CMD_PROVE_TRACE ||
       opt->command == CMD_VERIFY_TRACE || opt->command == CMD_PROVE_FORWARD ||
       opt->command == CMD_VERIFY_FORWARD || opt->command == CMD_ZK_COMMIT ||
       opt->command == CMD_ZK_OPEN || opt->command == CMD_ZK4 ||
       opt->command == CMD_PROVE_ZK || opt->command == CMD_VERIFY_ZK) &&
      !gguf_regular(opt->prog_path)) {
    diag_fail(diag,"IO",NULL,"use a regular source file");
    return 2;
  }
  if ((opt->command == CMD_GGUF || opt->command == CMD_CHECK_GGUF) &&
      !gguf_regular(opt->prog_path)) {
    diag_fail(diag,"G_IO",NULL,"use a regular source file");
    return 2;
  }
#endif
#ifdef PETITION_STORE
  if (opt->command == CMD_CHECK_JSON || opt->command == CMD_FMT ||
      opt->command == CMD_FMT_CHECK) {
    GuestReply reply;
    int format = opt->command != CMD_CHECK_JSON;
    int status;
    read_source(arena,opt->prog_path,&text,&len,diag);
    status = guest_reply(arena,opt->prog_path,text,len,format,diag,&reply);
    if (format && status) return status;
    if (opt->command == CMD_FMT_CHECK) {
      if (len == reply.size && !memcmp(text,reply.data,len)) return 0;
      diag_fail(diag,"FMT_DIFF",NULL,"run langc fmt on this file");
      return 1;
    }
    return write_output(NULL,reply.data,reply.size,diag) ? status : 2;
  }
#endif
  if (!read_source(arena, opt->prog_path, &text, &len, diag)) return 2;
  DeclList decls;
  if (!front_load(arena, opt->prog_path, text, len, &decls, diag)) return 1;
  Machine machine;
  if (!check_program(arena, &decls, &machine, diag)) return 1;
  switch (opt->command) {
#ifdef PETITION_STORE
    case CMD_FMT:
    case CMD_FMT_CHECK:
    case CMD_CHECK_JSON:
      return 2; /* Handled before the other file commands. */
#endif
    case CMD_CHECK:
      puts("ok");
      return 0;
    case CMD_EVAL:
      return eval_command(&machine, opt->entry, opt->args, opt->arg_count, stdout, stderr);
    case CMD_TRACE:
    case CMD_CHECK_TRACE:
      return trace_command(opt, &machine, diag);
#ifdef PETITION_STORE
    case CMD_TRACE_COMMIT:
    case CMD_PROVE_TRACE:
    case CMD_VERIFY_TRACE:
      return execution_command(opt,arena,&decls,&machine,diag);
    case CMD_ZK_COMMIT:
      return private_commit(opt,arena,&decls,&machine,diag);
    case CMD_ZK_OPEN:
      return private_open(opt,arena,&decls,&machine,diag);
    case CMD_ZK4:
      return opt->target_offset ? forward_command(opt,arena,&decls,&machine,diag) :
             live_private(opt,arena,&decls,&machine,diag);
    case CMD_PROVE_ZK:
    case CMD_VERIFY_ZK:
    case CMD_PROVE_FORWARD:
    case CMD_VERIFY_FORWARD:
      return forward_command(opt,arena,&decls,&machine,diag);
    case CMD_GGUF:
    case CMD_CHECK_GGUF: {
      int status = source_gguf(arena,&decls,&machine,opt->command == CMD_GGUF,
                               opt->arg_count,opt->args,diag);
      if (status || opt->command == CMD_GGUF) return status;
      return write_output(NULL,"ok\n",3,diag) ? 0 : 2;
    }
    case CMD_WEIGHTS:
    case CMD_CERTIFICATE:
    case CMD_CHECK_WEIGHTS: {
      const uint8_t *bytes;
      size_t size;
      int status = source_target(arena,&decls,&machine,opt->entry,opt->arg_count,
                                 opt->args,&bytes,&size,diag);
      if (status) return status;
      if (opt->command == CMD_CHECK_WEIGHTS)
        return write_output(NULL,"ok\n",3,diag) ? 0 : 2;
      return publish(opt->out_path,bytes,size,diag) ? 0 : 2;
    }
#endif
    case CMD_BUILD: {
      const char *doc;
      size_t n;
      if (!json_document(&machine, &doc, &n)) return 1;
      return write_output(opt->out_path, doc, n, diag) ? 0 : 2;
    }
  }
  return 1;
}

int main(int argc, char **argv) {
  Diag diag;
#ifdef PETITION_STORE
  if (argc > 1 && !strcmp(argv[1], "mcp"))
    return argc == 2 ? mcp_stdio(stdin,stdout) : usage(stderr);
  if (argc > 1 && !strcmp(argv[1], "http"))
    return argc == 3 && !strcmp(argv[2], "--test-provider") ?
      http_test_stdio(stdin,stdout,stderr) : usage(stderr);
  if (argc > 1 && !strcmp(argv[1], "--db"))
    return argc >= 4 ? store_main(argv[2], argc-3, argv+3) : usage(stderr);
#endif
  diag_init(&diag);
  Options opt;
  if (!parse_options(argc, argv, &opt, &diag)) {
    diag_print(&diag, stderr);
    return usage(stderr);
  }
  Arena arena;
  arena_init(&arena, ARENA_LIMIT_BYTES);
  int status = run(&opt, &arena, &diag);
  arena_release(&arena);
  if (status != 0) diag_print(&diag, stderr);
  return status;
}

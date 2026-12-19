/* Use the S2 spawn and destination checks for each S6 source refusal. */
#define TABLE_URL "https://github.com/a/x/issues"
#define TABLE_PREFIX "PIT1/1/1|" TABLE_URL "|"
#define ROW_PREFIX \
  "def r : Codebase := codebase \"https://github.com/a/x\"\n" \
  "def c : Issues r := issuesOf r\n" \
  "def t : IssueTable c 1 1 := tableOf c 1 1 \"" TABLE_PREFIX "010101010100\"\n" \
  "def key : Address t := address t 257\n" \
  "def fixedKey : Path (Address t) key key := refl\n" \
  "def doneState : State key := second (EMIT (second (EMIT (SELECT key))))\n"

/* A later error also blocks the trace of an earlier valid table.
   Check the source before reading a trace or creating an output. */
static void blocked_trace(char *path, char *table) {
  char *write[] = {CLI, "trace", path, table, "257", "-o", dst, NULL};
  char *check[] = {CLI, "check-trace", path, table, "257", dst, NULL};
  FILE *f;
  verify(run(check) == 1 && !output_size && !strcmp(err, previous),
         path, "check-trace", "source failure before file access");
  verify(run(write) == 1 && !output_size && !strcmp(err, previous) &&
         access(dst, F_OK) && errno == ENOENT, path, "trace new", "no publication");
  f = fopen(dst, "wb");
  need(f && fwrite(sentinel, 1, sizeof sentinel, f) == sizeof sentinel && !fclose(f),
       "blocked trace sentinel");
  verify(run(write) == 1 && !output_size && !strcmp(err, previous) &&
         read_all(fopen(dst, "rb"), buf) == sizeof sentinel &&
         !memcmp(buf, sentinel, sizeof sentinel), path, "trace existing", "unchanged");
  need(!unlink(dst), "remove blocked trace sentinel");
}

static void expect_site(char *path, char *table, char *code, unsigned line, unsigned col) {
  char prefix[128];
  refused(path, code);
  snprintf(prefix, sizeof prefix, "langc: %s: bad: %u:%u: ", code, line, col);
  verify(!strncmp(previous, prefix, strlen(prefix)), path, "diagnostic", prefix);
  blocked_trace(path, table);
}

static void lookup_refusals(void) {
  static const struct { char *code, *head, *bad; } bad[] = {
    {"K_TYPE", "IssueTable (discussionsOf r) 1 1 := ", "t"},
    {"K_TYPE", "IssueTable c 1 0 := ", "t"},
    {"K_TABLE", "IssueTable c 1 1 := tableOf c 1 1 ", "\"\""},
    {"K_TABLE", "IssueTable c 1 1 := tableOf c 1 1 ", "\"PIT1/2/1|" TABLE_URL "|010101010100\""},
    {"K_TABLE", "IssueTable c 1 1 := tableOf c 1 1 ", "\"PIT1/1/2|" TABLE_URL "|010101010100\""},
    {"K_TABLE_INDEX", "IssueTable c 1 1 := tableOf c 1 1 ", "\"PIT1/1/1|https://github.com/a/y/issues|010101010100\""},
    {"K_TABLE_INDEX", "IssueTable c 1 1 := tableOf c 1 1 ", "\"PIT1/1/1|https://github.com/A/x/issues|010101010100\""},
    {"K_TABLE", "IssueTable c 1 1 := tableOf c 1 1 ", "\"" TABLE_PREFIX "020101010100\""},
    {"K_TABLE", "IssueTable c 1 1 := tableOf c 1 1 ", "\"" TABLE_PREFIX "010001010100\""},
    {"K_TABLE", "IssueTable c 1 1 := tableOf c 1 1 ", "\"" TABLE_PREFIX "0101\""},
    {"K_TABLE", "IssueTable c 1 1 := tableOf c 1 1 ", "\"" TABLE_PREFIX "01010101010000\""},
    {"K_TOKEN", "IssueTable c 1 1 := tableOf c 1 1 ", "\"" TABLE_PREFIX "010101000100\""},
    {"K_TOKEN", "IssueTable c 2 1 := tableOf c 2 1 ", "\"" TABLE_PREFIX "0201010100010100\""},
    {"K_TOKEN", "IssueTable c 1 1 := tableOf c 1 1 ", "\"" TABLE_PREFIX "01010x010100\""},
    {"K_RECORD", "IssueTable c 1 1 := tableOf c 1 1 ", "\"" TABLE_PREFIX "010101010200\""},
    {"K_RECORD", "IssueTable c 1 1 := tableOf c 1 1 ", "\"" TABLE_PREFIX "01010101010\""},
    {"K_RECORD", "IssueTable c 1 1 := tableOf c 1 1 ", "\"" TABLE_PREFIX "0101010101FF\""},
    {"K_RECORD", "IssueTable c 1 1 := tableOf c 1 1 ", "\"" TABLE_PREFIX "0101010101z0\""},
    {"K_RECORD", "IssueTable c 1 1 := tableOf c 1 1 ", "\"" TABLE_PREFIX "010101010000\""},
    {"K_FORM", "IssueTable c 1 1 := tableOf c 1 1 ", "c"},
    {"K_BOUND", "IssueTable c ", "0 1 := t"},
    {"K_BOUND", "IssueTable c ", "33 1 := t"},
    {"K_BOUND", "IssueTable c 1 ", "64 := t"},
    {"K_BOUND", "IssueTable c 1 ", MAX_N " := t"},
    {"K_BOUND", "IssueTable c 1 ", "unknown := t"},
    {"K_BOUND", "Address t := address t ", "65536"},
    {"K_TOKEN", "Address t := address t ", "256"},
    {"K_TOKEN", "Address t := address t ", "258"},
    {"K_INPUT", "State key := ", "SELECT 0 key"},
    {"K_INPUT", "State key := ", "SELECT key key"},
    {"K_INPUT", "State key := ", "SELECT"},
    {"K_POSITION", "Position key := position key ", "2"},
    {"K_BOUND", "Octet key := octet key ", "256"},
    {"K_HALT", "Position key := COUNT ", "doneState"},
    {"K_HALT", "Prod (Symbol key) (State key) := EMIT ", "doneState"},
    {"K_TYPE", "Stop key := stopOf ", "(dataSymbol (octet key 0))"},
    {"K_TYPE", "Octet key := byteOf ", "(stopSymbol (stopAt key))"},
    {"K_OUTPUT", "Output key := payload key ", "\"\""},
    {"K_OUTPUT", "Output key := payload key ", "\"0000\""},
    {"K_OUTPUT", "Output key := payload key ", "\"0A\""},
    {"K_TRACE_SIZE", "Trace key := readTrace key ", "\"00\""},
    {"K_TYPE", "State key := ", "key"},
    {"K_TYPE", "Trace key := ", "payload key \"00\""},
    {"K_TYPE", "Output key := outputOf ", "t"},
    {"K_FORM", "State key := ", "WRITE key 0"},
    {"K_BOUND", "", "Prod (IssueTable c 1 1) (Address t) := pair t key"},
    {"K_DIMENSION", "Output key := moveLookup fixedKey ", "origin 1 (payload key \"00\")"},
    {"K_ENDPOINT", "Path (Output key) (outputOf (runTrace key)) (payload key \"01\") := ", "refl"}
  };
  FILE *f;
  char name[96], code[64], path[160];
  unsigned i, line, col;
  f = fopen("test/lookup/expect.txt", "r");
  need(f != NULL, "lookup refusals");
  i = 0;
  while (fscanf(f, "%95s %63s %u:%u", name, code, &line, &col) == 4) {
    snprintf(path, sizeof path, "test/lookup/%s", name);
    expect_site(path, "t", code, line, col);
    i++;
  }
  need(feof(f) && !fclose(f) && i == 12, "all lookup refusals");
  for (i = 0; i < sizeof bad / sizeof *bad; i++) {
    f = fopen(src, "wb");
    need(f != NULL, "open bad lookup");
    fputs(ROW_PREFIX, f);
    fprintf(f, "def bad : %s\n  %s\n", bad[i].head, bad[i].bad);
    need(!ferror(f) && !fclose(f), "write bad lookup");
    expect_site(src, "t", bad[i].code, i == 0 ? 7 : 8, i == 0 ? 23 : 3 + (*bad[i].bad == '('));
    need(!unlink(src), "unlink bad lookup");
  }
}

static void refuse_selection(char *one, char *two, char *code) {
  char *argv[] = {CLI, "trace", "examples/lookup.lang", "snapshot", NULL, NULL, NULL, NULL, NULL};
  unsigned i = 4;
  char prefix[96];
  FILE *f;
  int ok;
  if (one) argv[i++] = one;
  if (two) argv[i++] = two;
  argv[i++] = "-o";
  argv[i] = dst;
  snprintf(prefix, sizeof prefix, "langc: %s: snapshot: 4:1:", code);
  ok = run(argv) == 1 && !output_size && !strncmp(err, prefix, strlen(prefix));
  verify(ok && access(dst, F_OK) && errno == ENOENT, argv[2], "trace new", prefix);
  f = fopen(dst, "wb");
  need(f && fwrite(sentinel, 1, sizeof sentinel, f) == sizeof sentinel && !fclose(f), "trace sentinel");
  ok = run(argv) == 1 && !output_size && !strncmp(err, prefix, strlen(prefix));
  verify(ok && read_all(fopen(dst, "rb"), buf) == sizeof sentinel &&
         !memcmp(buf, sentinel, sizeof sentinel), argv[2], "trace existing", prefix);
  need(!unlink(dst), "remove trace sentinel");
}

static void write_trace(const unsigned char *data, size_t n) {
  FILE *f = fopen(dst, "wb");
  need(f && fwrite(data, 1, n, f) == n && !fclose(f), "trace input");
}

static void trace_files(void) {
  char *sample = "examples/lookup.lang";
  char *emit[] = {CLI, "trace", sample, "snapshot", "513", "-o", dst, NULL};
  char *check[] = {CLI, "check-trace", sample, "snapshot", "513", dst, NULL};
  static const struct { unsigned at; unsigned char byte; const char *code; } edits[] = {
    {0, 0, "K_TRACE_INIT"}, {4, 2, "K_TRACE_INIT"}, {7, 1, "K_TRACE_INIT"},
    {40, 0, "K_TRACE_INDEX"}, {42, 0, "K_TRACE_INDEX"}, {43, 1, "K_TRACE_INIT"},
    {44, 1, "K_TRACE_INIT"}, {45, 0, "K_OUTPUT"}, {46, 1, "K_OUTPUT"},
    {49, 1, "K_PADDING"}, {50, 0, "K_TRACE_INDEX"}, {51, 1, "K_POSITION"},
    {52, 0, "K_FEEDBACK"}, {54, 1, "K_STOP"}, {55, 5, "K_EMIT"},
    {56, 1, "K_STOP"}, {60, 1, "K_FEEDBACK"}, {62, 1, "K_EMIT"},
    {68, 0, "K_STOP"}, {70, 0, "K_STOP"}, {71, 1, "K_PADDING"}
  };
  unsigned char bytes[86] = {0};
  unsigned i, j;
  FILE *f;
  int ok;
  refuse_selection(NULL, NULL, "K_INPUT");
  refuse_selection("0", "513", "K_INPUT");
  refuse_selection("257", "513", "K_INPUT");
  refuse_selection("1", NULL, "K_TOKEN");
  refuse_selection("256", NULL, "K_TOKEN");
  refuse_selection("514", NULL, "K_TOKEN");
  refuse_selection("65536", NULL, "K_INPUT");
  refuse_selection("0513", NULL, "K_INPUT");
  refuse_selection("+513", NULL, "K_INPUT");
  refuse_selection("513 ", NULL, "K_INPUT");
  refuse_selection("", NULL, "K_INPUT");
  ok = !run(emit) && !output_size && !*err;
  verify(ok, sample, "trace -o", "85 bytes");
  if (!ok) return;
  need(read_all(fopen(dst, "rb"), buf) == 85, "trace size");
  memcpy(bytes, buf, 85);
  emit[5] = NULL;
  verify(!run(emit) && output_size == 85 && !memcmp(bytes, out, 85) && !*err,
         sample, "trace stdout", "same bytes");
  verify(!run(check) && !strcmp(out, "ok\n") && !*err, sample, "check-trace", "ok");
  check[4] = "257";
  verify(run(check) == 1 && !*out && strstr(err, "K_TRACE_INDEX: snapshot: 4:1:"),
         sample, "check-trace", "wrong input");
  check[4] = "513";
  for (i = 0; i <= sizeof edits / sizeof *edits; i++) {
    unsigned char copy[85];
    char prefix[96];
    memcpy(copy, bytes, sizeof copy);
    if (i) {
      unsigned at = edits[i-1].at;
      need(copy[at] != edits[i-1].byte, "mutation changes field");
      copy[at] = edits[i-1].byte;
      write_trace(copy, sizeof copy);
      snprintf(prefix, sizeof prefix, "langc: %s: snapshot: 4:1:", edits[i-1].code);
      verify(run(check) == 1 && !*out && !strncmp(err, prefix, strlen(prefix)),
             sample, "mutated trace", prefix);
    }
    f = fopen(src, "wb");
    need(f != NULL, "trace guest input");
    read_all(fopen(sample, "rb"), buf);
    fprintf(f, "%s\ndef bad : Trace binaryRow := readTrace binaryRow\n  \"", buf);
    for (j = 0; j < sizeof copy; j++) fprintf(f, "%02x", (unsigned)copy[j]);
    fputs("\"\n", f);
    need(!ferror(f) && !fclose(f), "close trace guest input");
    if (i) {
      unsigned line = 3;
      for (j = 0; buf[j]; j++) line += buf[j] == '\n';
      expect_site(src, "snapshot", (char *)edits[i-1].code, line, 3);
    } else {
      char *verify_source[] = {CLI, "check", src, NULL};
      verify(!run(verify_source) && !*err && !strcmp(out, "ok\n"), src, "trace literal", "accepted");
    }
    need(!unlink(src), "remove trace guest input");
  }
  for (i = 84; i <= 86; i += 2) {
    write_trace(bytes, i);
    verify(run(check) == 1 && !*out && strstr(err, "K_TRACE_SIZE: snapshot: 4:1:"),
           sample, "trace size", "exact size");
  }
  need(!unlink(dst), "remove trace");
}

/* Exercise the largest source and the dependent law in the guest.
   The last row has 63 bytes. The first has none unless all are full. */
static void reference_source(FILE *f, int full) {
  unsigned i, j;
  fputs("def refBase : Codebase := codebase \"https://github.com/a/x\"\n"
        "def refIssues : Issues refBase := issuesOf refBase\n"
        "def directory : IssueTable refIssues 32 63 := tableOf refIssues 32 63 \""
        TABLE_PREFIX "203f", f);
  for (i = 0; i < 32; i++) {
    unsigned n = !full && i < 31 ? 2*i : 63;
    fprintf(f, "%04x%02x", 257+13*i, n);
    for (j = 0; j < n; j++) fprintf(f, "%02x", (i*63+j)%256);
  }
  fputs("\"\ndef referenceLaw : (input : Address directory) ->\n"
        "  Path (Prod (Output input) (Prod (State input) (Trace input)))\n"
        "    (pair (outputOf (runTrace input)) (pair (finalOf (runTrace input)) (runTrace input)))\n"
        "    (pair (outputOf (recordTrace input)) (pair (halted input) (recordTrace input)))\n"
        "  := fun request => refl\n", f);
}

static void reference_cases(void) {
  char *check[] = {CLI, "check", src, NULL};
  char token[16];
  char *emit[] = {CLI, "trace", src, "directory", token, NULL};
  unsigned i, j;
  int full;
  FILE *f;
  for (full = 0; full <= 1; full++) {
    f = fopen(src, "wb");
    need(f != NULL, "reference source");
    reference_source(f, full);
    need(!ferror(f) && !fclose(f), "reference source write");
    verify(!run(check) && !*err && !strcmp(out, "ok\n"), src, "reference", "32 addresses");
    value(src, "referenceLaw", NULL, NULL, NULL, "refl 32 addresses\n");
    for (i = 0; i < 32; i++) {
      unsigned l = !full && i < 31 ? 2*i : 63;
      const unsigned char *p = (const unsigned char *)out;
      int ok;
      snprintf(token, sizeof token, "%u", 257+13*i);
      ok = !run(emit) && !*err && output_size == 557 && p[45] == l;
      for (j = 0; ok && j <= l; j++) {
        const unsigned char *row = p+109+7*j;
        unsigned symbol = j == l ? 256 : (i*63+j)%256;
        unsigned input = j ? (i*63+j-1)%256 : 257+13*i;
        ok = row[0] == i && row[1] == j && 256u*row[2]+row[3] == input &&
             256u*row[4]+row[5] == symbol && row[6] == (j == l) &&
             (j == l || p[46+j] == symbol);
      }
      verify(ok, src, token, "all predicted bytes and halt");
    }
    need(!unlink(src), "remove reference input");
  }
  f = fopen(src, "wb");
  need(f != NULL, "work refusal");
  reference_source(f, 1);
  for (i = 0; i < 100; i++) {
    fprintf(f, "def extra%u : IssueTable refIssues 32 63 := tableOf refIssues 32 63 \""
            TABLE_PREFIX "203f", i);
    for (j = 0; j < 32; j++) fprintf(f, "%04x00", 257+j);
    fputs("\"\n", f);
  }
  need(!ferror(f) && !fclose(f), "work refusal write");
  refused(src, "K_BOUND");
  verify(strstr(previous, "kernel work limit") != NULL, src, "work limit", "preflight");
  blocked_trace(src, "directory");
  need(!unlink(src), "remove work refusal");
}

static void lookup_output_limits(void) {
  unsigned i, doc;
  for (doc = 0; doc < 2; doc++) {
    FILE *f = fopen(src, "wb");
    need(f != NULL, "lookup size limits");
    fputs("def r : Codebase := codebase \"https://github.com/a/x\"\n"
          "def c : Issues r := issuesOf r\n"
          "def t : IssueTable c 1 63 := tableOf c 1 63 \"" TABLE_PREFIX "013f010100\"\n"
          "def key : Address t := address t 257\n"
          "def h : Trace key := runTrace key\n", f);
    if (doc) {
      for (i = 0; i < 300; i++) fprintf(f, "def bytes%u : Trace key := h\n", i);
    } else {
      fputs("def bad : Path (Prod (Trace key) (Trace key)) (pair h h) (pair h h) := refl\n", f);
    }
    need(!ferror(f) && !fclose(f), "write size limit source");
    refused(src, "K_BOUND");
    verify(strstr(previous, doc ? "kernel document is too large" : "kernel normal form is too large") != NULL,
           src, "lookup output limits", "bounded reports");
    blocked_trace(src, "t");
    need(!unlink(src), "remove size limit input");
  }
}

static void lookup_cli(void) {
  char *files[] = {"examples/lookup.lang", "test/lookup/laws.lang",
                   "test/lookup/transport.lang", "test/store/lookup.lang"};
  unsigned i, start = cases, bad = failures, n = refusals;
  for (i = 0; i < sizeof files / sizeof *files; i++) {
    char *cmd[] = {CLI, "check", files[i], NULL};
    verify(!run(cmd) && !*err && !strcmp(out, "ok\n"), files[i], "check", "ok");
    cmd[1] = "build";
    verify(!run(cmd) && !*err && strstr(out, "\"petition-kernel\":1"),
           files[i], "build", "checked lookup judgments");
    if (!i)
      verify(strstr(out, "IssueTable https://github.com/acme/shop/issues 3 4") &&
             strstr(out, "Path (Prod (Output addr) (Prod (State addr) (Trace addr)))"),
             files[i], "types", "table and dependent address family");
  }
  value(files[0], "binaryOutput", NULL, NULL, NULL, "output 00ff stop\n");
  value(files[0], "fullOutput", NULL, NULL, NULL, "output 007f80ff stop\n");
  value(files[0], "lookupLaw", NULL, NULL, NULL, "refl 3 addresses\n");
  value(files[1], "immediate", NULL, NULL, NULL, "refl 1 address\n");
  value(files[1], "terminal", NULL, NULL, NULL, "halted 65534 2 255\n");
  lookup_refusals();
  trace_files();
  reference_cases();
  lookup_output_limits();
  printf("S6 %u commands, %u refusal fixtures, %u failures\n",
         cases - start, refusals - n, failures - bad);
}

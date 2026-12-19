#include "tools/internal.h"
#include "kernel/kernel.h"

/* These are edits to try. Only another check can accept an edit. */
static const char *hint(const char *code) {
  static const struct { const char *code, *text; } fixes[] = {
    {"IO", "Check that the input path names a readable file."},
    {"IO_SIZE", "Reduce the input to at most 1048576 bytes."},
    {"LEX_CHAR", "Use a valid source token. Quoted bytes require the kernel profile."},
    {"LEX_QUOTE", "Close the byte slice with a double quote."},
    {"LEX_NAT_RANGE", "Use a decimal from 0 through 18446744073709551615."},
    {"PARSE_EXPECT", "Supply the expected token. Use def name : type := term."},
    {"DECL_LIMIT", "Keep at most 4096 declarations in one source."},
    {"REFUSE_NAME", "Choose a fresh name outside the domain and the reserved words."},
    {"NAME_UNKNOWN", "Check the spelling or put the definition before its use."},
    {"REFUSE_AXIOM", "Replace the axiom with a definition and a checked proof."},
    {"REFUSE_DATA", "Use an existing family from the embedded domain."},
    {"REFUSE_REC", "Remove recursion. Use a bounded fold in the kit."},
    {"TYPE_REFL", "Reduce both sides of Eq and check that the results agree."},
    {"TYPE_ARITY", "Supply the required number of arguments in declaration order."},
    {"TYPE_NOT_FUNCTION", "Apply only a term with a function type."},
    {"TYPE_INFER", "Give the binder or a separate definition an explicit type."},
    {"TYPE_MISMATCH", "Compare the declared type and its indices with the inferred type."},
    {"TYPE_UNIVERSE", "Check the universe levels on both sides of the judgment."},
    {"K_ENDPOINT", "Check the two endpoints of the line at 0 and 1."},
    {"K_TYPE", "Match the full indexed type. Use PathP when the family varies."},
    {"K_FORM", "Keep kernel and kit declarations in separate files. Check the type head."},
    {"K_ARITY", "Check the number and order of the kernel arguments."},
    {"K_BINDER", "Use a fresh binder of the required shape in the local context."},
    {"K_SCOPE", "Bind the name in this scope or move its definition before use."},
    {"K_LINK", "Check the local link spelling, collection kind and repository index."},
    {"K_TABLE", "Check the PIT1 frame, collection, row count and payload bound."},
    {"K_INDEX", "Use the value at the required index and check the finite bounds."},
    {"K_DIMENSION", "Use a bound dimension in the correct interval."},
    {"K_EQUIV", "Give a bijection between the two labelled fibres."},
    {"K_SECTION", "Check each value against transport along its section."},
    {"K_TRANSPORT", "Check the source fibre, target fibre and transport path."},
    {"K_UNIVERSE", "Use a universe level supported by the finite kernel."},
    {"K_FACE", "Check the face conditions and agreement on overlaps."},
    {"K_FILL", "Check the starting value and all sides of the filling problem."},
    {"K_ERASE", "Show that the result is independent of the erased witness."},
    {"K_TRUNC", "Check the motive and the allowed elimination from truncation."},
    {"K_TWIST", "Check both execution coordinates and the twist equations."},
    {"K_LAW", "Check each quantified case and both sides of the law."},
    {"K_ACTION", "Check the unit and composition laws for the action."},
    {"K_MONOID", "Check the unit, products and associativity of the finite table."},
    {"K_VIEW", "Check the observation indices and the declared classes."},
    {"K_DESCENT", "Give equal observations on equivalent inputs."},
    {"K_EXCHANGE", "Check both orders of the actions under the twist."},
    {"EVAL_OVERFLOW", "Bound the operands for every input or use closed values."},
    {"SAFETY_ITER", "Give the iteration a fixed finite bound."},
    {"SAFETY_BOUND", "Expose a bound for every input or specialize the call."},
    {"SAFETY_STEPS", "Reduce the iteration count or the cost of each step."},
    {"FMT_SIZE", "Split the source so its canonical text fits in 1048576 bytes."},
    {"FMT_RECHECK", "Keep the input and report the failed format check."},
    {"OOM", "Reduce the size of the terms and the number of declarations."},
  };
  size_t i;
  for (i = 0; i < sizeof fixes / sizeof *fixes; i++)
    if (!strcmp(code,fixes[i].code)) return fixes[i].text;
  if (!strncmp(code,"JSON_",5) || !strcmp(code,"EVAL_PRINT"))
    return "Reduce the size or depth of the checked output.";
  if (!strncmp(code,"EVAL_",5) || !strcmp(code,"K_BOUND") ||
      !strcmp(code,"PARSE_DEPTH") || !strcmp(code,"CHECK_DEPTH"))
    return "Reduce nesting or separate large terms into smaller definitions.";
  return "Isolate the reported declaration and check it with its dependencies.";
}

typedef struct {
  const char *profile;
  size_t parsed, typed, laws;
} Counts;

/* The legacy reader puts PATH:LINE:COL in its message. Keep that
   on stderr and move the position to fields in the portable report. */
static const char *message(const Diag *d, const char *path, int *line, int *col) {
  size_t n;
  const char *s = d->msg;
  int row, column, used = 0;
  *line = d->line ? d->line : d->input_line;
  *col = d->line ? d->col : d->input_col;
  if (!d->input_line) return s;
  n = strlen(path);
  if (n < sizeof d->msg && !strncmp(s,path,n) && s[n] == ':' &&
      sscanf(s+n+1,"%d:%d: %n",&row,&column,&used) == 2 && used > 0) {
    *line = row;
    *col = column;
    return s+n+1+used;
  }
  return s;
}

static void fault(Buffer *b, const Diag *d, const char *path) {
  int line, col;
  const char *detail = message(d,path,&line,&col);
  append_text(b,"{\"code\":");
  json_text(b,d->code);
  append_text(b,",\"def\":");
  if (strcmp(d->def,"-")) json_text(b,d->def);
  else append_text(b,"null");
  append_text(b,",\"line\":");
  append_number(b,line);
  append_text(b,",\"col\":");
  append_number(b,col);
  append_text(b,",\"message\":");
  json_text(b,detail);
  append_text(b,",\"hint\":");
  json_text(b,hint(d->code));
  if (d->domain_line) {
    append_text(b,",\"domain\":{\"line\":");
    append_number(b,d->domain_line);
    append_text(b,",\"col\":");
    append_number(b,d->domain_col);
    append_text(b,"}");
  }
  append_text(b,"}");
}

static void report(const Counts *c, const Diag *d, const char *path, GuestReply *reply) {
  /* Even six bytes per byte in the two diagnostic fields fit. */
  Buffer b = {reply->report,0,sizeof reply->report,0};
  append_text(&b,"{\"schema\":\"petition-check-v1\",\"ok\":");
  append_text(&b,d->set ? "false" : "true");
  append_text(&b,",\"profile\":");
  if (c->profile) json_text(&b,c->profile);
  else append_text(&b,"null");
  append_text(&b,",\"counts\":{\"parsed\":");
  append_number(&b,c->parsed);
  append_text(&b,",\"typed\":");
  append_number(&b,c->typed);
  append_text(&b,",\"laws_discharged\":");
  append_number(&b,c->laws);
  append_text(&b,"},\"diagnostics\":[");
  if (d->set) fault(&b,d,path);
  append_text(&b,"]}\n");
  reply->data = b.data;
  reply->size = b.used;
}

static int inspect(Arena *arena, const char *path, const char *text, size_t len,
                   int format, Diag *d, GuestReply *reply, Counts *counts) {
  DeclList decls;
  TokenList tokens = {NULL,0};
  Machine m;
  size_t i;
  int loaded, checked;
  if (d->set) return 2;
  loaded = front_tokens(arena,path,text,len,&decls,&tokens,d);
  for (i = 0; i < decls.count; i++) {
    const Decl *decl = &decls.items[i];
    if (decl->origin != ORIGIN_PROGRAM) continue;
    if (tokens.items && !counts->profile)
      counts->profile = kernel_type_head(decl->type) ? "kernel" : "kit";
    if (decl->kind == DECL_DEF) counts->parsed++;
  }
  if (!loaded) return 1;
  if (!counts->profile) counts->profile = "kit";
  checked = check_program(arena,&decls,&m,d);
  for (i = 0; i < m.def_count; i++)
    if (m.defs[i].origin == ORIGIN_PROGRAM) counts->typed++;
  counts->laws = m.laws_discharged;
  if (!checked || d->set) return 1;
  if (format && !guest_format(arena,text,&tokens,&decls,&m,d,reply)) return 1;
  return 0;
}

int guest_reply(Arena *arena, const char *path, const char *text, size_t len,
                int format, Diag *diag, GuestReply *reply) {
  Counts counts = {NULL,0,0,0};
  int status = inspect(arena,path,text,len,format,diag,reply,&counts);
  if (status && !diag->set)
    diag_fail(diag,"INTERNAL",NULL,"the guest check did not finish");
  if (!format || status) report(&counts,diag,path,reply);
  return status;
}

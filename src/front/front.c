#include "front/front.h"
#include "kernel/kernel.h"

static int load_one(Arena *arena, const char *source, Origin origin, const char *text,
                    size_t len, DeclList *out, TokenList *tokens, Diag *diag) {
  TokenList toks;
  size_t first = out->count, i;
  if (!lex_source(arena, source, text, len, &toks, diag)) return 0;
  if (!parse_source(arena, source, origin, &toks, out, diag)) return 0;
  if (tokens) *tokens = toks;
  /* The first declaration selects the profile. Quoted bytes have
     no token in the kit or its embedded domain. The lexer and the
     parser run first, so their refusals come before this one. */
  if (origin == ORIGIN_PROGRAM && first < out->count &&
      kernel_type_head(out->items[first].type)) return 1;
  for (i = 0; i < toks.count; i++) {
    const Token *t = &toks.items[i];
    if (t->kind == TOK_BYTES) {
      diag_fail(diag, "LEX_CHAR", NULL, "%s:%d:%d: unexpected byte 0x22",
                source, t->line, t->col);
      diag->input_line = t->line;
      diag->input_col = t->col;
      diag->input_width = 1;
      return 0;
    }
  }
  return 1;
}

int front_load(Arena *arena, const char *source, const char *text, size_t len, DeclList *out, Diag *diag) {
  return front_tokens(arena, source, text, len, out, NULL, diag);
}

int front_tokens(Arena *arena, const char *source, const char *text, size_t len,
                 DeclList *out, TokenList *tokens, Diag *diag) {
  out->items = NULL;
  out->count = 0;
  out->cap = 0;
  if (len > SOURCE_MAX_BYTES || domain_source_len > SOURCE_MAX_BYTES)
    return diag_fail(diag, "IO_SIZE", NULL, "each input must fit in %zu bytes", SOURCE_MAX_BYTES);
  return load_one(arena, "domain/domain.lang", ORIGIN_DOMAIN, (const char *)domain_source, domain_source_len, out, NULL, diag)
      && load_one(arena, source, ORIGIN_PROGRAM, text, len, out, tokens, diag);
}

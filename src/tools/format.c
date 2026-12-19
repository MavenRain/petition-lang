#include "tools/internal.h"

typedef enum { TERM, FUNCTION, ARGUMENT } Position;

static void print_term(Buffer *out, const Term *t, Position where);

static void binder(Buffer *out, const Term *t) {
  if (!t->left) {
    append_text(out,t->name);
    return;
  }
  append_text(out,"(");
  append_text(out,t->name);
  append_text(out," : ");
  print_term(out,t->left,TERM);
  append_text(out,")");
}

/* The parser expands a group of binders. Print each annotation once
   per name, independent of how the source grouped the names. */
static void print_term(Buffer *out, const Term *t, Position where) {
  int paren;
  if (out->failed) return;
  paren = (where == ARGUMENT && t->kind == TERM_APP) ||
          (where != TERM && (t->kind == TERM_LAM || t->kind == TERM_PI ||
                             t->kind == TERM_SIGMA));
  if (paren) append_text(out,"(");
  switch (t->kind) {
  case TERM_VAR:
    append_text(out,t->name);
    break;
  case TERM_UNIV:
    append_text(out,"Type ");
    append_number(out,t->nat);
    break;
  case TERM_NAT:
    append_number(out,t->nat);
    break;
  case TERM_BYTES:
    append_text(out,"\"");
    append_bytes(out,(const char *)t->literal.data,t->literal.size);
    append_text(out,"\"");
    break;
  case TERM_APP:
    print_term(out,t->left,FUNCTION);
    append_text(out," ");
    print_term(out,t->right,ARGUMENT);
    break;
  case TERM_LAM:
    append_text(out,"fun");
    do {
      append_text(out," ");
      binder(out,t);
      t = t->right;
    } while (t->kind == TERM_LAM && !out->failed);
    append_text(out," => ");
    print_term(out,t,TERM);
    break;
  case TERM_PI:
  case TERM_SIGMA:
    if (t->name) binder(out,t);
    else print_term(out,t->left,FUNCTION);
    append_text(out,t->kind == TERM_PI ? " -> " : " * ");
    print_term(out,t->right,TERM);
    break;
  }
  if (paren) append_text(out,")");
}

static void definition(Buffer *out, const Decl *d) {
  append_text(out,"def ");
  append_text(out,d->name);
  append_text(out," : ");
  print_term(out,d->type,TERM);
  append_text(out," := ");
  print_term(out,d->body,TERM);
  append_text(out,"\n");
}

/* Only spaces and line comments occur between tokens. In particular
   the scan never visits a quoted byte, even an LF or a pair of '-'. */
static void comments(Buffer *out, const char *p, const char *end) {
  while (p < end) {
    const char *start, *stop;
    if (*p != '-') {
      p++;
      continue;
    }
    start = p;
    while (p < end && *p != '\n') p++;
    stop = p;
    while (stop > start && (stop[-1] == '\r' || stop[-1] == ' ' || stop[-1] == '\t'))
      stop--;
    append_bytes(out,start,(size_t)(stop-start));
    append_text(out,"\n");
  }
}

static int same_name(const char *a, const char *b) {
  return a && b ? !strcmp(a,b) : a == b;
}

/* Ignore source positions and sharing. Compare even the proof terms
   and the bytes that evaluation or a display report can discard. */
static int same_term(const Term *a, const Term *b) {
  if (!a || !b) return a == b;
  if (a->kind != b->kind || a->nat != b->nat || !same_name(a->name,b->name))
    return 0;
  if (a->kind == TERM_BYTES &&
      (a->literal.size != b->literal.size ||
       memcmp(a->literal.data,b->literal.data,a->literal.size))) return 0;
  return same_term(a->left,b->left) && same_term(a->right,b->right);
}

static int recheck(Arena *arena, const DeclList *before, const Machine *original,
                   const Buffer *text) {
  Diag d;
  DeclList after;
  Machine checked;
  size_t i;
  diag_init(&d);
  if (!front_load(arena,"<formatted>",text->data,text->used,&after,&d) ||
      before->count != after.count) return 0;
  for (i = 0; i < after.count; i++) {
    const Decl *a = &before->items[i], *b = &after.items[i];
    if (a->origin != b->origin) return 0;
    if (a->origin == ORIGIN_DOMAIN) continue;
    if (b->kind != DECL_DEF || b->is_rec || strcmp(a->name,b->name) ||
        !same_term(a->type,b->type) || !same_term(a->body,b->body)) return 0;
  }
  return check_program(arena,&after,&checked,&d) && !d.set &&
         checked.def_count == original->def_count &&
         checked.laws_discharged == original->laws_discharged &&
         checked.document_len == original->document_len &&
         !memcmp(checked.document,original->document,checked.document_len);
}

int guest_format(Arena *arena, const char *text, const TokenList *tokens,
                 const DeclList *decls, const Machine *machine, Diag *diag,
                 GuestReply *reply) {
  Buffer out = {arena_alloc(arena,SOURCE_MAX_BYTES),0,SOURCE_MAX_BYTES,0};
  size_t i, which = 0;
  const char *gap = text;
  Arena second;
  int valid;
  if (!out.data) return diag_fail(diag,"OOM",NULL,"no space for formatted text");
  while (which < decls->count && decls->items[which].origin == ORIGIN_DOMAIN) which++;
  for (i = 0; i < tokens->count && !out.failed; i++) {
    const Token *token = &tokens->items[i];
    comments(&out,gap,token->text);
    if (token->kind == TOK_KW_DEF) {
      if (which >= decls->count)
        return diag_fail(diag,"FMT_RECHECK",NULL,"unexpected definition token");
      definition(&out,&decls->items[which++]);
    }
    gap = token->text + token->len;
  }
  if (out.failed)
    return diag_fail(diag,"FMT_SIZE",NULL,"canonical source exceeds %zu bytes",SOURCE_MAX_BYTES);
  arena_init(&second,GUEST_ARENA_LIMIT);
  valid = which == decls->count && recheck(&second,decls,machine,&out);
  arena_release(&second);
  if (!valid)
    return diag_fail(diag,"FMT_RECHECK",NULL,"the canonical source failed its independent recheck");
  reply->data = out.data;
  reply->size = out.used;
  return 1;
}

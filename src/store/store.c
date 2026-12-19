/* Nothing leaves the transaction until every check and COMMIT succeed. */
#include "store/internal.h"

int fault(Store *s, const char *code, const char *cause) {
  Slot *a = s->focus && s->slots ? &s->slots[s->focus] : NULL;
  diag_fail(&s->diag, code, a ? a->decl.name : s->request, "%s", cause);
  if (a) diag_at(&s->diag, a->decl.line, a->decl.col);
  return 0;
}

int invalid(Store *s) {
  return fault(s, "STORE_CORRUPT", "the stored record and its relations disagree");
}

void *space(Store *s, size_t size) {
  void *p = arena_alloc(&s->arena, size);
  if (!p) fault(s, "OOM", "the store arena is full");
  return p;
}

static const char *hint(const char *code) {
  if (!strcmp(code, "STORE_NAME") || !strcmp(code, "REFUSE_NAME"))
    return "use a unique nonreserved name of at most 63 bytes";
  if (!strcmp(code, "STORE_VERSION")) return "use a compatible database and domain";
  if (!strcmp(code, "STORE_COLLISION") || !strcmp(code, "STORE_CORRUPT"))
    return "keep the original file and verify a known good copy";
  if (!strcmp(code, "STORE_SQL")) return "check the file, available space and other readers or writers";
  if (!strcmp(code, "STORE_TARGET")) return "certify this exact issue table before a target request";
  if (!strcmp(code, "STORE_ROUTE")) return "bind this exact slot and base to its own route";
  if (!strncmp(code, "G_", 2)) return "check the base, profile 1 layout and complete ordered routes";
  if (!strncmp(code, "W_", 2)) return "check the exact program, weights and complete certificate";
  if (!strcmp(code, "K_LINK")) return "check the exact host, name bytes, length and repository";
  if (!strcmp(code, "K_TABLE") || !strcmp(code, "K_TABLE_INDEX") || !strcmp(code, "K_RECORD"))
    return "check the indexed issues URL, table bounds and row layout";
  if (!strcmp(code, "K_TOKEN")) return "check the distinct token map and selected address";
  if (!strncmp(code, "K_TRACE_", 8) || !strcmp(code, "K_OUTPUT") ||
      !strcmp(code, "K_STOP") || !strcmp(code, "K_FEEDBACK") || !strcmp(code, "K_PADDING"))
    return "check the trace against the selected record and halt";
  if (!strcmp(code, "STORE_CONTRACT")) return "keep the subject and satisfy the contract";
  if (!strcmp(code, "STORE_TEST")) return "satisfy the test on the proposed input";
  if (!strcmp(code, "REFUSE_REC")) return "refer to an earlier slot";
  if (!strncmp(code, "EVAL_", 5) || !strncmp(code, "SAFETY_", 7))
    return "bound each intermediate over the complete input type";
  if (!strncmp(code, "K_", 2) || !strcmp(code, "TYPE_REFL") || !strcmp(code, "STORE_PROOF"))
    return "check the exact family, proof and endpoints";
  if (!strncmp(code, "TYPE_", 5)) return "check the declared type and its resolved indices";
  return "check the command, input and referenced definitions";
}

static void report(Store *s, FILE *err) {
  Diag *d = &s->diag;
  int ids[STORE_SLOTS], n = 0, id = s->focus;
  int l = d->line, c = d->col;
  int width = 1;
  const char *file = s->source;
  if (!d->set) invalid(s);
  if (!l && d->input_line) {
    l = d->input_line;
    c = d->input_col;
    if (d->input_width) width = d->input_width;
  }
  if (id && s->slots) {
    Slot *a = &s->slots[id];
    file = a->source;
    if (!l) {
      l = a->decl.line;
      c = a->decl.col;
    }
    width = token_width(a, l, c);
    while (id && n < STORE_SLOTS) {
      ids[n++] = id;
      id = s->slots[id].parent;
    }
  }
  if (l <= 0) l = 1;
  if (c <= 0 || c > (int)SOURCE_MAX_BYTES+1) c = 1;
  fprintf(err, "langc: %s: %s: %d:%d-%d:%d: %s", d->code, d->def, l, c, l, c+width, d->msg);
  if (file) fprintf(err, " source=%s", file);
  if (d->domain_line) fprintf(err, " domain=%d:%d", d->domain_line, d->domain_col);
  fputs(" path=", err);
  if (!n) fputs(d->def, err);
  while (n) {
    const char *name = s->slots[ids[--n]].decl.name;
    fprintf(err, "%s%s", name ? name : "-", n ? " -> " : "");
  }
  fprintf(err, " hint=%s\n", hint(d->code));
}

static int matches(const Slot *a, const Slot *b) {
  const Record *r = a->affected ? &a->now : &a->old;
  const Record *t = &b->old;
  Ref *x = r->first, *y = t->first;
  if (a->profile != b->profile || a->role != b->role || a->subject != b->subject ||
      a->proof != b->proof || strcmp(a->decl.name, b->decl.name) ||
      strcmp(a->source, b->source) || a->decl.line != b->decl.line || a->decl.col != b->decl.col ||
      r->bytes.size != t->bytes.size || memcmp(r->bytes.p, t->bytes.p, t->bytes.size) ||
      r->sites.size != t->sites.size || memcmp(r->sites.p, t->sites.p, t->sites.size)) return 0;
  for (; x && y; x = x->next, y = y->next)
    if (x->target != y->target || x->in_type != y->in_type) return 0;
  return !x && !y;
}

static int replay(Store *s) {
  Slot *expected = s->slots;
  int n = s->count, i;
  int ok = start_context(s) && load_rows(s);
  if (ok && s->count != n) ok = invalid(s);
  for (i = 1; ok && i <= n; i++) {
    s->focus = i;
    if (!matches(&expected[i], &s->slots[i])) ok = invalid(s);
  }
  if (ok) ok = check_all(s);
  if (!ok && s->focus <= n) s->slots = expected;
  return ok;
}

static int file_command(const char *name) {
  return !strcmp(name,"gguf") || !strcmp(name,"bind-gguf") || !strcmp(name,"check-gguf");
}

static int action(Store *s, int count, char **args, int edit) {
  if (!open_schema(s, !strcmp(args[0], "add")) || !start_context(s)) return 0;
  if (!strcmp(args[0], "rename")) return rename_binding(s, args[1], args[2]);
  if (!load_rows(s)) return 0;
  if (edit) {
    if (!propose(s, count, args) || !write_rows(s) || !replay(s)) return 0;
    s->focus = s->root;
    return 1;
  }
  if (!strcmp(args[0], "query")) return query_store(s, args[1], args[2]);
  if (file_command(args[0])) return route_command(s,count,args);
  if (!strcmp(args[0], "target") || !strcmp(args[0], "certificate") ||
      !strcmp(args[0], "certify")) return target_command(s, count, args);
  return check_all(s);
}

static int usage(int count, char **args) {
  if (!count) return 1;
  if (file_command(args[0])) return 0;
  if (!strcmp(args[0], "add")) return count < 2;
  if (!strcmp(args[0], "certify")) return count != 2 && count != 4;
  if (!strcmp(args[0], "update") || !strcmp(args[0], "target") ||
      !strcmp(args[0], "certificate")) return count != 2;
  if (!strcmp(args[0], "query") || !strcmp(args[0], "rename")) return count != 3;
  return strcmp(args[0], "verify") || count != 1;
}

int store_run(sqlite3 *db, int count, char **args, FILE *out, FILE *err) {
  Store s = {0};
  int edit, writer, ok;
  if (usage(count, args)) {
    fputs("usage: langc --db FILE add|update|rename|query|verify|certify|target|certificate|"
          "bind-gguf|gguf|check-gguf [ARGS...]\n", err);
    return 2;
  }
  if (!sqlite3_get_autocommit(db)) {
    fputs("langc: STORE_SQL: -: an open connection must be idle\n", err);
    return 1;
  }
  s.db = db;
  arena_init(&s.arena, (size_t)1 << 30);
  edit = !strcmp(args[0], "add") || !strcmp(args[0], "update");
  writer = edit || !strcmp(args[0], "rename") || !strcmp(args[0], "certify") ||
           !strcmp(args[0], "bind-gguf");
  ok = execute(&s, "PRAGMA foreign_keys=ON;PRAGMA trusted_schema=OFF") &&
       execute(&s, writer ? "BEGIN IMMEDIATE" : "BEGIN") &&
       action(&s, count, args, edit) && execute(&s, "COMMIT");
  if (s.pending) {
    if (ok) ok = publish_routes(&s);
    else gguf_cancel(s.pending);
  }
  if (!ok) {
    if (!sqlite3_get_autocommit(db)) execute(&s, "ROLLBACK");
    report(&s, err);
  } else if (edit) {
    Counts *c = &s.counts;
    fprintf(out, "ok affected=%u types_reused=%u bodies_checked=%u tests=%u contracts=%u proofs=%u slots=%d\n",
            c->affected, c->types_kept, c->bodies_checked, c->tests, c->contracts, c->proofs, s.count);
  } else if (s.binary) {
    if (fwrite(s.binary, 1, s.binary_size, out) != s.binary_size || fflush(out)) {
      fputs("langc: IO: -: cannot write the checked output\n", err);
      arena_release(&s.arena);
      return 2;
    }
  } else if (s.answer) fputs(s.answer, out);
  else if (!s.pending) fputs("ok\n", out);
  arena_release(&s.arena);
  return ok ? 0 : 1;
}

int store_main(const char *path, int count, char **args) {
  sqlite3 *db = NULL;
  int flags = SQLITE_OPEN_READONLY;
  int status;
  if (usage(count, args)) {
    fputs("usage: langc --db FILE add|update|rename|query|verify|certify|target|certificate|"
          "bind-gguf|gguf|check-gguf [ARGS...]\n", stderr);
    return 2;
  }
  if (!strcmp(args[0], "add")) flags = SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE;
  if (!strcmp(args[0], "update") || !strcmp(args[0], "rename") ||
      !strcmp(args[0], "certify") || !strcmp(args[0],"bind-gguf")) flags = SQLITE_OPEN_READWRITE;
  if (file_command(args[0])) {
    if (!gguf_regular(path)) {
      fputs("langc: STORE_OPEN: -: use a regular store file\n",stderr);
      return 2;
    }
    flags |= SQLITE_OPEN_NOFOLLOW;
  }
  if (!*path || !strcmp(path, ":memory:") ||
      sqlite3_open_v2(path, &db, flags, NULL) != SQLITE_OK) {
    fprintf(stderr, "langc: STORE_OPEN: -: cannot open %s\n", path);
    sqlite3_close(db);
    return 2;
  }
  sqlite3_limit(db, SQLITE_LIMIT_LENGTH, 32 << 20);
  status = store_run(db, count, args, stdout, stderr);
  if (sqlite3_close(db) != SQLITE_OK) {
    fputs("langc: STORE_SQL: -: could not close the database\n", stderr);
    return 2;
  }
  return status;
}

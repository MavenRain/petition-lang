/* One ordered context per profile. Only global slots cross a transaction. */
#include "store/internal.h"
#include "json.h"

#define NAME_TABLE (2*STORE_SLOTS)

static unsigned bucket(Store *s, const char *name) {
  unsigned i = 0;
  const unsigned char *p = (const unsigned char *)name;
  while (*p) i = i*31u + *p++;
  i %= NAME_TABLE;
  while (s->names[i] && strcmp(name, s->slots[s->names[i]].decl.name))
    i = (i+1) % NAME_TABLE;
  return i;
}

int name_slot(Store *s, const char *name) {
  return s->names[bucket(s, name)];
}

int valid_name(Store *s, Profile p, const char *name) {
  TokenList tok;
  Diag check;
  size_t n = strlen(name);
  diag_init(&check);
  return n && n <= NAME_LIMIT &&
         lex_source(&s->arena, "binding", name, n, &tok, &check) &&
         tok.count == 2 && tok.items[0].kind == TOK_IDENT && tok.items[0].len == n &&
         !name_owner(&s->domain, name) &&
         !(p == KIT ? kernel_reserved_in_kit(name) : kernel_reserved(name));
}

int register_slot(Store *s, Slot *slot) {
  unsigned i = bucket(s, slot->decl.name);
  if (s->names[i] || !valid_name(s, slot->profile, slot->decl.name))
    return fault(s, slot->edit ? "REFUSE_NAME" : "STORE_CORRUPT",
                 "use a fresh identifier in this profile");
  s->names[i] = slot->id;
  return 1;
}

int start_context(Store *s) {
  s->focus = s->count = 0;
  s->slots = space(s, (STORE_SLOTS+1) * sizeof *s->slots);
  s->names = space(s, NAME_TABLE * sizeof *s->names);
  memset(s->nodes, 0, sizeof s->nodes);
  return s->slots && s->names &&
         front_load(&s->arena, "store", "", 0, &s->prefix, &s->diag) &&
         check_program(&s->arena, &s->prefix, &s->domain, &s->diag);
}

static const char *head(const Decl *d) {
  const Term *t = d->type;
  while (t->kind == TERM_APP) t = t->left;
  return t->kind == TERM_VAR ? t->name : "";
}

static int refers(const Record *r, int target) {
  Ref *e;
  for (e = r->first; e; e = e->next)
    if (e->target == target) return 1;
  return 0;
}

static int obligation(Store *s, Slot *slot, const DefInfo *d, int edit) {
  const char *h = head(&slot->decl);
  int proof = slot->profile == KIT ? val_is(d->type, OP_EQ) :
              !strcmp(h, "Path") || !strcmp(h, "PathP") || !strcmp(h, "TwistLaw") ||
              kernel_link_law(slot->decl.type) || kernel_address_law(slot->decl.type);
  int holds = proof || (slot->profile == KIT && val_is(d->type, OP_FLAG) &&
                         val_is(d->value, OP_FLAG_YES));
  if (!edit && proof != slot->proof) return invalid(s);
  if (slot->proof && !proof)
    return fault(s, "STORE_PROOF", "keep the proof obligation");
  slot->proof = proof;
  if (slot->role == TEST && !holds)
    return fault(s, "STORE_TEST", "the test needs a proof or flagYes");
  if (slot->role == CONTRACT &&
      (!holds || !refers(edit ? &slot->now : &slot->old, slot->subject)))
    return fault(s, "STORE_CONTRACT", "prove the specification and keep its subject");
  if (edit && slot->affected) {
    s->counts.affected++;
    s->counts.tests += slot->role == TEST;
    s->counts.contracts += slot->role == CONTRACT;
    s->counts.proofs += proof;
  }
  return 1;
}

/* Every changed reference points back to an earlier record. One forward
   sweep computes the entire reverse closure and a path to each root. */
static int resolve(Store *s, Slot *slot, Recheck *plan, unsigned index) {
  Ref *e;
  Record *a = &slot->old, *b = &slot->now;
  if (!encode(s, slot)) return 0;
  slot->affected = slot->edit;
  for (e = b->first; e && !slot->affected; e = e->next) {
    if (s->slots[e->target].affected) {
      slot->affected = 1;
      slot->parent = e->target;
    }
  }
  if (index >= plan->old->def_count) return 1;
  if (!strcmp(a->hex, b->hex) &&
      (a->bytes.size != b->bytes.size || memcmp(a->bytes.p, b->bytes.p, a->bytes.size)))
    return fault(s, "STORE_COLLISION", "a content key has two different records");
  if (!slot->affected) {
    if (strcmp(a->hex, b->hex)) return invalid(s);
    plan->use[index] = KEEP_BOTH;
  } else if (same_type(slot) && strcmp(head(&slot->decl), "TwistLaw") &&
             !kernel_case_law(slot->decl.type) && !kernel_link_law(slot->decl.type) &&
             !kernel_address_law(slot->decl.type)) {
    plan->use[index] = KEEP_TYPE;
  }
  return 1;
}

static int check_profile(Store *s, Profile p, Machine *m, const Machine *prior) {
  DeclList ds = s->prefix;
  Recheck plan = {0};
  unsigned index = s->domain.def_count;
  size_t margin = 0;
  int i;
  ds.cap = ds.count + PROFILE_SLOTS;
  ds.items = space(s, ds.cap * sizeof *ds.items);
  if (!ds.items) return 0;
  memcpy(ds.items, s->prefix.items, ds.count * sizeof *ds.items);
  if (prior) {
    plan.old = prior;
    plan.use = space(s, (prior->def_count+1) * sizeof *plan.use);
    if (!plan.use) return 0;
    s->nodes[p] = 0;
  }
  for (i = 1; i <= s->count; i++) {
    Slot *slot = &s->slots[i];
    if (slot->profile != p) continue;
    s->focus = i;
    if (ds.count == ds.cap)
      return fault(s, "DECL_LIMIT", "a profile has at most 4096 declarations");
    if (kernel_type_head(slot->decl.type) != (p == KERNEL))
      return fault(s, "K_FORM", "keep one profile per context");
    if (prior && !resolve(s, slot, &plan, index)) return 0;
    ds.items[ds.count++] = slot->decl;
    index++;
  }
  s->focus = 0;
  if (!recheck_program(&s->arena, &ds, m, &s->diag, prior ? &plan : NULL)) {
    s->focus = name_slot(s, s->diag.def);
    return 0;
  }
  if (!m->checked || m->def_count != index) return invalid(s);
  /* The display can contain one name per definition. Reserve room for
     every legal rename so the metadata operation needs no replay. */
  index = s->domain.def_count;
  for (i = 1; i <= s->count; i++) {
    Slot *slot = &s->slots[i];
    if (slot->profile != p) continue;
    s->focus = i;
    if (p == KERNEL || kit_instance(&m->defs[index]))
      margin += NAME_LIMIT - strlen(slot->decl.name);
    if (m->document_len + margin >= DOCUMENT_BYTES)
      return fault(s, "STORE_BOUND", "reserve output space for the binding names");
    if (!obligation(s, slot, &m->defs[index++], prior != NULL)) return 0;
  }
  if (prior) {
    s->counts.types_kept = plan.types_kept;
    s->counts.bodies_checked = m->def_count - s->domain.def_count - plan.bodies_kept;
  }
  s->focus = 0;
  return 1;
}

int check_all(Store *s) {
  Machine m;
  return check_profile(s, KIT, &m, NULL) &&
         check_profile(s, KERNEL, &s->checked_kernel, NULL);
}

static int import(Store *s, const char *file, DeclList *ds) {
  FILE *f;
  char *text;
  int bad;
  size_t n;
  s->source = file;
  if (!*file || strlen(file) > PATH_LIMIT)
    return fault(s, "IO", "use a source path of 1 to 1024 bytes");
  text = space(s, SOURCE_MAX_BYTES + 1);
  if (!text) return 0;
  f = fopen(file, "rb");
  if (!f) return fault(s, "IO", "cannot open the input");
  n = fread(text, 1, SOURCE_MAX_BYTES+1, f);
  bad = ferror(f);
  if (fclose(f) || bad) return fault(s, "IO", "cannot read the input");
  return front_load(&s->arena, file, text, n, ds, &s->diag);
}

static int edit_decl(Store *s, Profile p, const Decl *d, int add) {
  int id = name_slot(s, d->name);
  Slot *slot;
  s->focus = 0;
  s->request = d->name;
  if (add && s->count == STORE_SLOTS)
    return fault(s, "DECL_LIMIT", "the store has no more slots");
  if (add ? id != 0 : !id || s->slots[id].edit) {
    diag_fail(&s->diag, "STORE_NAME", d->name,
              add ? "the binding already exists" : "update an existing name once");
    diag_at(&s->diag, d->line, d->col);
    return 0;
  }
  if (add) id = ++s->count;
  if (!s->root) s->root = id;
  s->focus = id;
  slot = &s->slots[id];
  slot->id = id;
  slot->decl = *d;
  slot->source = s->source;
  slot->edit = 1;
  if (add) slot->profile = p;
  if (d->kind == DECL_AXIOM) return fault(s, "REFUSE_AXIOM", "an axiom has no proof");
  if (d->kind != DECL_DEF) return fault(s, "REFUSE_DATA", "only definitions can enter the store");
  if (d->is_rec) return fault(s, "REFUSE_REC", "recursive definitions are refused");
  if (slot->profile != p || kernel_type_head(d->type) != (p == KERNEL))
    return fault(s, "K_FORM", "use the original profile");
  return !add || register_slot(s, slot);
}

/* The file checker has checked the whole source. Use the store resolver
   and record bytes, including earlier keys, without opening a database. */
int source_entries(Store *s, const DeclList *ds) {
  size_t i;
  if (!start_context(s)) return 0;
  for (i = s->prefix.count; i < ds->count; i++) {
    if (s->count == PROFILE_SLOTS)
      return fault(s,"DECL_LIMIT","a profile has at most 4096 declarations");
    if (!edit_decl(s,KERNEL,&ds->items[i],1) || !encode(s,&s->slots[s->count])) return 0;
  }
  return 1;
}

int source_key(Store *s, const DeclList *ds, const char *entry, uint8_t key[32]) {
  int id;
  if (!source_entries(s,ds)) return 0;
  id = name_slot(s,entry);
  if (!id) return invalid(s);
  memcpy(key,s->slots[id].now.digest,32);
  return 1;
}

static int roles(Store *s, int count, char **args) {
  int i = 2;
  while (i < count) {
    int spec = !strcmp(args[i], "contract");
    Slot *slot;
    if ((!spec && strcmp(args[i], "test")) || count-i < (spec ? 3 : 2))
      return fault(s, "USAGE", "use test NAME or contract NAME SUBJECT");
    s->focus = name_slot(s, args[i+1]);
    s->request = args[i+1];
    slot = &s->slots[s->focus];
    if (!slot->edit || slot->role != DEFINITION)
      return fault(s, "STORE_ROLE", "choose one role per new declaration");
    slot->role = spec ? CONTRACT : TEST;
    if (spec) {
      slot->subject = name_slot(s, args[i+2]);
      if (!slot->subject || slot->subject >= slot->id ||
          s->slots[slot->subject].profile != slot->profile)
        return fault(s, "STORE_CONTRACT", "specify an earlier subject in the same profile");
    }
    i += spec ? 3 : 2;
  }
  return 1;
}

int propose(Store *s, int count, char **args) {
  DeclList ds = {0};
  Machine old, checked;
  Profile p;
  size_t i;
  int add = !strcmp(args[0], "add");
  if (!import(s, args[1], &ds)) return 0;
  i = s->prefix.count;
  if (!ds.items || i >= ds.count) return fault(s, "STORE_EDIT", "supply a declaration");
  p = kernel_type_head(ds.items[i].type) ? KERNEL : KIT;
  if (!check_profile(s, p, &old, NULL)) return 0;
  for (; i < ds.count; i++)
    if (!edit_decl(s, p, &ds.items[i], add)) return 0;
  if (!roles(s, count, args)) return 0;
  return check_profile(s, p, &checked, &old);
}

# The checked store

See [SPEC section 8](../SPEC.md#8-host-store-and-updates). One SQLite
file holds two disjoint contexts. Keep the [kit](SAFETY.md) separate
from the [proof kernel](KERNEL.md). Check one profile per input.
Resolve in declaration order. A slot keeps its order for its lifetime.
A name denotes one slot in the whole file. Slots with identical
content can have distinct names and distinct callers.

## Commands

Run these commands in a scratch directory or use a new database path.

```text
langc --db DB add FILE [test NAME | contract NAME SUBJECT]...
langc --db DB update FILE
langc --db DB rename OLD NEW
langc --db DB query name NAME
langc --db DB query hash HASH
langc --db DB query callers NAME
langc --db DB verify
langc --db DB certify NAME [WEIGHTS CERTIFICATE]
langc --db DB target NAME
langc --db DB certificate NAME
langc --db DB bind-gguf BASE ID NAME [ID NAME]...
langc --db DB gguf BASE -o NEW ID NAME [ID NAME]...
langc --db DB check-gguf BASE FILE ID NAME [ID NAME]...
```

Use `add` for new declarations. Use `update` for replacements in
the same slots. Omit unchanged callers. Refer to current names.
Do not mix profiles, repeat a name, refer forward or form a cycle.
An edit cannot delete a declaration. An identifier has at most
63 bytes. It must pass the lexer and the profile name checks.

A test must be a closed kit Flag that gives flagYes or a checked
proof. A contract specifies its subject. It has the same truth
condition as a test. Its type or body must refer directly to the
subject. Keep that link on every edit. A contract has no blockchain
role. The add command binds
the roles to slots. A rename cannot remove an obligation. Kit Eq and
kernel Path, PathP and TwistLaw are proof obligations even without an
explicit role. Include each finite `Path` comparison with `On` or
`Together`, each structural link law and each law over all addresses.
A proof cannot become ordinary data on update.

A name lookup gives its content key, profile and role. A hash lookup
lists the current bindings for that content. A caller lookup follows
direct slot edges. Equal content alone does not imply a call. Use
64 lower case hex digits for a key. A missing name or key is an error.
A leaf can have no callers. `verify` checks the stored definitions
and their obligations. It does not certify a target. For an issue
table use `certify` with a [PTW and PTC pair](WEIGHTS.md#wire-format).
Omit both files to generate the pair. After certification, `target`
writes raw PTW bytes and `certificate` writes raw PTC bytes.
Recheck both parts on either request. There is no target for
the kit, a proof, a trace or a guest layer observation.

For [GGUF](GGUF.md), first certify each selected slot. Register one
to four IDs in increasing order with `bind-gguf`. Use the same
IDs, current names and base to write or check a complete file.
Never use a database or a SQLite side file as a destination.

For example, use this sequence with a new file in `build`. It
registers one test and one specification. The first edit succeeds.
The second edit would overflow a public call. The compiler refuses
it and keeps the first edit.

```text
build/langc --db build/cost.db add test/store/kit.lang test within contract minimum units
build/langc --db build/cost.db update test/store/success.lang
build/langc --db build/cost.db update test/store/unsafe.lang
build/langc --db build/cost.db query callers units
build/langc --db build/cost.db verify
```

A query row gives the name, key, profile and role. A contract row
also gives the current subject name. Pass the key as the argument
to `query hash`. Rows are in name order. A caller with several
references appears once. The query checks the records and relations
in one read transaction. Use `verify` to repeat typing and safety too.

## Identity version 2

Use the following byte grammar. U32 and U64 are unsigned big-endian
integers. A tag or a profile takes one byte. Concatenation has no
padding. Use preorder, left before right.

```text
record = 50 54 4e 02 | profile | U32(6) | U32(type length) | type | body
profile = 01 (kit) or 02 (kernel)
term =
  00 U32(index)             local, zero for the nearest binder
  01 U32(length) bytes      fixed symbol from the core or domain
  02 digest                 checked global, 32 raw bytes
  03 U64(value)             Nat literal
  04 U64(level)             universe
  05 term term              application
  06 term                   unannotated lambda
  07 term term              lambda, annotation then body
  08 term term              Pi, domain then codomain
  09 term term              Sigma, domain then codomain
  0a U32(length) bytes      quoted input, kernel only, no delimiters
```

A binder extends the scope of its right child only. Count an
anonymous arrow binder too. Store all annotations. Preserve the
operation and both operands even if evaluation discards one.
The grammar codes the resolved syntax that passed checking. It
does not identify all convertible terms. Do not hash a C structure,
a JSON report, a slot number, a display name, a location or a binder
spelling. On read, use fresh internal binders outside the lexer
alphabet. A rename cannot capture a variable.

The U32 after the profile selects checking rules 6. The SQL schema
has version 2. S3 and S4 used record version 1 with rules 1
and 2. S5 added the byte tag in version 2 with rules 3. S6 used
the same grammar with rules 4. S7 added the integer comparison
and pair links with rules 5. S3 through S7 used schema 1. S8 adds
indexed block conversion, route links and the file check. Check the basis
before reading definitions. Check the version and rules of each
decoded record. Apply both checks to both profiles. Use a fresh file
and recheck the sources. Do not edit a version field or migrate an
old record in place.

Rules 6 retain the fixed domain, universe, planning and output checks.
They include the [finite rules](CELLS.md), reserved names, conversion
of exact tables, execution substitution and work limits. Pin the
exact embedded domain bytes in the file. Reject an incompatible
version or domain. Change the rule number for a semantic change.
The version also fixes the interpretation of the flags on references.
Count every global in a type or body as a possible conversion input.
Include references in annotations, indices, endpoints and proofs.
Follow these edges transitively, including through a referenced
body. This conservative set can cause extra work.

The key is SHA-256 of the complete record. This is a storage key.
It gives no security result for the proof system. Before sharing a
key, compare the length and each byte, including zero bytes. Refuse
unequal records with the same key. Never replace one with the other.

### Finite records

An application records the constructor and all its arguments. Keep
the two observation rows, multiplication, twist and both actions in
source order. Keep all raw positions. Equality of normalized tables
does not collapse different source records. A class refers to its
exact view. A view refers to its exact fibre. Record the full
transport, including the path, dimensions and input.

For a finite comparison store the domain and result syntax, the
two endpoints with resolved binders, and the proof. Index the
references in all of them. Changing an observation can reach the
type of a caller, its body or both. The [observation test](../test/store/observations.lang)
checks the chain through a transported view and a dependent law.
The [transaction tests](../test/transactions.c) also change a product,
an action, and the raw positions of an equivalent action.

### Link records

Rules 6 retain the [link judgments](LINKS.md), grammar, byte
limits, ASCII case map, suffix table, parse error order and proof
checks. Keep the fixed operation symbol and every argument. Record
every index in the type and body. This
includes the expected repository of a parser, the family in a
`PathP`, the input to `moveLink` and both arms of `orLink`. Keep
the exact type on an error. The record of a law keeps each domain,
the dependent result and the proof. Mark the slot as a proof.

Tag `0a` keeps the exact input bytes. Count NUL and invalid bytes
too. A parser can return a checked error on those bytes. The
decoder checks the remaining record length, source bound and
token width including the two quotes. A quote cannot occur in
the stored slice. Check the grammar again during replay. Never
use the display string to restore an index or derive a key.

In [links.lang](../test/store/links.lang), `project` and `peer`
convert to the same codebase. The spellings have distinct keys.
Changing only the case can merge the keys. The slots remain distinct.
Binder changes and binding rename preserve the records. In contrast,
a different normalized repository changes the index of `tickets`.
A change to `project` alone breaks `linkPath`. The proposed edit
also changes `otherLink`. Roll back both changes, including all
edges and certificate links. A [coordinated edit](../test/store/link-change.lang)
changes seven keys and drops the seven old certificate links.
None of these links alone can select a target.

### Lookup records

Rules 6 retain the [table and trace](LOOKUP.md) formats, limits,
operation symbols, decoding, work charges and address proof context.
The type of a table contains the resolved collection, N and B.
The body of `tableOf` repeats the indices and stores the entire
canonical frame with tag `0a`. This includes the repository, both
versions and every token, length and byte in order. Recompute the
snapshot label from those bytes. A report label cannot restore a
table. Two equal snapshots can occur in distinct resolved programs.

Store the exact table argument of each address. Keep the address in
each position, byte, stop, symbol, state, output and trace type.
Store both endpoints, the family, path and dimensions of a move.
Keep the input of `readTrace` byte for byte. Replay checks that
literal against its current table. A computed trace instead keeps
its operation and input. Recompute it during replay. Record the
address domain, dependent result and proof with local indices.
Check every row again on an affected proof.

The [edit checks](../test/lookup_store.h) change the repository,
N, B, row order, token map, length and payload. They compare keys
after changing binders and after rename. In the [saved trace
case](../test/store/lookup-vector.lang) only the last byte of a
different row changes. The middle row still gives `00ff`. The
stored trace now has the wrong snapshot label. Reject the edit
and preserve all seven relations. Neither an address law nor a trace
permits a weight target.

### Weight records

Retain the exact table, layer and address arguments of `Rom`,
`romOf` and `romTrace`. Retain both sides of a law, its changing
family, dimensions, binder indices and proof. Recompute the layer
on replay. The serialized definition contains the term. The
certificate relation holds the external bytes separately.

The entry key is the SHA-256 of the selected table record.
Every global occurrence contains the key of an earlier record.
Use the same resolver and record encoder for the file commands.
An unrelated declaration does not enter the key. A change to the
spelling of a literal in the dependency chain can change this
key even if the normalized PIT frame stays the same. Binding names
and local binder spellings do not enter the key.

Require an idle connection. For `certify` acquire the writer and
check both complete profiles before reading a pair or generating
one. Check the exact link and all cases. Insert or replace the
one row. Read it back and check it again. Require exactly one
row change, including trigger effects. Roll back the transaction
on any failure. The [tests](../test/weight_store.h) compare all
seven tables after failed edits and failed certificate writes.

On either output request, check the whole context in a read
transaction. Check the unique slot, current key, byte count and
the complete [integer comparison](WEIGHTS.md#integer-calculation).
Keep the checked bytes until the read transaction commits. Only
then write stdout. An absent or opaque link yields `STORE_TARGET`.
A malformed pair of the expected length can give a specific
`W_` diagnostic at the table declaration.

### Route records

Keep the full table and route arguments of `GgufBlock`, the layer
and ID of `storeBlock` and the block of `loadBlock`. Check the
conversion and the changing family again on replay. This guest
calculation cannot select an external file.

For `bind-gguf`, acquire the writer. Resolve each name to a
different slot. Check the whole context, the base and each current
pair. Compute the [520-byte binding](GGUF.md) for each entry.
Clear only the selected slots and insert the new rows. This permits
an exchange of IDs. An ID of any other slot stays in use. Check
the change counters and read back every row before commit.

For a file command, repeat the context and pair checks in one read
transaction. Look up each link by slot or ID. Require exactly one
row that agrees on both, its current key and the entire binding.
Compare the complete requested set with the reopened file. A valid
subset cannot verify a larger file. Keep the candidate private
until commit. Check it and the base again before publication.
The read transaction fixes the store snapshot for this request.
Repeat the check with current inputs after any change.

The [route tests](../test/gguf_store.h) cover distinct slots with
one key, rename, binder changes, transitive edits, stale links,
collisions, failed writes and rollback. A link for a second slot
can never replace a missing link for the first.

## Relations and changes

- `basis` pins the checking rules and the domain bytes.
- `objects` holds one binary record per key. `slots` points to
  current objects and records the profile, obligation and origin.
  Keep the input path and declaration position outside the record.
  For each term store three U32 values in preorder. They give the
  line, column and byte width of the head token.
- `bindings` maps names to slots. Rename checks the two names and
  changes one indexed row. It does not read the caller list. Index
  searches still depend on the size and shape of the name index.
- `refs` records each occurrence in the record, in order. It gives
  the calling slot, the referenced slot and the type or body use.
  Both uses include conversion. Check the digest at that occurrence
  against the referenced slot. Keep an index in the reverse direction.
- `certificates` ties a slot and its current key to a BLOB. Store
  PTW followed by PTC, at most 65,294 bytes. Derive the cut from
  the checked table. Check the length before copying a payload.
  Delete old links before changing the key. A row alone proves
  nothing.
- `routes` binds the slot and current key to an ID from 1 to 255
  and a PTG1 BLOB. Both slot and ID are unique. A foreign key
  requires the certificate slot. Deletion of that certificate
  also removes its route. Check the exact pair on each use.

For a content change, acquire the writer with BEGIN IMMEDIATE.
Read and check the old context. Resolve the edit and compute new
records in slot order. Mark each edit and every caller of a marked
slot. Keep a predecessor for each reached definition. This gives
a dependency path on refusal. Recompute all affected keys, even
for a caller with unchanged input text.

Reuse a checked type only if its bytes, referenced slots and all
referenced identities agree under the same rules. Check source
binders for freshness before using a kernel type. Recheck an affected
`TwistLaw`, finite comparison, structural link law, address law,
layer law or block law
as a whole.
These checks need their full contexts. Check each changed body
and the body of each reached caller again. Recheck safety for
the complete profile. Recheck every
affected proof, test and specification. Reject unknown bounds.

Write objects, slots, edges and bindings inside the transaction.
Check the resulting records and replay the profile without a cache
before commit. This last check keeps the full file limits in force.
Reuse counts refer to the edit pass. They do not measure time saved
by a writer that must also validate stored data.

On success, `affected` counts submitted definitions and their
transitive callers. `types_reused` counts prior types that the edit
pass used without forming them again. `bodies_checked` counts fresh
body checks. The last three obligation counts cover the affected set.
A registered test can itself be a proof. A slot can count in both
columns. `slots` counts the bindings in both profiles.

Any failure rolls back the complete change. Give the code, name,
source position, dependency path and a repair hint. A separate reader
keeps the prior state until commit. Use DELETE journals and foreign
keys. Close all connections before moving the file. Move the main
file alone only after a clean close with no journal or WAL. Reopen
read-only and run `verify`. A reopen on the same host tests that
procedure only.

## Bounds and trust

Use SQLite with strict tables, foreign keys and the 64-bit change
counter. See the [tested version](../PIN). The file
has application ID `0x50544e31` and user version 2. Commands use a file
path. Use a new path for a new store. A failed first add can leave
an empty file. It leaves no schema or definitions.

Keep the [S2 limits](SAFETY.md#limits) and [kernel bounds](KERNEL.md#limits-and-result).
The store also caps an input path at 1,024 bytes, each profile at
4,096 declarations and 262,144 expanded term nodes, and a binary
record at 16 MiB. The syntax walk starts at depth zero and stops
above 1,000. Bound each input separately at 1 MiB. Reserve space
in the report for 63 bytes per printed binding. A rename can then
use any legal identifier without a new report check. All compiler
passes of one command share a 1 GiB arena.

Report source spans with one-based byte columns and an exclusive end.
For example, the change in [conversion.lang](../test/store/conversion.lang)
keeps the spelling `Index` in the type of `shipment`. It changes
the result of converting that type. The hint accompanies
`TYPE_MISMATCH` at `11:25-11:32` with
`path=bound -> Index -> shipment`. The stored path need not remain
on disk. Verification reads no original input file.

Trust the profile checkers, the store code, SQLite and host file locking.
The store retains the current graph. It has no history, delete command,
cross-profile calls or concurrent edit merge. Renaming reads only the
fixed basis and the required indexes. Content updates and checks can
visit the whole store. The hash comparison detects different bytes
under one key. It cannot authenticate a file or its author.
See [validation](VALIDATION.md) for the measured costs and limits.

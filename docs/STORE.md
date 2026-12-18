# The S3 store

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
langc --db DB target NAME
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
explicit role. A proof cannot become ordinary data on update.

A name lookup gives its content key, profile and role. A hash lookup
lists the current bindings for that content. A caller lookup follows
direct slot edges. Equal content alone does not imply a call. Use
64 lower case hex digits for a key. A missing name or key is an error.
A leaf can have no callers. `verify` checks the whole database.
`target` always refuses. S3 has no weight certificate checker.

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

## Identity version 1

Use the following byte grammar. U32 and U64 are unsigned big-endian
integers. A tag or a profile takes one byte. Concatenation has no
padding. Use preorder, left before right.

```text
record = 50 54 4e 01 | profile | U32(1) | U32(type length) | type | body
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
```

A binder extends the scope of its right child only. Count an
anonymous arrow binder too. Store all annotations. Preserve the
operation and both operands even if evaluation discards one.
The grammar codes the resolved syntax that passed checking. It
does not identify all convertible terms. Do not hash a C structure,
a JSON report, a slot number, a display name, a location or a binder
spelling. On read, use fresh internal binders outside the lexer
alphabet. A rename cannot capture a variable.

The U32 after the profile selects checking rules 1. These include
the fixed domain, core symbols, universe and conversion rules,
kernel tables, bounds, planning and output checks of S2. Pin the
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

## Relations and changes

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
- `certificates` can hold opaque data tied to a slot and its current
  key. Delete old links before changing the key. No stored data can
  authorize a target in S3.

For a content change, acquire the writer with BEGIN IMMEDIATE.
Read and check the old context. Resolve the edit and compute new
records in slot order. Mark each edit and every caller of a marked
slot. Keep a predecessor for each reached definition. This gives
a dependency path on refusal. Recompute all affected keys, even
for a caller with unchanged input text.

Reuse a checked type only if its bytes, referenced slots and all
referenced identities agree under the same rules. Check source
binders for freshness before using a kernel type. The rule for
TwistLaw checks both observations and the proof together. A changed body
requires a fresh body check. A reached caller requires a fresh body
check too. Recheck safety for the complete profile. Recheck every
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
has application ID `0x50544e31` and user version 1. Commands use a file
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

Trust the S2 checkers, the store code, SQLite and host file locking.
The store retains the current graph. It has no history, delete command,
cross-profile calls or concurrent edit merge. Renaming reads only the
fixed basis and the required indexes. Content updates and checks can
visit the whole store. The hash comparison detects different bytes
under one key. It cannot authenticate a file or its author.
See [validation](VALIDATION.md) for the measured costs and limits.

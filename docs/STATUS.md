# petition-lang status

S7 checks standalone weights for bounded issue lookup on 2026-12-18 UTC. The
[specification](../SPEC.md) retains the four fixed choices, 13 rulings
and eight confirmed readings. S8 is next. The [plan](PLAN.md) runs
through S12.

## What works

- The [integer compiler and reader](WEIGHTS.md) use one route,
  one block and 13 tensors. The reader computes every reachable
  position from the stored coefficients. It checks a unique winner
  at each position and compares the complete trace with the S6
  scan. The [guest laws](../test/weights/laws.lang) and
  [transport](../test/weights/transport.lang) use the exact table
  and address. The file commands produce PTW version 1 and PTC
  version 1. The reader also links without the compiler.

- The [lookup example](../examples/lookup.lang) uses local records
  at a checked issues collection. It includes an empty record,
  binary data and a record at the bound. Token 513 returns the
  bytes `00ff` and stop. The [machine](LOOKUP.md) checks every
  address against a separate row scan. The [laws](../test/lookup/laws.lang)
  and [transport checks](../test/lookup/transport.lang) retain
  the table and address in each type. The `trace` command writes
  raw bytes. The `check-trace` command checks the exact layout,
  feedback, output, one final stop and padding.
- The [link example](../examples/links.lang) computes all three
  collection links. The parser checks the kind and normalized
  repository. A fork gives `wrongRepo`. The [guest laws](../test/links/laws.lang)
  check the exact indexed round trips and dependent transport.
  The [structural checks](LINKS.md#structural-checks) cover all
  bounded names and their accepted spellings. A link gives no
  evidence of existence, permissions or service state.

- The [cell example](../examples/cells.lang) computes on two finite
  quotient types. Both observations matter. A guest can construct
  a class, lift a function, bind, map, coextend and transport.
  The [rules](CELLS.md) check the reader and product laws, both
  actions of a monoid and the exchange of observations by its twist.
  The [tests](VALIDATION.md) include all 2,520 valid presentations
  of a binary fibre and an action with order-dependent products.
- The [checked store](STORE.md) uses one SQLite file. It keeps
  resolved records, names, caller edges and specification links.
  An edit checks the affected definitions and replays the stored
  result before commit. A rename changes one binding. TinyCC and
  Clang reopened the closed file on the same Mac. S7 uses record
  version 2 and checking rules 5. Use a fresh file. Recheck sources
  from rules 1 to 4. A change in a different row can invalidate
  a [saved trace](../test/store/lookup-vector.lang). Failed edits
  preserve the old file contents in all six relations.
- The [finite proof kernel](KERNEL.md) checks Dedekind paths, exact
  `PathP` families, faces, filling, Glue, finite univalence and local
  truncation. It checks the independent execution coordinates in a
  separate judgment. Its report is for inspection only.
- The [kit check](SAFETY.md) prepares every public scalar entry over
  its full range and checks the complete output. All three commands
  refuse the original [entries](../examples/entries.lang) before
  publication. Use [bounded calls](../examples/bounded.lang) for
  safe calculations. Inventory still gives 70 and nine instances.
- The S0 seed is the root commit `d905923`. The [gate](VALIDATION.md)
  covers TinyCC, Clang and the sanitizer build. Kit `Eq` and the
  kernel path tests have distinct inputs.
- The [S1 probes](../probe/CAPABILITY.md) tested dependent pairs,
  indexed values, integer boundaries, SQLite rollback and a read-only
  reopen. The standalone `exact4mix.gguf` header declares one Llama
  block, 12 tensors and 22 metadata pairs. The probe stopped before
  the tensor directory. No model ran.

## Decisions

Use Dedekind equality and twisted execution dimensions separately.
Check links locally. Keep fetching external and defer item links.
Use one Llama-style ROM layer and a dedicated TinyCC reader.
Check the specified integer operations. Defer insertion into
a base GGUF. Keep SELECT, COUNT and EMIT only.

Prove the machine trace before proving the integer forward
pass. The
[192-bit analysis](../SPEC.md#s1-choice-for-the-192-bit-analysis) has
a candidate field and hash. Quantum soundness remains unproved.
Defer hosting and use a payment provider per call in S11.

## Limits and next step

The kernel uses labelled sets of up to eight points. The cells
use two-point indices, eight positions and four classes. Monoids
have at most six elements. A finite comparison checks at most 4,096
assignments. A derived product has at most eight fields and 1,376
logical bytes. A table is a separate index. It has 1 to 32 rows
and at most 63 payload bytes per row. Its canonical frame has at
most 4,404 bytes. The machine takes one input token and reserves
up to 64 context slots and 64 predictions. A 63-byte row stops
on prediction 64. Its trace has 557 bytes. The proof contexts
cannot define arbitrary functions. The kit can refuse safe code
when it lacks a bound.
The tests do not prove general soundness, complete normalization
for arbitrary cubical type theory or safety of a future backend.

The display reports omit dependencies. Never use them as content
identities. The store requires a complete current pair for a
target. It rechecks the resolved context and reads both streams.
Changing a dependency can invalidate a link even when the PIT
bytes stay the same. Test transfer to another host, power loss
and recovery separately. No cross-host result follows from this gate.

The largest PTW has 40,590 bytes. The largest PTC has 24,704
bytes and covers 2,048 predictions. The result applies only to
the [specified profile](WEIGHTS.md#integer-calculation). S8 must
check GGUF output, unique routing and preservation of original
tensors. Keep fetching external. Defer individual items and
execution proofs. S7 includes no inference, registry entry
or paid endpoint.

# petition-lang status

[PTZ4](LIVE.md) reaches the live 192-bit soundness target for
all three disclosures under the [verifier conditions](LIVE.md#statistical-soundness).
Its value and point commitments have statistical binding for
the fixed Keccak implementation. [Privacy](LIVE.md#privacy)
assumes a generator bound and an honest verifier. See the
[conditional theorem](../proof/README.md), [checks](VALIDATION.md#ptz4-checks)
and [limits](LIVE.md#operational-limits). The [two-server study](SHARING.md)
requires private channels and a different trust model. The CLI
continues to use PTZ4 for live proofs.

[PTZ3](POST-QUANTUM.md) adds an opt-in quantum random-oracle
bound for the three private claims. Use `--ptz3` at both ends.
The [checks](VALIDATION.md#ptz3-checks) include the arithmetic
of the bound. Concrete hash security remains open.

S13 supports a private address with [three disclosure modes](ZERO-KNOWLEDGE.md).
PTZ1 publishes the result. PTZ2 proves a result commitment or
a predicate. See the [checks](VALIDATION.md#s13-checks) and
[security limits](ZERO-KNOWLEDGE.md#security-boundary).

S12 adds the [integer forward proof](FORWARD.md) and
[S12 checks](VALIDATION.md#s12-checks). PTF1 covers one
public input to one profile 1 block. It includes a separate
statement for an inserted block at its exact route and slot.

S11 adds [local discovery drafts](../discovery/llms.txt) and
[one price test](SERVICE.md). In the [sample](VALIDATION.md#s11-local-v1),
three of 13 requests completed with simulated payment. See the
[S11 checks](VALIDATION.md#s11-checks). The [specification](../SPEC.md)
retains the four fixed choices, 13 rulings and eight confirmed
readings. The [plan](PLAN.md#8-execution-proofs) gives the
boundary for other architectures.

## What works

- The [PTZ4 live prover](../src/zk4_prove.c) and
  [verifier](../src/zk4_verify.c) run two interactive passes
  over a duplex stream for all three disclosures, covering
  standalone pairs and checked GGUF routes. The `langc zk4`
  CLI provides `offer`, `commit`, `result`, `open`, `prove`
  and `verify`. The standalone [reader](../test/zk4_reader.c)
  links without the prover or compiler. The [Keccak-f step
  tests](../test/keccak.c) check the production permutation
  substeps against FIPS 202 and NIST SHA3-512, and the
  [live budget checks](../test/zk4_budget.h) verify the
  upward-rounded soundness and simulation bounds.

- The [private verifier](../src/zk_verify.c) checks a masked
  STARK with FRI for a randomized input commitment. It checks
  the program and all reachable profile 1 outputs using the
  existing certificate reader. PTZ3 also checks the exact
  degree of every blinded batch. It accepts standalone pairs and
  checked GGUF routes. The [example](../examples/private.lang)
  has two choices with the same result. A recipient can open
  the committed result separately without the input opening.

- The [forward verifier](../src/forward_verify.c) checks all
  integer rows, the field equations, quotient, nine ordered
  commitments and six FRI folds. It links without either prover.
  The [integer comparison](../test/forward_integer.h) visits
  all hidden units. The [proof comparison](../test/forward_oracle.h)
  uses direct interpolation. The tests cover every byte as
  feedback, empty output and stop on prediction 64.

- The local HTTP command reads stdin and writes stdout. It has
  one route, `POST /v1/check`. A 402 response gives the provisional
  USD 0.05 price. The test provider consumes an ID and key only
  after a complete 200 response. A new process clears the record.
  The file commands and MCP tools remain free.

- [Formatting](TOOLS.md) checks the input and output. The JSON
  check reports guest counts and a fix hint on failure. The
  [local MCP server](MCP.md) uses the same two operations. The
  [skill](../SKILL.md) has five graded examples. The
  [comparison](TOKENS.md) measures nine fixed sources. It does
  not measure use of a service. Record version 2 and checking
  rules 6 still apply.

- The [machine trace proof](STARK.md) binds the program, machine,
  checked weights and certificate, input commitment and output.
  The verifier checks all 64 slots and all six FRI folds. It
  links separately from the prover and compiler. The CLI checks
  all inputs before it publishes a proof at a new path. The
  [test constructor](../test/stark_oracle.h) reads the original
  table bytes and reconstructs the entire proof.

- The [GGUF writer and dedicated reader](GGUF.md) use a bounded
  little-endian version 3 layout. Each requested table slot has
  its own route. The writer expands the signed masks at scale 1.
  The reader opens the private output again. It checks the entire
  original metadata and tensor inventory, including the exact data
  bytes. It recovers and checks every added block and certificate.
  The [laws](../test/gguf/laws.lang) and [transport](../test/gguf/transport.lang)
  retain the exact table and route. The [C tests](../test/gguf.c)
  use independent local data. The release command creates a new
  file only after all checks pass.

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
  Clang reopened the closed file on the same Mac. S8 uses schema 2,
  record version 2 and checking rules 6. Use a fresh file. Recheck
  sources from rules 1 to 5. An edit revokes affected certificate
  and route links. A change in a different row can invalidate
  a [saved trace](../test/store/lookup-vector.lang). Failed edits
  preserve the previous contents of all seven relations.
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
Use one Llama-style ROM layer per route and a dedicated TinyCC
reader. Check the specified integer operations. Keep SELECT,
COUNT and EMIT only.

Use the [section 7 parameters](../SPEC.md#s1-choice-for-the-192-bit-analysis)
for the bounded public proof. Its exact checks require all
openings. Keep the 192-bit goal. [PTZ4](LIVE.md) gives
statistical live soundness and commitment binding under
independent uniform verifier coins for the fixed Keccak
implementation. Concrete privacy under the Keccak generator
assumption, host OS randomness for both soundness and privacy,
deviating-verifier privacy, and concrete security for PTZ3
files and the public bounded proofs remain open.
Use a payment provider per call. Defer the host, real provider
and final price. Confirm the registry name, package and funding
recipient before any separate publication decision.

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
the [specified profile](WEIGHTS.md#integer-calculation).
The GGUF profile permits an 8 MiB base, up to four routes and
a 10 MiB output. It covers a strict subset of metadata, tensor
types and alignments. Only the constructed bases have passed.
The real base and its complete layout remain unchecked. No
generic loader support follows. No inference or deployment ran.
Keep fetching external and defer individual items. A PTS1 proof
has 28,168 bytes. It discloses the token and execution. There are
no private columns or secret masks. This result covers only the
specified public machine relation. The 1,399,240-byte PTF1
proof discloses the token, output and integer intermediates.
It covers hard SiLU, integer RMS and causal hard attention.
It gives no result for softmax, smooth SiLU, other precision
or execution across blocks. PTZ masks the selected address and
nonce. The public table and output or predicate may identify
a unique row. Timing and local storage are
outside the proof. PTZ4 needs a live verifier, its original
offer and fresh challenges. Its soundness bound is independent
of Keccak hardness, but still requires fresh uniform verifier
randomness (`h_s`). A concrete privacy rating for the Keccak
generator, deviating-verifier privacy and host entropy quality
for both soundness (`h_s`) and privacy (`h_p`) remain open
(see [operational limits](LIVE.md#operational-limits)).

No endpoint is deployed. Live requests and paid
uses remain unmeasured. Do not infer demand or revenue from
the local tests. Measure live use before expanding the service.

The S8 gates ran on 2026-12-18 UTC with `/usr/bin/time -l`. The
[validation record](VALIDATION.md#s8-checks-2026-12-18-utc) gives
the commands.

| Gate | Exit | Seconds elapsed | Maximum resident bytes |
|---|---:|---:|---:|
| `make -B check TCC=tcc CC=clang` | 0 | 142.38 | 162,578,432 |
| `make -B check TCC=clang CC=clang` | 0 | 161.90 | 50,872,320 |
| Strict ASan and UBSan `HOST` | 0 | 392.32 | 252,739,584 |
| `make -B check` | 0 | 125.25 | 130,859,008 |

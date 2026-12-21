# petition-lang

Does the issues link a reviewer pasted belong to this repository?

For a codebase `r`, `issuesOf r` returns a value of type `Issues r`.
`parseIssues r` checks the pasted link. A fork with the same suffix
gives `err wrongRepo`. All checks use local bytes. A link gives no
evidence of existence, access or service state.

For private lookups, [PTZ4](docs/LIVE.md) meets the 192-bit
**soundness** target with a live verifier. With its own offer
and fresh uniform challenges, the probability of any false
acceptance is below `2^-257` over at most `2^192` offers and
`2^192` attempts, even for a quantum prover.
[Privacy](docs/LIVE.md#privacy) requires an honest verifier and
a separate assumption on the Keccak generator. Use `langc zk4`.
A saved exchange cannot verify a later claim.

Run `make check-privacy` for the [conditional privacy theorem](proof/README.md)
and its implementation checks. The [two-server study](docs/SHARING.md)
examines exact privacy with private channels and noncolluding parties.

For proof files select [PTZ3](docs/POST-QUANTUM.md) with
`--ptz3` on both `prove-zk` and `verify-zk`. Its bound below
`2^-208` at `2^192` total queries assumes quantum random oracles.
Neither profile gives a blanket security rating to the executable.

S13 adds three [zero-knowledge disclosure modes](docs/ZERO-KNOWLEDGE.md)
for a private lookup. Publish the bytes, commit to the result for
later opening, or prove a condition such as `nonempty`. The table,
target and input commitment stay public. An exact result or a narrow
condition can identify the address. The proofs are experimental.

S12 adds a [public integer forward proof](docs/FORWARD.md).
It covers the added profile 1 block from the first address
embedding through the final stop. Check a standalone pair or
select one route from a complete GGUF request. The proof opens
the token, arithmetic and output.

S11 adds a [local price test](docs/SERVICE.md) and
[discovery drafts](discovery/llms.txt). The fixture quotes USD 0.05
in HTTP 402. It uses simulated payments only. The file commands
and editor tools remain free.

S10 adds [source tools](docs/TOOLS.md) for both profiles.
The compiler formats checked source and reports counts and fix
hints. Use the [five graded examples](SKILL.md) to start.

S9 proves one [machine execution](docs/STARK.md) on a checked
table. The TinyCC verifier checks all openings, the exact output,
and the final stop. Use public inputs only. The proof discloses
the selected token.

S7 compiles a [bounded issue snapshot](docs/LOOKUP.md) at that
collection into [one integer ROM layer](docs/WEIGHTS.md).
The checker reads the stored weights, computes every prediction
through stop and checks a separate certificate. It uses only
local inputs.

The S6 machine works at the same
collection. SELECT, COUNT and EMIT return the selected bytes and
one stop. The checker compares every trace with a separate reading
of the table. It retains [codebases and collections](docs/LINKS.md),
[finite cells](docs/CELLS.md), their duals and two monoid actions.
It stores checked definitions in [one SQLite file](docs/STORE.md).
Use a new file for record version 2 and checking rules 6.
It retains the [finite proof kernel](docs/KERNEL.md) and
[checks before execution](docs/SAFETY.md) for the TinyCC inventory kit.
The two profiles are separate. The compiler refuses the original
overflow examples. [GGUF insertion](docs/GGUF.md) has passed on
local fixtures. The real base remains open. See the [specification](SPEC.md)
and [host probes](probe/CAPABILITY.md).

## When to use petition-lang

| Task | Where to start |
|---|---|
| Check and evaluate a typed program | Run the inventory sample below. |
| Get a diagnostic and proof counts | Run `build/langc check --json test/tools/indexed.lang`. Expect five definitions and three laws. |
| Format checked source | Run `build/langc fmt examples/lookup.lang`. Read the [canonical forms](docs/TOOLS.md#canonical-text). |
| Check canonical bytes in a gate | Run `build/langc fmt --check examples/skill/discount.lang`. Expect exit 0 and no output. |
| Connect a local editor | Start `build/langc mcp`. Use the [stdio handshake](docs/MCP.md#session) before calling a tool. |
| Test the local price response | Run `make check-service`. See the [HTTP example](docs/SERVICE.md#one-request). |
| Reproduce the use counts | Run `build/tools-test --measure` after the service check. See [S11-local-v1](docs/VALIDATION.md#s11-local-v1). |
| Compare source token counts | See [three tasks](docs/TOKENS.md) in petition-lang, Python and Rust. |
| Compute dependent transport | Run the [kernel example](test/kernel/computation.lang). |
| Compute with a quotient and both observations | Run the [cell example](examples/cells.lang). |
| Change a definition and check its callers | Use a [checked transaction](docs/STORE.md). |
| Compare safe and refused arithmetic | Use [bounded calls](examples/bounded.lang) and [unrestricted entries](examples/entries.lang). |
| Check a GitHub collection link | Run the [link example](examples/links.lang) and [laws](test/links/laws.lang). |
| Check a local lookup trace | Run the [lookup example](examples/lookup.lang) below. |
| Compile a table and check its certificate | Use the [standalone commands](#check-standalone-weights). |
| Prove and verify a machine trace | Use the [proof commands](docs/STARK.md#commands) with a checked pair. |
| Prove the integer layer at one address | Run `make check-forward`. See the [PTF1 commands](docs/FORWARD.md#commands) for packed and inserted weights. |
| Prove a private lookup | Run `make check-zk`. Choose [live verification](docs/LIVE.md#running-the-protocol) or a [proof file](docs/POST-QUANTUM.md#running-ptz3), a disclosure and a fresh input commitment. |

## Try the sample

Use the [tools in PIN](PIN) from the repository root. The gate uses
`errgrep` to check a diagnostic and scan the tree for long dashes.

```sh
make check
build/langc check examples/inventory.lang
build/langc eval examples/inventory.lang stockTotal
build/langc build examples/inventory.lang
```

The gate reports zero failures. The checker prints `ok`. The evaluator
prints `70` because ten bolts cost three each and forty nuts cost one
each. The last command writes JSON with nine instances. Look for
`"name":"stockTotal","type":"Nat","value":70`.

## Check a proof

```sh
build/langc check test/kernel/computation.lang
build/langc eval test/kernel/computation.lang image
```

The result is `point (fiber 18 2) 1`. A checked bijection moves
point 0 of fibre 17 to point 1 of fibre 18. The proof report and
inventory JSON cannot run a transformer.

## Check a finite structure

```sh
build/langc check examples/cells.lang
build/langc eval examples/cells.lang answer
build/langc eval test/finite/monad.lang assoc
```

The example gives `cell (fiber 41 2) 1 0`. The last two numbers
are the forward and reverse readings. The associativity check gives
`refl 1024 cases`. Run `make check-finite` for the focused tests.

## Check a collection

```sh
build/langc check test/links/laws.lang
build/langc eval examples/links.lang links
build/langc eval examples/links.lang forkResult
```

The first evaluation gives three links for `acme/shop`. The
suffixes are `/issues`, `/discussions` and `/pulls`. The second
evaluation gives `err wrongRepo`. Run `make check-links` for the
focused tests. Keep snapshots and fetching separate.

## Check a lookup trace

Use the local [three-row table](examples/lookup.lang). It has
an empty row, a binary row and a four-byte row. Each has a
distinct token. Choose a fresh destination for the trace.

```sh
build/langc check examples/lookup.lang
build/langc eval examples/lookup.lang lookupLaw
build/langc eval examples/lookup.lang binaryOutput
build/langc trace examples/lookup.lang snapshot 513 -o build/binary.ptr
build/langc check-trace examples/lookup.lang snapshot 513 build/binary.ptr
```

The law gives `refl 3 addresses`. Token 513 gives `output 00ff stop`.
The first byte is zero. The 85-byte trace records both emissions
and the final stop. The last command prints `ok`. Run
`make check-lookup` for the focused checks. No model runs.

## Check standalone weights

Use two new paths. The table name selects the checked program.

```sh
build/langc weights examples/lookup.lang snapshot -o build/example.ptw
build/langc certificate examples/lookup.lang snapshot build/example.ptw -o build/example.ptc
build/langc check-weights examples/lookup.lang snapshot build/example.ptw build/example.ptc
```

The first file has 5,559 bytes. The second has 236 bytes. The
last command checks nine predictions over all three addresses
and prints `ok`. Run `make check-weights` for the focused gate.
See [the guest laws](test/weights/laws.lang) and
[store commands](docs/WEIGHTS.md#commands-and-store).

## Store an inventory

Choose a new path for the database. Run each command from the root.

```sh
build/langc --db build/sample.db add examples/inventory.lang
build/langc --db build/sample.db query callers stock
build/langc --db build/sample.db rename stock stockList
build/langc --db build/sample.db query name stockTotal
build/langc --db build/sample.db verify
```

Both `stockRed` and `stockTotal` call the same slot after the rename.
Their keys stay the same. Use [the store guide](docs/STORE.md) to
change content or attach a test or a specification.

Read the [request](design/DESIGN.md), [status](docs/STATUS.md) and
[validation results](docs/VALIDATION.md).

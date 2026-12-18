# petition-lang

Does the issues link a reviewer pasted belong to this repository?

For a codebase link `r`, the planned operation `issuesOf r` returns a
value of type `Issues r`. A link for a fork has a different index.
The first planned end-to-end case pairs `r` with a finite table of
issue records for `Issues r`. One address token selects a record.
A transformer in a GGUF file emits its bytes and stops.

**S3** stores checked definitions in [one SQLite file](docs/STORE.md).
It retains the [finite proof kernel](docs/KERNEL.md) and
[checks before execution](docs/SAFETY.md) for the TinyCC inventory kit.
The two profiles are separate. The compiler refuses the original
overflow examples. GitHub links, weight generation and execution proofs
remain planned. See the [specification](SPEC.md) and [host probes](probe/CAPABILITY.md).

## When to use petition-lang

| Task | Where to start |
|---|---|
| Check and evaluate a small typed program today | Run the inventory sample below. |
| Compute dependent transport | Run the [kernel example](test/kernel/computation.lang). |
| Change a definition and check its callers | Use a [checked transaction](docs/STORE.md). |
| Compare safe and refused arithmetic | Use [bounded calls](examples/bounded.lang) and [unrestricted entries](examples/entries.lang). |
| Check a GitHub collection link | Review the [link laws](SPEC.md#6-core-operations) for S5. |
| Compile a table to weights | See [the machine and target](SPEC.md#7-machine-target-and-proofs) for S6 to S8. |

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

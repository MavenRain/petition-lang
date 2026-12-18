# petition-lang

Does the issues link a reviewer pasted belong to this repository?

For a codebase link `r`, the planned operation `issuesOf r` returns a
value of type `Issues r`. A link for a fork has a different index.
The first planned end-to-end case pairs `r` with a finite table of
issue records for `Issues r`. One address token selects a record.
A transformer in a GGUF file emits its bytes and stops.

**S0 seed.** Only the TinyCC JSON kit sample runs. A Nat overflow can
still print `trap` at run time. This fails R1. GitHub links, weights
and execution proofs are planned.

## When to use petition-lang

| Task | Where to start |
|---|---|
| Check and evaluate a small typed program today | Run the inventory sample below. |
| Check a GitHub collection link | Review the proposed [link laws](docs/PLAN.md#3-base-types-and-operations) for S5. |
| Compile a table to weights | See [the GGUF plan](docs/PLAN.md#7-gguf-target) for S6 to S8. |

## Try the sample

Use the [tools in PIN](PIN) from the repository root.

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

Read the [request](design/DESIGN.md), [status](docs/STATUS.md) and
[validation results](docs/VALIDATION.md).

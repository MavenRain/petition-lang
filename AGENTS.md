# Working on petition-lang at S0

Only the inventory kit runs. Keep the [request](design/DESIGN.md)
verbatim. Use plain English and ASCII hyphens elsewhere.

## Commands at S0

Run from the repository root. Use this checkout's compiler.
See [PIN](PIN) and the [kit guide](docs/host/README.md).

```sh
make check
build/langc check examples/inventory.lang
build/langc eval examples/inventory.lang stockTotal
build/langc build examples/inventory.lang
```

Check the results against [validation](docs/VALIDATION.md).
Keep SPEC.md and probe/CAPABILITY.md as templates until S1.
Use precise indexed types for paths. Keep the reference archives
outside the tree. Do not run or copy their code.

## Planned work

| Slice | Planned result |
|---|---|
| S1 | Rulings, SPEC, TinyCC and SQLite probes, read-only GGUF header probe |
| S2 | Kernel and compile-time refusal of unsafe programs |
| S3 | Codebase database and checked transactions |
| S4 | Cell monads, duals, finite observational quotients, twisted intervals and twisted finite monoids |
| S5 | GitHub link types and laws |
| S6 | Abstract machine, reference evaluator and trace format |
| S7 | Weight compiler and exactness certificate |
| S8 | GGUF writer for one or several transformers, reader check and original tensor preservation |
| S9 | Machine trace STARK with FRI and TinyCC verifier |
| S10 | langc fmt, langc check --json, SKILL.md, langc mcp, README table and token comparison |
| S11 | Discovery, funding files, one paid endpoint and use measurement |
| S12 | Integer forward-pass STARK |

See the [plan](docs/PLAN.md). [Sponsor MavenRain](https://github.com/sponsors/MavenRain).

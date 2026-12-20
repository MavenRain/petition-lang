# Working on petition-lang

The compiler checks [finite kernel files](docs/KERNEL.md) and the
[inventory kit](docs/SAFETY.md) separately. The [store](docs/STORE.md)
keeps both contexts in one SQLite file. Read the
[specification](SPEC.md) and [status](docs/STATUS.md) before changes.
Keep the [request](design/DESIGN.md) verbatim. Use plain English
and ASCII hyphens elsewhere.

## Source tools

Start with the five [graded examples](SKILL.md). Use the local
compiler from the repository root. Keep one profile per file.

1. Run `build/langc check --json FILE`. Require `ok` and check the
   three [counts](docs/TOOLS.md#check-report). On failure read
   the first diagnostic, its location and hint. Keep the claim
   when you fix the source.
2. Use `build/langc fmt FILE` to get canonical bytes on stdout.
   Check the result with `build/langc fmt --check FILE` after
   saving it. Keep all names and quoted bytes.
3. Compare checked outputs and evaluations. Test both a good
   input and a refusal. The [stdio server](docs/MCP.md) accepts
   only source text for `check` and `fmt`.

## Checks

Run from the repository root. Use this checkout's compiler.
See [PIN](PIN) and the [kit guide](docs/host/README.md).

```sh
make check
make check-store
make check-tools
make check-service
make check-forward
make check-zk
build/langc check test/kernel/computation.lang
build/langc eval test/kernel/computation.lang image
build/langc check examples/inventory.lang
build/langc eval examples/inventory.lang stockTotal
build/langc build examples/inventory.lang
```

Check the results against [validation](docs/VALIDATION.md).
Use `make -B check TCC=clang CC=clang` for the second host.
Keep `examples/entries.lang` as a refusal. The positive calls are
in `examples/bounded.lang`. Never infer safety from exit 0 alone.
See [host probes](probe/CAPABILITY.md) for the separate S1 checks.
Use exact indexed types for paths. Keep the reference archives
outside the tree. Do not build, import or run their contents.

## Slices

| Slice | Scope |
|---|---|
| S1 complete | Rulings, SPEC, TinyCC and SQLite probes, read-only GGUF header probe |
| S2 | Finite proof kernel and preflight of the JSON kit. See the limits in STATUS. |
| S3 | Checked SQLite transactions, dependencies, queries and rename |
| S4 | Cell monads, duals, finite observational quotients, twisted intervals and twisted finite monoids |
| S5 | GitHub link types and laws |
| S6 | Abstract machine, reference evaluator and trace format |
| S7 | Weight compiler and exactness certificate |
| S8 | GGUF writer for one or several transformers, reader check and original tensor preservation |
| S9 | Machine trace STARK with FRI and TinyCC verifier |
| S10 | [Source tools](docs/TOOLS.md), [MCP](docs/MCP.md), [skill](SKILL.md), [tasks](README.md#when-to-use-petition-lang) and [token counts](docs/TOKENS.md) |
| S11 | [Local price test](docs/SERVICE.md), [discovery drafts](discovery/llms.txt) and [use counts](docs/VALIDATION.md#s11-local-v1) |
| S12 | [Public integer forward STARK with FRI](docs/FORWARD.md) and [checks](docs/VALIDATION.md#s12-checks) |
| S13 | [Zero-knowledge execution](docs/ZERO-KNOWLEDGE.md) and [checks](docs/VALIDATION.md#s13-checks) |

See the [plan](docs/PLAN.md). [Sponsor MavenRain](https://github.com/sponsors/MavenRain).

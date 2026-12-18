# TinyCC JSON host kit

This page covers the inventory kit. See the [kernel guide](../KERNEL.md)
for proof files. Both profiles use the [same decision boundary](../SAFETY.md).

From the repository root run the following commands.

```sh
make check
build/langc check examples/inventory.lang
build/langc eval examples/inventory.lang stockTotal
build/langc build examples/inventory.lang -o inventory.json
```

TinyCC builds the executable and the domain generator by default.
For a fresh Clang build use `make -B check TCC=clang CC=clang`.
`make check-clang` uses warnings as errors. The gate also needs
POSIX `sh`, `cmp`, `errgrep` and Node for the existing regressions
and JSON parser. It uses no network access or package installation.

## Commands

| Command | Result |
|---|---|
| `langc check PROG` | Check the whole file and print `ok` on success. |
| `langc eval PROG NAME [ARGS...]` | Run a checked scalar plan or display a closed normal form. |
| `langc build PROG [-o OUT]` | Write the checked JSON to stdout or to OUT. |

Exit 0 means success. Exit 1 means refusal. Exit 2 means a usage,
input or I/O fault. A source refusal writes one diagnostic to stderr.
It leaves stdout empty. It cannot create or replace OUT.

## The JSON document

```json
{"petition-lang":1,"instances":[{"name":"stockTotal","type":"Nat","value":70}]}
```

The key gives the language name. The format version is 1.
`instances` lists guest data definitions in source order. Omit
top-level functions, types, equality proofs and domain definitions.
The writer walks each value with its checked type. The `type` text
gives the complete normal form. For example, `Lot 3` records the index.
Binder names are freshened to preserve scope.

| Kit type | JSON value |
|---|---|
| `Nat` | Full unsigned 64-bit number in decimal |
| `Flag` | `true` or `false` |
| `Unit` | `{}` |
| `Prod A B` | `{"first": a, "second": b}` |
| `Sum A B` | `{"inl": a}` or `{"inr": b}` |
| `Option A` | `null` or the value. If A is an Option or Eq type, use `{"some": v}` for `some v`. |
| `List A` | An array |
| `Sigma (x : A) B` | `{"witness": w, "payload": p}` with B at w |
| `Eq A x y` | `null` |
| A field of a universe type | `{"type":"Nat"}` or the corresponding printed type |
| A family with no fields | Constructor name as a string |
| A family with one constructor and fields | An object of the fields |
| Other families | `{"tag":"name", ...}` with the fields of the selected constructor |

## Diagnostics

The checks below apply before all three commands can succeed.

| Code | Cause |
|---|---|
| `JSON_VALUE` | An instance holds a function or unsupported value. |
| `JSON_SIZE` | The document and terminator exceed the output bound. |
| `JSON_DEPTH` | Value nesting exceeds 256. The list spine uses a loop. |
| `JSON_TYPE` | The complete type exceeds its display limit. |
| `EVAL_PRINT` | A normal form exceeds its display limit. |
| `EVAL_OVERFLOW` | An arithmetic intermediate can exceed the Nat range. |
| `SAFETY_BOUND` | A required bound is unknown. |
| `SAFETY_ITER` | A count can exceed the iteration limit. |
| `SAFETY_STEPS` | A scalar plan exceeds its instruction limit. |

See [all resource limits](../SAFETY.md#limits) and
[the negative cases](../../test/safety/expect.txt).

## The domain

`domain/domain.lang` is the sample domain. `gen/embed.c` embeds it
in the executable at build time. See [the domain guide](../../domain/README.md).
A domain change needs a fresh build and the complete gate.

## Origin

This kit is a fork of the tcc-wasm kit front end. It does not have the
Wasm writer (`wasm.c`), the IR (`ir.h`) or the target interface
(`target.h`). It adds `src/json.c` and `src/json.h`, and `src/main.c` has
the verbs `check`, `eval` and `build`. The front end also fixes dependent
result inference, Product and Sigma eta, Sum bind error-type preservation,
domain name checking, the F14 universe rules, and complete,
scope-preserving value printing. The snapshot below records the original
fork, before these fixes. To find the changes after the fork,
compare the hashes with `shasum -a 256 src/front/*` in the tcc-wasm kit.

SHA-256 of the tcc-wasm kit sources at the fork (paths relative to that
kit):

| Path | SHA-256 |
|---|---|
| `src/front/ast.h` | `5dbe74e54c8207da17a57810624bf049d729f272c73a0765b9fd504fb3f18720` |
| `src/front/base.c` | `d994f71d11a352896212d97ed6edb5de062dc37ad6f31bf927487c4d8e675d5b` |
| `src/front/base.h` | `d36daae15e9a79ae298eadf5f1f9c3687e077c7305e63fad6cc5b477b58cebca` |
| `src/front/check.c` | `526a8207c66f3276c18767c62de05026866e7e8adc30e2c5383a2975c0a57114` |
| `src/front/check.h` | `5d781eb3f52a7a17db10d375c0fb7c5b578bf0527dd358cfe49ebb779d008d06` |
| `src/front/core.h` | `d04aa9412bb0f25d470bd3b91e3a073284b19e89aa90083e18d63a6d468fd9dc` |
| `src/front/eval.c` | `5a044b8935f77614a2321883afc8df7d2b1d745e198b8f861538dc1a61773c55` |
| `src/front/front.c` | `9b7d8890d0854fe989780431521189fabf0a79e624359733f5a90822bbf08c27` |
| `src/front/front.h` | `7eb0b8de605ad7336eac1bffc9b65587d7113b2e3849a95a9e6adf75fd12989a` |
| `src/front/lexer.c` | `6812190d933fa5dfb1ad60c9d40a46aeb460aab5342feed6c4697fe31a2425bc` |
| `src/front/lexer.h` | `85046ffc1f76878b8dc0102db08458a59fef914d7951462c9e7bf590cb5db314` |
| `src/front/parser.c` | `6220dcc67e0fc4782d60cf9516bae979d2d4eb3c5eb3e047d92b85806b0bb02d` |
| `src/front/parser.h` | `e9caa8e0dbcfc716b572fa754daa3023ee1a55fb16ff77fb0235c97a49adaa1c` |
| `src/ir.h` | `13021f895667552ec1d527267258e8a3437cadde74744a348e1219dff6d773b9` |
| `src/main.c` | `2294beb677fb4c208811937bbf48f1570911de6e52a6068874e90b3489b211ba` |
| `src/target.h` | `077dff69391f69dbd4623858553dee7b5547a8c1edc0c75660e0aede9b15e429` |
| `src/wasm.c` | `4f69fba5ea1f335e95c7f030d970c4e89da84ee13c57d95879137cf96d8235bd` |

`FORMERS.md`, copied to `formers/tcc-json.md` in a generated language,
gives the status of each former. `docs/CAPABILITY.md` gives the host
facts.

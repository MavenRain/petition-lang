# Validation

## S3 checks, 2026-12-18 UTC

Run from the root on a host with the SQLite headers and library.
Use [PIN](../PIN). Force each compiler change.

```text
make -B check TCC=clang CC=clang
make -B check 'HOST=clang -O1 -g -fno-omit-frame-pointer -fsanitize=address,undefined -fno-sanitize-recover=all' CC=clang
make -B check TCC=tcc CC=clang
```

Each gate includes [the CLI tests](../test/s3.c) and
[the SQL tests](../test/transactions.c). Use `make check-store`
for those tests alone. See [the storage rules](STORE.md).

- The CLI ran 155 commands. It checked 17 complete refusal diagnostics.
  It compared names, hashes and callers after each failed content edit.
  The tests cover capture, alpha conversion, shadowing, equal objects
  with distinct slots, changed content and a refused target.
- The SQL tests ran 235 store commands with 116 expected failures.
  They imported, updated and verified 18 accepted files. All 78 inputs
  in the S2 safety, emission and kernel refusal lists failed import with
  the expected code. An unsuccessful first add left no schema.
- Three SHA-256 vectors and a fixed byte record check the encoding.
  Collision controls change the length or the last byte after zero
  bytes. The tests compare complete tables in both directions. A
  redirect between equal targets preserves the caller key and changes
  its dependency. Tests also cover a wrong domain, missing links,
  altered records and an unrelated database.
- An edit to `units` reached six bodies, one test, one contract and
  one proof. The edit pass retained 19 of 20 types. Updating `bound`
  with its constructor reached four bodies. The pass retained 18 types.
  The two dependent types required fresh checks. A change to `bound`
  alone failed at `shipment`. Reuse does not bypass the old context
  check or the final cold replay.
- The tests force failures in resolution, typing, conversion, safety,
  proofs, tests, contracts, object insertion, certificate removal,
  slot and binding writes, reference insertion, replay and commit.
  They check rollback and reject an extra write during rename. A
  successful edit removed six old certificate links. It retained
  14 links on other slots. No token authorizes a weight target.
- A read-only process saw the old key inside two writer transactions.
  Its held snapshot blocked the first commit. After rollback and
  release, the next commit succeeded and the reader saw the new state.
  The report limit test accepts 2,500 printed values and 500 unprinted
  functions. It refuses 400 extra printed values.

### Rename cost

The test uses SQLite 3.51.0 statement counters, the authorizer and
the total change count. Check the rows after each measurement.

| Direct callers | VM steps | Full scan steps | Reads of refs | Rows changed |
|---:|---:|---:|---:|---:|
| 0 | 118 | 0 | 0 | 1 |
| 1 | 118 | 0 | 0 | 1 |
| 32 | 118 | 0 | 0 | 1 |
| 1,024 | 118 | 0 | 0 | 1 |

These are SQLite instruction counts for this build. Index depth,
page activity and elapsed time can vary. No caller rows change.

### Transfer and prior checks

After a clean close with no journals, the CLI test moved the main
file alone and reopened it read-only. It checked the rows, digests,
relations and queries. A second test used 43 definitions from
inventory and the kernel computation file. TinyCC wrote the file.
Clang verified it after a move and renamed `stock` to `stockList`.
After a second move TinyCC verified the same content and new name.
Both moves preserved the file hash. This used one arm64 Darwin host.
Transfer to a different host and recovery after power loss remain
untested.

The S3 base includes the reserved `refl` check. The S2 command test
now runs 502 commands, 82 refusal files and 10 golden examples.
The original S2 results below describe the earlier handoff. The
remaining S2 groups kept their counts. The inventory total is 70.
The transport result is `point (fiber 18 2) 1`. The original entries
and trap still fail with empty stdout before a destination write.

## S2 checks, 2026-12-18 UTC

Run each command from the repository root. Use the versions in
[PIN](../PIN). Force the build when you change the C compiler.

```text
make -B check TCC=clang CC=clang
make -B check 'HOST=clang -O1 -g -fno-omit-frame-pointer -fsanitize=address,undefined -fno-sanitize-recover=all' CC=clang
make -B check TCC=tcc CC=clang
```

Each build ran the same checks on arm64 Darwin. Clang also checked
the C sources with `-Wextra -Wswitch-enum -Werror`. The gate checked
9 parse refusals, 24 type refusals, 27 evaluations, 2 build refusals,
6 regressions and 2 printer cases. The sanitizer run used AddressSanitizer
and UndefinedBehaviorSanitizer.

The [C command test](../test/s2.c) ran 497 commands. It checked 81
refusal inputs and 10 golden examples. See the [safety cases](../test/safety/expect.txt)
and the [kernel cases](../test/kernel/expect.txt). The test checks the
cause and source location. It requires failure, empty standard output,
an unchanged existing file and no new file on refusal. The cases include
[the original pair](../test/emit/trap.lang) and a generated document
that exceeds the output limit.

The [C interface test](../test/contract.c) checked 155 bijections,
727 transported points and 414 scalar calls. It enumerated each
permutation through five points and checked a case with eight points.
It set the reduction budget to zero after acceptance. The scalar
calls still returned the expected values. The test also checks
refusal at resource limits and access to output after failure.

### Overflow before and after S2

On the S1 tree, `check examples/entries.lang` passed. Both
`addPrice 18446744073709551615 1` and `scale 4294967296 4294967296`
printed `trap` and `EVAL_OVERFLOW`. Both returned status 0.
The original pair printed `pair 1 trap` without a diagnostic.
The first S2 command test on that compiler found 55 failures in
58 commands. The kit did not recognize the new proof types.

S2 checks all public entries before it selects a call. The first
failure in [entries.lang](../examples/entries.lang) is `EVAL_OVERFLOW`
at `addPrice`, line 2, column 76. The [isolated product](../test/safety/scale.lang)
fails at line 1, column 54. These diagnostics now precede execution.
The controls cover the maximum integer plus zero, subtraction with
a floor of zero, a bounded fold, the indexed probe and inventory.

Read [the safety argument](SAFETY.md) and [the kernel rules](KERNEL.md)
for scope and limits. This gate tests two finite profiles. It does
not establish general soundness or a guarantee for a future backend.

## S1 host checks, 2026-12-18 UTC

The base was the sole commit on `main`, `d905923`. The remote branch
and local history agreed on tree `092e0718b35bd28abaf70f4f82675abeddf886f4`.

`make check` and a forced `make -B check` passed on arm64 Darwin.
The eight groups below kept the same case counts. The sample still
checked, evaluated to 70 and produced nine JSON instances. The
gate now reads [the depth case](../test/parse/deep.lang) from disk.
[The input generator](../probe/inputs.lang) puts 1,100 parentheses
on each side of 1. The parser refused it with `PARSE_DEPTH`.
The diagnostic check and the scan for long dashes use `errgrep`.
The scan matched each long dash and skipped an ASCII hyphen.

The [S1 probes](../probe/CAPABILITY.md) run separately. They cover
the kit, SQLite and the GGUF header reader. Clang accepted both C
probes with warnings as errors. The SQLite test and synthetic GGUF
tests passed with the address and undefined behavior sanitizers.
TinyCC and the sanitized Clang build read the same
[standalone header](../probe/CAPABILITY.md#selected-standalone-fixture).
Both stopped at byte offset 7,535. This was a read-only metadata
check. No model ran.

The probes exposed the remaining run-time overflow. A passing kit
gate does not establish R1.

## S0 validation

On 2026-12-17, `make check` exited 0 on AArch64 Darwin with the
[tools in PIN](../PIN). TinyCC built build/langc. Clang checked the
sources with warnings treated as errors.

| Check | Cases |
|---|---:|
| Examples | 10 |
| Parser refusals | 9 |
| Checker refusals | 24 |
| Evaluations | 25 |
| JSON builds | 10 |
| Build refusals | 2 |
| Regressions | 6 |
| Printer regressions | 2 |

The gate reported zero failures. The [sample](../README.md#try-the-sample)
checked with `ok`. Evaluation gave `70`. The JSON had format version 1
and nine instances including stockTotal of type Nat with value 70.
These checks cover the kit only.

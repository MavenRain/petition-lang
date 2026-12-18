# Validation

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

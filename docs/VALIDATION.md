# S0 validation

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

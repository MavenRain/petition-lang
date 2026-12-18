# Host capabilities at S1

Tests ran on arm64 Darwin on 2026-12-18 UTC. The compiler source was
the S0 tree at `d905923f31ad45b7e94b39b2ddc181eeb085470c`. See
[the tool versions](../PIN) and [gate results](../docs/VALIDATION.md).
The kit emits JSON. The two C probes are separate programs.

## 1. Compiler commands

Run the kit from the checkout. A fresh `make -B check` built the domain
and compiler with TinyCC and ran the gate. The sample commands also
passed after that build.

| Command | Result |
|---|---|
| `build/langc check examples/inventory.lang` | Exit 0, `ok` |
| `build/langc eval examples/inventory.lang stockTotal` | Exit 0, `70` |
| `build/langc build examples/inventory.lang` | Exit 0, JSON on stdout |
| `build/langc build examples/formers.lang -o OUT` | Exit 0, file matched the golden JSON in the gate |

`eval` prints the normal form. There is no separate kit command to
run a JSON document as a program.

## 2. Inputs

Two file arguments to `check` gave exit 2 and
`langc: USAGE: -: too many arguments`. The driver accepts one program.
The compiled domain comes first. Place each guest definition after
its dependencies. The kit has no module import form.

## 3. Recursion and bounds

The gate checks the refusal code. These are direct probe results.

| File | Result |
|---|---|
| `examples/algebra.lang` | The limited unfold `down` gave `cons 5 (cons 4 (cons 3 nil))` |
| `test/check/rec.lang` | `langc: REFUSE_REC: loop: def rec is refused (rule R3); use fold or unfold` |
| `test/check/self.lang` | `langc: REFUSE_REC: loop: loop is this definition or a later one; a definition can use only earlier ones (rule R3)` |
| `test/check/later.lang` | `REFUSE_REC` on the forward reference to `late` |
| `test/parse/deep.lang` | `PARSE_DEPTH` at column 1019, limit 1,000 |

The kit permits structural folds over Nat, lists and domain families.
Its list unfold takes a step limit. Termination alone cannot exclude
arithmetic traps.

## 4. Nat

The kit provides `natAdd`, `natSub`, `natMul`, `natEq`, `natLe` and
a Nat fold. It uses unsigned 64-bit values. Define M as
18446744073709551615. The lexer refused M + 1 as a literal with
`LEX_NAT_RANGE`. The checker accepted [these functions](../examples/entries.lang).

| Call to `eval` | Output | Diagnostic |
|---|---|---|
| `discount 3 5` | 0 | None |
| `addPrice M 0` | 18446744073709551615 | None |
| `addPrice M 1` | `trap` | `EVAL_OVERFLOW` |
| `scale 4294967296 4294967296` | `trap` | `EVAL_OVERFLOW` |

All four calls returned exit 0. For M, pass its digits to the CLI.
S2 must reject the two unsafe definitions on their full input domains.
Checking the process exit code alone misses both failures.

## 5. Output

The JSON format version is 1. The inventory sample produced nine
instances, including `stockTotal` of type `Nat` with value 70.
The build refusal tests require empty stdout on failure. The writer
does not generate weights.

## 6. Cost on this host

Run the Errand compiler on [inputs.lang](inputs.lang) in a fresh
scratch directory. This is a different compiler from the kit driver.
Use the full paths to both compilers. The Errand entry `inputs`
writes `deep.lang`, `n100.lang` and `n1000.lang` there.

Each size file contains N independent definitions of the form
`def x0 : Nat := 0` with consecutive indices from zero.
For each row, use Darwin `/usr/bin/time -l` on the kit command.
Build to a new file with `-o`. Evaluate `x99` or `x999`.
Each cell gives elapsed seconds and peak resident bytes.

| Operation | N = 100 | N = 1,000 |
|---|---:|---:|
| Check | 0.00 s, 1,998,848 | 0.00 s, 3,637,248 |
| Build | 0.00 s, 2,113,536 | 0.00 s, 4,603,904 |
| Evaluate | 0.00 s, 1,949,696 | 0.01 s, 4,161,536 |

These are single runs on a shared machine. The timer printed hundredths
of a second. A displayed 0.00 does not mean zero work. The Errand
runner set a 120 s timeout per child, a 64 KiB stdout cap and a
32 KiB stderr cap. It did not impose a resident memory limit.

## 7. Parametric families

Only [the domain](../domain/domain.lang) may declare a family. Its
`Lot` takes a Nat index. The guest constructed `makeLot 3 250` and
checked the result at `Lot 3`. A guest family declaration in
`test/check/data.lang` gave `REFUSE_DATA`. The separate domain
[test in the gate](../test/regressions.js#L121-L124) also checked a
type parameter. Its `Box (A : Type 1)` admits `box (Type 0) Nat`.
These tests leave the proposed quotient formers and their laws open.

## 8. Sigma

`build/langc check probe/indexed.lang` accepted
[the dependent pair and its eta law](indexed.lang). Repacking
`witness p` with `payload p` gave `p` by `refl` for every pair in
`Sigma (size : Nat) (Lot size)`. The projection `selectedLot` evaluated
to `makeLot 3 250`. Use these projections. The kit grammar has no
Sigma pattern binder.

## 9. Equality

[The equality example](../examples/equality.lang) checked. It uses
`Eq A x y`, `refl`, `symm`, `trans`, `transport` and `cong`. Transport
along reflexivity evaluated to `fun P => fun u => u`. The index type
comes from A. This is the kit's equality. The probe supplies no evidence
of cubical paths, Glue or univalence.

## 10. Axioms

The kit has no axiom listing command. The inventory check passed.
`build/langc check test/check/axiom.lang` exited 1 with
`langc: REFUSE_AXIOM: magic: an axiom has no proof (rule R2)`.

## 11. SQLite

Run this in a writable scratch directory. Use the path to
[storage.c](storage.c) in place of the file name.

```text
tcc -std=c99 -Wall -Werror -lsqlite3 -run storage.c
```

TinyCC used SQLite 3.51.0 headers and library. On Darwin, the test
enables the Darwin declarations for `mkdtemp`. The first build with
only the POSIX feature macro could not see that declaration.

1. The probe made a private directory and an empty store. It selected
   DELETE journal mode and enabled foreign keys.
2. It committed a binary body and one binding. It checked the count
   and the exact bytes, including a zero byte.
3. It added a second body, moved the binding and observed the new
   value inside the transaction. A bad reference then gave
   `SQLITE_CONSTRAINT_FOREIGNKEY`. The transaction was still open.
4. An explicit rollback removed the new body and restored the old
   binding and bytes. The probe closed the store.
5. It moved the main file alone. The read-only connection saw the
   original rows. `integrity_check` returned `ok`. A deletion gave
   `SQLITE_READONLY`. The rows did not change. Cleanup found no
   side files.

This checks a closed file on one machine. SQLite describes the
[portable file and temporary journals](https://www.sqlite.org/onefile.html).
A different host, power loss, concurrent editing and S3 dependency
checks remain untested. On a failed check, roll back the whole update.
A failed statement can leave earlier writes in the transaction.

## 12. GGUF header

[The C reader](gguf-header.c) opens an existing regular file read-only.
It follows the [GGUF layout](https://github.com/ggml-org/ggml/blob/master/docs/gguf.md#file-structure).
The probe supports little-endian v3. It reads the fixed fields and
walks the metadata. It stops before the tensor directory. It never
loads weights or runs inference.

```text
tcc -std=c99 -Wall -Werror -run probe/gguf-header.c --self-test
tcc -std=c99 -Wall -Werror -run probe/gguf-header.c FILE
```

The probe bounds the header at 64 MiB and the pair count at 65,536.
It limits skipped values to 1,048,576 visits and array depth to eight.
It requires a printable architecture name of 1 to 127 bytes.
It checks lengths before advancing. It skips unneeded values without
checking their semantics. It does not validate a whole model.

The synthetic header ended at byte offset 147. The test left four
trailing bytes unread. All 147 shorter prefixes failed. Six changes
also failed. They altered the magic, version, pair count, array type,
array length or string length. A text file and a directory both gave
exit 1.

### Selected standalone fixture

On 2026-12-18 UTC the user selected `exact4mix.gguf` from the
[ROM demo](../docs/PLAN.md#7-gguf-target) and deferred insertion
into a base model. The fixture stays outside this repository.

| Observation | Value |
|---|---:|
| File size | 443,552 bytes |
| Format | GGUF v3, little-endian |
| First byte after the metadata | Offset 7,535 |
| Declared tensors | 12 |
| Metadata pairs | 22 |
| Metadata keys with the `petition.` prefix | 0 |
| `general.architecture` | `llama` |
| `general.file_type` | 2 |
| Blocks | 1 |
| Context length | 256 |
| Embedding length | 128 |
| Feed-forward length | 576 |

The first 24 bytes gave the same magic, version and counts in a
separate byte dump. The TinyCC and sanitized Clang builds agreed.
The file size, inode, mode and modification time were unchanged.
The probe did not read the tensor directory or payload. It cannot
identify every tensor's format, detect a tensor name collision,
establish recall, test insertion or certify any computation.
No archive material was built, imported or run.

## Consequences for S2

- Refuse possible overflow before evaluation or output. See section 4.
- Preserve the existing recursion and axiom checks. See sections 3 and 10.
- Test dependent equality directly. The kit's Sigma and Eq examples
  cover only the behavior in sections 8 and 9.
- Keep the three checks distinct. A valid header, a correct machine
  trace and exact transformer outputs require separate evidence.

# Validation

## PTZ4 checks

Run `make check-zk` to exercise the same [live profile](LIVE.md)
and file formats checked by `make check`. From a fresh checkout
`make build/s2-test` followed by `build/s2-test --zk4` runs the
two-process CLI examples. Use `make build/zk4-test` and then
`build/zk4-test --relations` for just the generator and equation
checks. These commands exercise software behavior and arithmetic.
The [generator assumption](LIVE.md#generator-assumption) and
quality of system randomness remain external to the tests.

`make check` and `make check-zk` include `make check-privacy-laws`.
Expect five parsed and typed definitions and three discharged laws
in [Privacy.lang](../proof/Privacy.lang). [Bounds.lang](../proof/Bounds.lang)
uses the kit profile, with 32 definitions and zero discharged laws.
It checks the lifetime totals using overflow preflight. For the [full theorem](../proof/README.md)
run `make check-privacy` with the pinned Lean toolchain installed.
This also checks the two-server model, compares six exact integers
between Petition and Lean and compares ten full
hex strings from the C and Lean implementations. Each of two
public seeds supplies three generator samples and the two widths
of point commitment. Together these encode 11,416 bytes.
The comparison includes rejected field words and every tag coordinate.

| Check | Local result on 2026-12-20 UTC |
|---|---|
| [Keccak-f](../test/keccak.c) | All 1,600 basis vectors, 32 inputs per chi row and bit, 24 round constants and all 25 lanes of the NIST SHA3-512 example matched |
| [Live arithmetic](../test/zk4_budget.h) | Upward bounds below `2^-257` for statistical soundness including binding, and `2^-197` for conditional honest verifier simulation |
| [Commitments and equations](../test/zk4_relations.h) | 26,143 checks on TinyCC, Clang and Clang with address and undefined behavior sanitizers. Includes all 1,600 inter-permutation links for each generator trace, verifier residual sums and `verify_lane` refusal classes |
| [Live exchanges](../test/zk4.c) | Accepted all three modes. Refused wrong versions, truncation, noncanonical fields in batches, replies and openings, changed points, folds, AIR and replies across lanes and passes, key reuse, and invalid channel/API calls |
| [Stack scrubbing](../test/zk4_scrub.c) | 59 checks verifying `zk_forget` scrubbing of secret row indices in `live_trace` and `z4_witness`, early padding exits in `zk4_open_output`, full-table scans in `z4_value_row`, and secret coin state in `z4_record` |
| [Entropy](../test/zk4_entropy.h) | Refused partial offers, failed value and point seeds, mask exhaustion, Pass 2 draws and each failed or exhausted verifier tape (including local `z4_key` checks before send) with pre-poisoned output buffers cleared |
| [CLI](../test/zk4_cli.h) | 152 commands, zero failures. Covers all modes, standalone and routed [reader](../test/zk4_reader.c) runs without the prover, SIGPIPE disconnect, PTY `isatty` refusal, `ENOENT`/`EACCES`/FIFO/symlink checks, and exact mode `0600` |

Including the socket tests, all three builds reported 26,462
checks. They counted 68,289,264 bytes from the prover for a
public result or predicate and 110,191,344 for a committed result.
They counted 1,595,392 bytes in the other direction for each mode.
Offer and private files were checked separately. The verifier
received no private file. See [the message format](LIVE.md#message-order).

Clang on arm64 reports 64,389,936 bytes for `LiveProver` and
60,330,856 bytes for `LiveVerifier`. The verifier's allocation
includes 52,297,728 bytes for the point commitments. The two
passes reuse the same allocations. These sizes exclude the
target, stack and transport. To reproduce them, run

```text
clang -std=c99 -Isrc -Xclang -fdump-record-layouts -fsyntax-only src/zk4_prove.c src/zk4_verify.c
```

Two earlier local runs used the initial 34 commands with different
builds at each endpoint. TinyCC proved to Clang and Clang proved
to TinyCC. The verifying build generated the offer and checked
the three modes. A separate `open` command used that same build
to recover the committed result from its private opening.
The separate reader used Clang with address and undefined
behavior sanitizers for both runs. Both had zero failures.

The full-table test commits and opens a result at every selector
position. It checks token 65,535, a 63-byte result and two rows
with empty results. The two empty results use the same label.
Zero strings of different lengths have distinct labels.

After the Keccak change, TinyCC and Clang each reproduced all six
[file fixtures](#ptz3-checks) below with the test entropy source.
Both concatenated groups matched the earlier bytes and SHA-256
values. The production builds still use the system entropy source.

An earlier optimized build passed `make check` on the initial
25,743 live checks and 34 commands. The mixed builds and
deterministic file comparisons were separate runs. To repeat the
optimized suite from the repository root, use

```text
make -B check TCC=clang CC=clang 'CFLAGS=-std=c99 -Wall -Werror -Isrc -O2'
```

## PTZ3 checks

Run `make check-zk` at the repository root. The main
`make check` gate includes the same private tests. These are
local correctness and arithmetic checks. Read the
[security argument and limits](POST-QUANTUM.md) separately.

| Check | Result on 2026-12-20 UTC |
|---|---|
| [Field, degree and FRI](../test/zk_math.c) | 37,035 checks, including each coefficient from K through 2K-1 and a fold-canceling degree K+1 case |
| [Private executions](../test/zk.c) | 30,868 checks across PTZ1, PTZ2 and [PTZ3](../test/zk3.h) |
| [CLI](../test/zk_cli.h) | 120 commands with zero failures, covering all three modes on standalone and routed targets |
| [Entropy](../test/zk_entropy.c) | Refused failed nonce, mask and salt draws, and stopped after 512 pools of rejected words with cleared output buffers |
| [Arithmetic](../test/zk3_budget.c) | The QROM soundness, honest ID and file simulation bounds pass with upward rounding |
| [Indexed example](../examples/private.lang) | 8 parsed, 8 typed, 2 laws discharged, canonical format and byte-for-byte [reference JSON](../test/json/private.json) |

The [independent transcript calculation](../test/zk3_oracle.h)
uses the test permutation to reconstruct the equation inputs,
both full challenge answers and every opened path on public,
committed and predicate files. It checks the order of field draws in all
32 pairs of committed circuits. It also checks duplicate draws,
exhaustion and the last byte of a tree's draw range. The
[mask test](../test/zk_relations.h) covers all 2,560 positions.
The tests exercise a 32-row table with empty and 63-byte
results. The [separate verifier](../test/forward_reader.c)
accepts all three PTZ3 modes and refuses a changed sibling.

In a separate 23-command test, TinyCC and Clang each proved
[choices](../examples/private.lang) at token 257 with the same
input opening. Each verified the other's three PTZ3 files.
The public and `nonempty` files measured 6,939,024 bytes each.
The two 8,526,224-byte committed files had distinct result IDs.
Both openings yielded `00ff`. The first roots differed in each
pair. The sanitizer build also verified all six files.

An additional local compatibility run used a compiler built
from `d395004` and the updated Clang build. Each produced a
PTZ1 file and both types of PTZ2 file for the other to verify.
The result openings gave `00ff`. A build with AddressSanitizer
and UndefinedBehaviorSanitizer verified all six files.

For a byte comparison, a separate test used the four-row
`setup()` in [zk.c](../test/zk.c) on arm64. In the test link
only, byte i from `z_entropy` was `i mod 251`, starting at
zero and continuing across calls. Read the mask pool as
little-endian words. Commit once to 257 and use the same
opening for the following proofs in order. First make PTZ1
public, PTZ2 committed and PTZ2 predicate `nonempty`. Then
make PTZ3 public, committed and `nonempty` without resetting
the byte counter. Hash just the three concatenated proof
buffers in each group. TinyCC and Clang matched byte for
byte. The first group also matched `d395004`.

| Group | Bytes | SHA-256 |
|---|---:|---|
| PTZ1 and PTZ2 | 15,525,000 | `75deeaa58dcef70d532dfed77f1573db76bd8d59ae6907868bb79d9df882aa25` |
| PTZ3 | 22,404,272 | `d835fff4f020f9432e5fc3108c4bdd64455693aff1f8d998893b3c076e871e3a` |

The reproducible byte source is strictly for this public test.
Keep the [OS entropy source](../src/zk_random.c) in real proofs.

With the [shared circuit](../src/zk_air.c), Clang's record layouts
give 63,022,456 bytes for `ZProver` and 6,716,720 for `ZVerifier`
on arm64. These are individual heap allocations. The caller's
proof buffer, target, stack and other process memory are separate.

To repeat the full checks use separate working directories for
each build. Run `make -B check`, `make -B check TCC=clang CC=clang`
and the following sanitizer configuration.

```text
make -B check 'HOST=clang -O1 -g -fno-omit-frame-pointer -fsanitize=address,undefined -fno-sanitize-recover=all' CC=clang
```

## S13 checks

These are the earlier [PTZ1 and PTZ2](ZERO-KNOWLEDGE.md) results,
before the addition of PTZ3. The private profiles
use separate wire formats and statements from PTS1 and PTF1.

| Test | Local result |
|---|---|
| [Field and FRI](../test/zk_math.c) | 32,935 checks, including direct polynomial evaluation, folding coefficients and a degree-K refusal |
| [Private execution](../test/zk.c) | 6,449 checks including the [equations and masking](../test/zk_relations.h), [all three disclosures](../test/zk_disclosure.h), a 32-row table, full membership list, empty output, stop at prediction 64 and cleared buffers after refusal |
| [Entropy failures](../test/zk_entropy.c) | Both nonce draws, mask draws and leaf draws failed closed with a test source |
| [Commands](../test/zk_cli.h) | 77 commands, 0 failures, standalone and routed |
| [Indexed example](../examples/private.lang) | 8 parsed, 8 typed, 2 laws discharged, canonical format and [reference JSON](../test/json/private.json) |

The [separate verifier](../test/forward_reader.c) checks a public
claim in each mode and opens a committed result without the prover,
entropy source, weight compiler or GGUF writer. It refuses a changed
path or opening.
The private tests compare two fresh proofs of one commitment
and two choices that return the same bytes. A change to the
expected commitment must fail even when the output matches. The
tests also pair an input with a different row's valid result
computation, check the shared selector and change a predicate to
another condition that admits exactly the same rows.

On 2026-12-20 UTC the TinyCC and Clang builds each proved the
same example for 65535 and `00ff`. Both proofs were 4,751,720
bytes. Their 360-byte headers matched and the first root differed.
Each build verified the other's file. The ASan and UBSan build
also verified both.

The same cross-build checks passed for PTZ2 with token 257.
Two 6,021,520-byte committed proofs had distinct commitments.
Both 128-byte result openings yielded `00ff`. Two 4,751,760-byte
`nonempty` proofs matched through the 400-byte header and differed
at the first root. See the [limits](ZERO-KNOWLEDGE.md#security-boundary)
before drawing any security conclusion from these checks.

## S12 checks

Run `make check-forward` for the [integer proof](FORWARD.md).
The full gate also runs the C tests and the command tests.
Use the [four forced commands](#s10-checks-2026-12-19-utc).
Each row gives one local `/usr/bin/time -l` result for
`make -B check` on 2026-12-19 to 2026-12-20 UTC. Other work
ran on this host. Use the times only for planning.

| Build | Exit | Seconds elapsed | Maximum resident bytes |
|---|---:|---:|---:|
| TinyCC | 0 | 785.02 | 140,492,800 |
| Clang | 0 | 578.24 | 50,806,784 |
| Strict ASan and UBSan | 0 | 910.78 | 300,498,944 |
| Default | 0 | 397.24 | 126,910,464 |

Each build passed 1,312,664 [forward checks](../test/forward.c).
These include 10 proofs, 173 refusals and three complete proof
reconstructions. The [command test](../test/forward_cli.h) ran
52 commands with no failures. The [separate reader](../test/forward_reader.c)
accepted the example and refused a changed RMS divisor. It links
without either prover, the PTF1 witness generator, the weight
compiler or the GGUF writer. It uses the S7 reader to check
the certificate.

The review added [signed rounding checks](../test/forward.c).
On row 1 the byte ff gives +3 in the first result lane and -3
in the ninth. With divisor 2 these round to +2 and -2. The
common lane and the first feedback lane give +1 and -1. Both
round to zero. Check the four inputs and results. Change each
rounded word separately and require `FW_AIR`. The updated suite
has 1,312,669 checks and 176 expected refusals.

The [integer reference](../test/forward_integer.h) reads the
coefficients at fixed offsets. It uses all 64 lanes. It finds
the nearest integer by search and resolves ties to even. It
computed 334 predictions and visited 214,811 hidden units.
It compared every live row with its own calculation. It also
compared each symbol and stop with S7, the S6 machine and the
record scan. The tests include immediate stop, all 256 feedback
bytes, token 65535 and a full 32 by 64 table. The last case
stops on prediction 64.

The [proof reference](../test/forward_oracle.h) uses direct
Lagrange sums and the S9 test permutation. It shares the field
arithmetic. It checks the quadratic part of the composition
separately. The linear part is zero on the whole domain for a
valid trace. The three byte comparisons cover a packed proof,
an empty output and a four-route insertion. Refusals include
changed rows, an excessive degree, a wrong quotient, a wrong
pair and a nonconstant last word. The test rebuilt commitments
for these cases. It also changed one byte per tensor in the
packed and dense layouts and updated the corresponding digests.

Each build gave the same [token 513 proof](FORWARD.md#example-for-token-513).
The focused and full strict builds had different executable
hashes. The cause remains open. Their example proofs matched
byte for byte.
Both the saved PTS1 machine proof and the new PTF1 proof passed
their own checks. Each verifier refused the other format. The
S9 tests still reported 98 proofs, 438 refusals and eight
reconstructions. The local service sample had 13 requests
and three simulated completions. The inventory, indexed image,
five overflow refusals and S10 reports matched the S11 checks.

| Guest | Parsed | Typed | Laws discharged | Result |
|---|---:|---:|---:|---|
| [Indexed execution](../test/forward/laws.lang) | 11 | 11 | 2 | Accepted |
| [Last prediction](../test/forward/last.lang) | 7 | 7 | 1 | Accepted |
| [Wrong route ID](../test/forward/wrong-slot.lang) | 5 | 4 | 0 | K_TYPE at 5:30 |
| [Wrong byte](../test/forward/wrong-output.lang) | 6 | 5 | 0 | K_ENDPOINT at 6:85 |

The strict and default builds used the constructed S8 four-route
image and [its source](../test/gguf/laws.lang). All four selected
proofs passed. The hashes for each route matched across builds.
Switching equal-key slots in either direction, using the one-route
image or checking any routed proof as a standalone proof gave
exit 1, empty stdout and `FW_HEADER`. The real base and
`exact4mix.gguf` remain open. PTF1 has only public inputs and
openings. No private-input or concrete security claim follows.

## S11 checks

Run `make check-service` for the local [service](SERVICE.md),
[registry draft](../discovery/server.json), [HTTP contract](../discovery/openapi.json),
[llms.txt](../discovery/llms.txt) and [funding draft](../discovery/funding.json).
The full gate runs both `check-tools` and `check-service`. Use
the [four forced commands](#s10-checks-2026-12-19-utc) from the
repository root. These are local observations on 2026-12-19 UTC.
Other work ran on the same machine. Do not rank the builds by
these times.

| Build | Exit | Seconds elapsed | Maximum resident bytes |
|---|---:|---:|---:|
| TinyCC | 0 | 209.31 | 121,438,208 |
| Clang | 0 | 205.59 | 51,380,224 |
| Strict ASan and UBSan | 0 | 546.04 | 244,809,728 |
| Default | 0 | 206.45 | 125,353,984 |

Each build passed the existing 5,143 source tool checks and
3,945 service checks. The service client ran 54 CLI commands
and read 86 HTTP and four MCP replies. It checked the status,
length, payment, report and counts. It tested both sides of
the limits and replayed the [guide](SERVICE.md#one-request).
The [draft checks](../test/discovery.h) compare both tool
schemas and server details with live local stdio replies.
They compare the draft prices and example responses with the
local HTTP bytes. No public registry or provider took part.

A separate client replayed the same sample through pipes on
the strict build. It checked 26 incomplete prefixes and read
all 13 replies before closing the input. The full responses
and usage line matched the TinyCC run. Restarting cleared the
record. An unwritable output gave exit 2 and no success record.

The inventory result was 70 with nine instances. The kernel
image was `point (fiber 18 2) 1`. All five overflow controls
gave the expected refusal. The JSON counts were 17/17/14 for
the kit laws, 5/5/3 for the indexed case and 5/3/1 for the
refusal. The format check wrote no output.

## S11-local-v1

The [local client](../test/service_cli.h) sent 13 requests to
`POST /v1/check` in one process. Three checks completed with
simulated payment. The [counting rule](SERVICE.md#counting-rule)
includes challenges and retries in requests. A successful reply
requires a fresh key and a fresh test ID. All prices here are
provisional. No real payment occurred.

Run `make -B check-service TCC=tcc CC=clang` from the root.
Then run `build/tools-test --measure`. The client reads the
[discount](../examples/skill/discount.lang), the [indexed guest](../test/tools/indexed.lang)
and the [refusal](../test/tools/refuse.lang) as bytes. SQLite
quotes each source for JSON. The other input has only a path
field. The server rejects it before authorization.

| Call | Key | Test ID | Input | HTTP | Decision |
|---:|---|---|---|---:|---|
| 1 | a | None | Discount | 402 | Required |
| 2 | a | sim-deny | Discount | 402 | Declined |
| 3 | a | sim-low | Discount | 402 | Declined |
| 4 | a | sim-eur | Discount | 402 | Declined |
| 5 | a | sim-unknown | Discount | 402 | Declined |
| 6 | a | sim-01 | Path | 400 | Skipped |
| 7 | a | sim-01 | Discount | 200 | Captured |
| 8 | a | sim-01 | Discount | 409 | Repeated |
| 9 | a | sim-02 | Indexed | 409 | Repeated key |
| 10 | b | sim-01 | Indexed | 409 | Repeated ID |
| 11 | b | sim-02 | Refusal | 422 | Released |
| 12 | b | sim-02 | Indexed | 200 | Captured |
| 13 | c | sim-03 | Discount | 200 | Captured |

The 402 replies quote USD 0.05. Each 200 includes an accepted
`petition-check-v1` report. Call 11 retains one discharged law
and reports `K_ENDPOINT` at 4:37. It leaves the payment available
for call 12. The two discount completions have different keys
and IDs. The test compares reports with independent file CLI calls.

The request stream has 4,906 bytes. The response stream has
4,040 bytes. A separate Errand read of the status lines, JSON
payment decisions, report results and captured IDs agreed with
the usage line. Do not add free CLI or MCP calls, boundary tests
or repeated gate runs to this sample. Live requests and paid uses
are unknown. This fixture gives no evidence of demand or revenue.

## S10 checks, 2026-12-19 UTC

Run `make check-tools` for the [source tools](TOOLS.md) and the
[local MCP server](MCP.md). The full gate includes this target.
Force a build when you change the compiler. Run each command
from the repository root.

```sh
/usr/bin/time -l make -B check TCC=tcc CC=clang
/usr/bin/time -l make -B check TCC=clang CC=clang
/usr/bin/time -l make -B check "HOST=clang -O1 -g -fno-omit-frame-pointer -fsanitize=address,undefined -fno-sanitize-recover=all" CC=clang
/usr/bin/time -l make -B check
```

| Build | Exit | Seconds elapsed | Maximum resident bytes |
|---|---:|---:|---:|
| TinyCC | 0 | 471.78 | 108,904,448 |
| Clang | 0 | 406.81 | 51,216,384 |
| Strict ASan and UBSan | 0 | 911.49 | 239,976,448 |
| Default | 0 | 430.13 | 133,251,072 |

Each row covers one build and its tests on the same Mac. Other
local work ran during the checks. Do not use these times to rank
the compilers. The table shows the runs before the review fix
for the invalid request ID in `src/tools/mcp.c`. That fix added
two protocol cases. All four builds ran again on the fixed tree
before the commit, with the counts below.

- The [C checks](../test/tools.c) ran the CLI 278 times. They
  compared 22 pairs of format results and read 60 check reports.
  They compared checked output bytes and selected evaluations
  before and after formatting. Refused input gave no formatted
  source. The cases include names, raw quoted bytes, comments,
  `PathP`, quantified laws and incomplete checks in both profiles.
- The [protocol tests](../test/mcp_cli.h) read 43 reply frames.
  SQLite read the JSON independently. Checks include framing,
  initialization, both tool schemas, malformed requests, size
  limits, recovery and agreement with the CLI. Each build passed
  all 5,143 source and protocol checks.
- A separate local comparison covered 49 accepted files and
  225 refusals. Both tools agreed with the CLI. A client with
  two open pipes read 15 replies from the TinyCC build before
  EOF. It split a UTF-8 character and a CRLF between writes.
  It checked both sides of the depth, value, member and ID limits.
- After each gate the kit reported 17 parsed definitions, 17
  typed definitions and 14 laws for [laws.lang](../examples/laws.lang).
  The [indexed example](../test/tools/indexed.lang) gave 5, 5 and
  3. The [refusal](../test/tools/refuse.lang) gave 5, 3 and 1
  with `K_ENDPOINT` at line 4, column 37.

See [the measured inputs](TOKENS.md) for the separate source
comparison. These tests used no network or model.

## S9 checks

Run `make check-stark` for the focused [machine proof](STARK.md)
checks. The full `make check` also runs them. Use `make -B` when
changing the host. The [math test](../test/stark_math.c) compares
256 input pairs with byte arithmetic and 90 framed hashes with a
separate permutation. The [sampler](../test/stark_sampler.c)
forces refusals, a last-attempt success and counter exhaustion.

The [C tests](../test/stark.c) check 98 proofs. They cover every
length from 0 through 63, a zero bound and all 32 addresses of a
4,404-byte table. Eight complete proofs match a separate public
reconstruction. The 438 refusals include changed feedback, high
degree, a wrong quotient, a wrong fold and a nonconstant final
word. These cases include freshly computed roots. The
[guest files](../test/stark/laws.lang) and [command tests](../test/stark_cli.h)
check the indices, empty and binary outputs, prior errors and
exclusive creation.

The focused strict build used Clang with ASan and UBSan. It passed
the 45 CLI checks. On the same host, the strict CLI and the
[separate verifier](../test/stark_reader.c) accepted the TinyCC
proof for token 513 at `snapshot` in `examples/lookup.lang`.
The separate reader refused changed feedback. The strict prover
reproduced all 28,168 bytes. The test uses an independently
computed PTN key. No cross-host, private-input, model or security
result follows.

## S8 checks, 2026-12-18 UTC

Use the [tools in PIN](../PIN) and a fresh database. Run from
the repository root. The S8 gates add the [GGUF profile](GGUF.md)
tests to the S7 gate. These are the commands.

```sh
make -B check TCC=tcc CC=clang
make -B check TCC=clang CC=clang
make -B check
```

The strict gate uses the same command with a `HOST` that adds
AddressSanitizer and UndefinedBehaviorSanitizer, with `CC=clang`.
Each gate ran with `/usr/bin/time -l` on one arm64 Mac. These
single observations include compilation and all tests.

| Build | Exit | Seconds elapsed | Maximum resident bytes |
|---|---:|---:|---:|
| TinyCC | 0 | 142.38 | 162,578,432 |
| Clang | 0 | 161.90 | 50,872,320 |
| Clang with both sanitizers | 0 | 392.32 | 252,739,584 |
| Default | 0 | 125.25 | 130,859,008 |

After each gate, five guest checks passed and five guest checks
were refused as expected.

The `plans` test in [gguf.c](../test/gguf.c) pins the location
of an unmatched route ID. The reader gives `G_ROUTE` at the u32
word of that ID in `petition.routes`, with the requested ID. The
test passed when it was added, so the location was already
correct. Only this route mismatch has a location check.

By USER ruling, S8 runs the 94 and 115 slot controls again.

### Open items

- Only the constructed bases have passed. The real base and
  `exact4mix.gguf` remain unchecked.
- The gate checks only the syntax of the fixture builder
  [gguf_base.c](../test/gguf_base.c). A separate run builds the
  fixture.
- The 107 slot control stays open. No record names the command
  that wrote its log.
- The `load` change check has a whole-second limit; see
  [GGUF.md](GGUF.md).

## S7 checks, 2026-12-18 UTC

Use the [tools in PIN](../PIN) and a fresh database. Run from
the repository root. The gate includes the [S6 controls](#s6-checks-2026-12-18-utc)
and the [standalone profile](WEIGHTS.md). These are the commands.

```sh
make -B check TCC=clang CC=clang
make -B check TCC=tcc CC=clang
make -B check 'HOST=clang -O1 -g -fno-omit-frame-pointer -fsanitize=address,undefined -fno-sanitize-recover=all' CC=clang
```

Use `make -B check-clang check-weights TCC=tcc CC=clang` for the
focused checks. Measure the complete gates with `/usr/bin/time -l`.
These single observations include compilation and all tests on
one arm64 Mac. The [bounds](WEIGHTS.md#bounds) give the argument
for termination.

| Build | Seconds elapsed | Maximum resident bytes |
|---|---:|---:|
| Clang | 73.02 | 51,757,056 |
| TinyCC | 83.65 | 150,306,816 |
| Clang with both sanitizers | 556.17 | 238,469,120 |

All three gates returned 0. The strict run reported no sanitizer
diagnostic. The [S6 results](#s6-checks-2026-12-18-utc) below
describe the previous rules.

### Before implementation

- The S6 gates passed with both builds. The closed file with 107
  definitions reproduced both stored hashes. The rules 5 reader
  refused a new copy of that rules 4 file with `STORE_VERSION`
  and no stdout. Schema 1 and PTN version 2 stay fixed.
- The [format and rules](WEIGHTS.md), guest laws, invalid inputs
  and independent C checks came first. The old checker refused
  `block` in [laws.lang](../test/weights/laws.lang) with `K_FORM`
  at 6:13. Store import refused it at 6:1-6:4. The C test needed
  `rom.h`. The initial CLI gate reported 113 failures in 161
  commands. No law changed to accept a bad endpoint.
- A separate link test found that the reader needed the writer's
  header function. The writer now assembles the certificate. The
  [reader test](../test/weight_reader.h) now links without the
  compiler, issuer or store codec. It constructs the entry record
  and its two dependency keys independently. A second test first
  lacked the body length. It now compares all 40,494 body bytes
  at the largest table with the external weight bytes.
- Clang static analysis flagged an extra read after a failed or
  short read. The reader now tests for excess after a full read.
  A second analysis of the eight driver, store, kernel and profile
  files gave no diagnostics.
- Importing the S7 laws after all 107 earlier declarations exposed
  a binder that hid the global `a` from computation.lang. The
  checker refused the edit with `K_SCOPE` at 7:14. The fresh copy
  kept its original hash. Renamed the address binder to `romAddr`
  throughout that path. Its type, quantifier and endpoints are
  unchanged up to this renaming.

### Stored calculation

- [Guest checks](../test/weights/laws.lang) keep the full trace,
  output, terminal state, first position, symbol and state in one
  indexed path at every address. The binary example checks both
  octets and the stop at their exact positions. The
  [dependent family](../test/weights/transport.lang) includes a
  square and reverse transport. A wrong table, wrong source of a
  move and false last case give `K_TYPE` at 8:33, `K_TRANSPORT` at
  9:41 and `K_ENDPOINT` at 9:18.
- The [C profile checks](../test/weights.c) build expected cuts,
  coefficients and cases from fresh input data. They cover every
  N from 1 through 32 and B from 0 through 63, all 256 byte values,
  empty and full rows, the 4,404-byte frame, adjacent invalid sizes
  and the full 16-bit token domain. On four fixtures a separate
  calculation expands the masked matrices and computes scores.
  The totals are 30,028,770 checks, 2,053 tables, 33,860 addresses
  and 100,485 predictions. These counts describe the fixtures.
  Each accepted artifact requires its own complete check.
- All 5,874 malformed cases failed. They include every shorter
  length of both files for a two-row fixture. The tests change
  the program, frame, route, limits, map, version, arithmetic,
  tensor identifiers, cuts, masks, shapes, signs, stop, padding
  and individual case fields. They recompute the digest on weight
  changes to test more than hash comparison.
- The [CLI](../test/weight_cli.h) ran 221 commands with 16 source
  refusals. Source failures precede file reads and writes. The
  checks require empty stdout, stable diagnostics, no creation
  and no change to a prior destination. They cover missing inputs,
  stream errors and input aliases. The three-row example gives a
  5,559-byte PTW and a 236-byte PTC with nine predictions.
- The [store](../test/weight_store.h) ran 77 commands with 33
  expected refusals. It checked alpha identity, rename, the
  external pair, changes with identical PIT bytes, stale or opaque
  links, trigger changes and rollback of all six tables. A failed
  law gives the path `romTable -> request -> byteLaw`. A successful
  table edit checked six bodies, one test, one contract and two
  proofs. The largest pair used 65,294 bytes. The final prediction
  used position 63. An extra byte made the link unusable.
- The two builds moved fresh closed databases with 94 definitions
  through S5 and 107 through S6. The second move also carried the
  certified S7 pair. Both returned the file command bytes, including
  after rename. A copy of the rules 5 file failed with
  `STORE_VERSION` on the saved rules 4 build. The host stayed the
  same. Cross-host transfer, power loss and recovery remain open.
- The joint store test also imports the eight S7 declarations.
  At 115 slots, `snapshot` and `romTable` have the same content
  key. Each needs its own link. Both keep the same bytes on an
  alpha edit and a rename. Changing one dependency later revokes
  the affected link and keeps the other one valid.
- A separate local C audit of the saved example linked only the
  reader, layer, S6 input and trace code and hash. TinyCC and
  sanitized Clang both refused all 44,472 single-bit changes to
  PTW with a refreshed digest. They also refused all 1,888
  single-bit changes to PTC. At each of the nine live positions
  the audit tried all 511 other nine-bit codes. It updated the
  result and the next feedback for byte substitutions. There
  were 2,295 `W_WINNER`, 774 `W_STOP` and 1,530 `W_SYMBOL`
  refusals. The unchanged pair passed before and after this
  audit. These counts are separate from `make check`.

### Kernel costs

| Source | Work | Report bytes | Arena bytes |
|---|---:|---:|---:|
| [Layer laws](../test/weights/laws.lang) | 21,659 | 2,250 | 786,432 |
| [Transport](../test/weights/transport.lang) | 100,213 | 4,918 | 1,184,112 |
| Full 32 rows, 4,267-byte frame, S6 laws and layer | 887,093 | 5,569 | 1,438,784 |
| Full 32 rows, 4,404-byte frame, S6 laws and layer | 888,326 | 6,117 | 1,449,744 |

The [C contract](../test/contract.c) keeps the original S6 cases.
It also checks the last address of each full table with the layer.
An arena one byte smaller than the measured need gives `OOM`
and no table or report. The exact size passes. Repeated layer
construction reaches the work cap with `K_BOUND`.

### Earlier gates

| Slice | CLI commands | CLI refusal fixtures | Store commands | Expected store refusals |
|---|---:|---:|---:|---:|
| S2 | 508 | 82 | - | - |
| S3 | 155 | 17 diagnostics | 235 | 116 |
| S4 | 313 | 57 | 104 | 65 |
| S5 | 240 | 43 | 98 | 56 |
| S6 | 803 | 84 | 85 | 35 |

The extra S5 pair of commands adds a record and then rejects it
with rule byte 4 and a fresh digest under basis 5. Keep all five
S5 replays, seven S4 replays, five S6 replays and both S3 readers.
The original total is 70. The swap gives point 1 of fibre 18
from point 0 of fibre 17. Both overflow controls keep empty
stdout. The S6 check retains 10,571,010 comparisons, 2,050 tables,
33,856 addresses, 557,907 predictions and 13,368 trace bit changes.

Trust the [bounded implementation](WEIGHTS.md#commands-and-store),
the S6 scan, the store and the local tools. This gives no model
run, GGUF route, cryptographic proof or general soundness result.

## S6 checks, 2026-12-18 UTC

Use the [tools in PIN](../PIN). All three forced gates returned 0
on one arm64 Mac. Each command recompiles the program and tests.

```sh
make -B check TCC=clang CC=clang
make -B check TCC=tcc CC=clang
make -B check 'HOST=clang -O1 -g -fno-omit-frame-pointer -fsanitize=address,undefined -fno-sanitize-recover=all' CC=clang
```

Run `make -B check-clang check-lookup TCC=tcc CC=clang` for the
focused checks and strict syntax gate. The following measurements
use `/usr/bin/time -l`. They include compilation. They are single
observations. The termination argument uses the [bounds](LOOKUP.md#bounds-and-refusals).

| Build | Seconds elapsed | Maximum resident bytes |
|---|---:|---:|
| Clang | 43.42 | 49,545,216 |
| TinyCC | 46.97 | 137,756,672 |
| Clang with both sanitizers | 818.55 | 247,431,168 |

The sanitizer gate reported no fault. Clang static analysis emitted
no diagnostics for 13 C files in the driver, lookup, kernel and store.

### Lookup evidence

- The [input and trace rules](LOOKUP.md) preceded implementation.
  Before S6, the checker refused `snapshot` in the [example](../examples/lookup.lang)
  with `K_FORM` at 4:16. The store refused `snap` in the [edit
  fixture](../test/store/lookup.lang). The new C interface tests
  lacked the machine header and checked table accessor. The first
  CLI run had 213 failures. The new transport fixture also used a
  reserved declaration name. Renamed that path to `issuePath`.
  The initial constructor name `stop` conflicted with the original
  algebra example. Checked the new laws with `stopAt` before
  introducing it. Kept the original program and all endpoints.
- The [guest laws](../test/lookup/laws.lang) check the first step
  at all addresses and a complete binary run. The example also
  checks the output, terminal state and complete trace in one
  indexed path for every address. The [transport cases](../test/lookup/transport.lang)
  use exact changing families, products and a square. A false
  last case and a field fixed at the first address both fail.
- The [independent C test](../test/lookup.c) builds the expected
  rows from source values. It checks every N from 1 through 32
  with every B from 0 through 63. It also checks two full tables
  with short and maximum names. It covers all 256 bytes and all
  65,536 possible two-byte inputs to one token map. It ran
  10,571,010 checks on 2,050 tables, 33,856 addresses and 557,907
  predictions. Empty and 63-byte records stop on predictions
  1 and 64. The maximum frame has 4,404 bytes.
- Each single-bit change in three 557-byte traces failed, 13,368
  changes in all. The tests include truncation at each offset,
  extra data, invalid initialization, position, index, feedback,
  payload and padding. They check early, missing, late and
  repeated stop and a request to resume a halted state.
- The [CLI suite](../test/lookup_cli.h) ran 803 commands with 84
  refusal fixtures and zero failures per gate. It checks all
  addresses of two 32-row programs against the generated bytes.
  It tests the raw file and guest literal readers. A bad source
  blocks access to an earlier valid table. Check the diagnostic,
  empty stdout and absent or unchanged output. Work, normal form
  and document limits each gave `K_BOUND` at a distinct site.
  The [example](../examples/lookup.lang) has a 79-byte snapshot.
  The host SHA-256 agreed with the displayed label. Token 513
  gave `output 00ff stop`. Its 85-byte trace agreed on stdout
  and disk. `check-trace` accepted it.

The [C interface checks](../test/contract.c) recorded these costs.
The arena column counts reserved chunk payload bytes. On both
full tables the exact recorded capacity succeeds. One byte less
gives `OOM`, no table and no report. A later false proof also
prevents publication.

| Input | Work units | Report bytes | Arena bytes |
|---|---:|---:|---:|
| Three-row example | 25,211 | 3,887 | 671,024 |
| Step laws | 14,507 | 4,073 | 674,912 |
| Transport | 21,891 | 6,794 | 812,624 |
| Store edits | 12,158 | 2,713 | 524,288 |
| Stored trace | 8,589 | 2,148 | 458,752 |
| 32 full rows, 4,267-byte frame | 676,954 | 557 | 1,367,328 |
| 32 full rows, 4,404-byte frame | 678,187 | 1,105 | 1,378,288 |

### Lookup records and earlier gates

The [lookup transaction suite](../test/lookup_store.h) ran 85
commands with 35 expected failures and five full replays. It
compares all six relations on rollback. Changing binder names or
renaming a binding preserved keys. Changing order, token, length,
payload, B or N reached eight definitions. The coordinated
repository edit reached ten. Each rechecked four proofs, one
test and one contract. A false endpoint gave `K_ENDPOINT` at
`requireBytes` 12:3. Changing only a different row gave
`K_TRACE_INDEX` at `savedTrace` 7:3 after rename. The stored
trace kept its exact source bytes. A target still gave `STORE_TARGET`.

Before changing rules, built a fresh S5 file with 94 definitions.
Rules 4 refused that rules 3 file with `STORE_VERSION` and empty
stdout. Its hash stayed the same. The record tests reject older
rules and versions. For S6, TinyCC stored inventory, computation,
cells, links and lookup, 107 definitions. Clang verified the
closed file, renamed a binding and closed it. TinyCC reopened and
verified it. Each move preserved the file hash. There was no
journal, WAL or shared memory file. Both builds ran on one Mac.
Transfer between hosts and recovery after power loss remain open.

| Suite per build | CLI commands | SQL commands | Other checks |
|---|---:|---:|---|
| S2 | 508 | - | 82 refusal fixtures, 13 golden examples |
| S3 | 155 | 235 | 17 diagnostics, 116 expected SQL failures, 2 reader observations |
| S4 | 313 | 104 | 57 refusal fixtures, 65 expected SQL failures, 7 replays |
| S5 | 240 | 96 | 43 refusal fixtures, 55 expected SQL failures, 5 replays |

Inventory still gives 70 and nine instances. The swap sends point
0 of fibre 17 to point 1 of fibre 18. The overflow controls refuse
`addPrice` at 2:76 and `big` at 2:35 with empty stdout. Existing
destinations retain their bytes. Absent ones stay absent. Rename
used 118 SQLite VM steps, one change and no full scan or reference
read at 0, 1, 32 and 1,024 callers. The collision, rollback and
reader checks passed. The finite checks retained 2,520 presentations,
both observations, actions, work and output refusals. The link tests
retained all 256 byte choices at 36 sites and 15,600 layouts.

Trust the parser, kernel, bounds, C arithmetic, byte and hash code,
the machine and reference scan, storage, SQLite and host I/O.
These checks give no general soundness or security result. There
is no weight certificate checker. A checked reference trace gives
no evidence about inference or a cryptographic proof.

## S5 checks, 2026-12-18 UTC

Use the [tools in PIN](../PIN). Each forced gate returned 0 on one
arm64 Mac. Use a new scratch directory for each store test.

```sh
make -B check TCC=clang CC=clang
make -B check TCC=tcc CC=clang
make -B check 'HOST=clang -O1 -g -fno-omit-frame-pointer -fsanitize=address,undefined -fno-sanitize-recover=all' CC=clang
```

For the focused tests use `make -B check-links TCC=tcc CC=clang`.
The full gate includes the byte, CLI, C interface and store checks.
These single measurements from `/usr/bin/time -l` include compilation.

| Build | Wall time in seconds | Maximum resident size in bytes |
|---|---:|---:|
| Clang | 30.69 | 55,164,928 |
| TinyCC | 25.21 | 122,617,856 |
| Clang with both sanitizers | 229.46 | 242,155,520 |

The sanitizer gate reported no fault. Static analysis first flagged
a layout result and the separate kit fold checks. Make success
explicit before reading the layout. Require the inferred type at
the fold checks. The existing `val_is` also checks for null.
The final Clang analysis emitted no diagnostics for the 15 C files.

### Link judgments

- Before the checker changes, the [guest laws](../test/links/laws.lang)
  failed at `Codebase`. A quoted example and the first link import
  failed with `LEX_CHAR`. The byte test lacked the new interface.
  During integration the old kit string fixture detected a changed
  diagnostic. It still requires `LEX_CHAR`. The kit refusal comes
  after the lexer and the parser, so their refusals come first. A
  quote without an end gives `LEX_QUOTE`. The two output failures
  now identify the specific limit.
- The eight guest laws use the [structural proof](LINKS.md#structural-checks).
  Check parse after render at the codebase and at the exact product
  of three indexed results. Check the canonical spelling, collection
  errors, choice of parse arm, projection, dependent path and inverse
  move. The [substitution cases](../test/links/substitution.lang)
  include a square and a varying parsed result.
- The [byte test](../test/links.c) ran 2,884,083 checks. It tries
  all 256 bytes at each of 36 sites. It checks 15,600 valid length
  and tag layouts, both case modes, short destinations, both name
  bounds, the exact prefix and suffixes, and malformed inputs.
  Minimum and maximum codebase lengths are 22 and 159. The maxima
  for issues, discussions and pulls are 166, 171 and 165.
- The [CLI test](../test/s2.c) ran 240 S5 commands. It checked
  38 [refusal sites](../test/links/expect.txt), a NUL in a
  membership claim and four generated bounds. The limits were
  syntax depth, work, report size and normal form size. They gave
  `K_BOUND` at `3:887`, `229:78`, `1202:26` and `5:189`.
  Each refusal kept stdout empty. Existing destination bytes
  stayed unchanged. A missing destination stayed absent.
  The [C interface](../test/contract.c) also rejects publication
  of an earlier link if a later dependent law fails.

All three builds gave these costs per successful kernel pass.
The arena column counts chunk payloads for the domain, source
syntax and checked program. It excludes the input buffer.

| Source | Work units | Report bytes | Arena bytes |
|---|---:|---:|---:|
| examples/links.lang | 5,667 | 3,560 | 531,600 |
| test/links/laws.lang | 133,501 | 2,540 | 727,232 |
| test/links/boundaries.lang | 9,327 | 5,828 | 573,520 |
| test/links/parse.lang | 3,145 | 1,745 | 524,288 |
| test/links/substitution.lang | 5,817 | 2,907 | 524,288 |

### Link records and earlier checks

- The [transaction tests](../test/transactions.c) ran 94 S5
  commands with 54 expected failures and five full file replays.
  The kernel, cell and link examples gave 85 definitions together.
  The decoder refused an old record version, an old rule number,
  incorrect lengths and an embedded quote even with matching keys.
  A legal record with a whole dot segment failed at the grammar.
  A parser error with a NUL in its input survived replay.
- In the ten-slot [edit test](../test/store/links.lang), binder
  changes and rename kept all keys and callers. A case-only edit
  changed six keys. The coordinated repository change replaced
  seven keys. Only three old certificate links remained.
  The [invalid edit](../test/store/link-failure.lang) gave
  `K_TYPE` at `linkPath: 2:4-2:12` in `test/store/link-alpha.lang`.
  The path was `project -> routeTo -> linkPath`. All six relations
  matched the prior state after rollback. Failed proof and
  obligation edits also rolled back.
- Before S5 the two builds checked a fresh 78-slot rules 2 file.
  Rules 2 refused rules 1. Rules 3 refused that closed rules 2
  file with `STORE_VERSION` and empty stdout. Its digest stayed
  fixed. With the new records, TinyCC wrote 94 slots including
  the inventory. Clang verified the file and renamed `stock` to
  `stockList`. TinyCC verified it again. The digest matched across
  each closed move. The `tickets` and `trips` keys and the eight
  callers of `project` stayed fixed. The target requests for
  `tickets` and `image` gave `STORE_TARGET`. There is no weight
  certificate checker.
- S4 retained 313 CLI commands, 57 refusal fixtures, 104 SQL
  commands, 65 expected failures and seven full replays. Both
  observations, the 2,520 valid binary presentations, the
  continuation, probe, action and monoid checks passed.
- S3 retained 155 CLI commands, 17 diagnostic checks, 235 SQL
  commands, 116 expected SQL failures and two reader observations.
  Query, collision and rollback checks passed. At 0, 1, 32 and
  1,024 callers the rename used 118 VM steps and changed one row.
  No full scan or read of `refs` occurred.
- S2 ran 506 commands with 82 refusals and 12 golden reports.
  Inventory gave 70. Point 0 of fibre 17 moved to point 1 of
  fibre 18. The original overflow refusals at `2:76` and `2:35`
  kept stdout empty and preserved destinations. All 155 bijections,
  727 point transports and 414 scalar calls passed.

All moves were on the same machine. Cross-host transfer, power
loss and recovery remain open. See [the trust boundary](LINKS.md#limits-and-trust).
The gate gives no general soundness or security result.

## S4 checks, 2026-12-18 UTC

Run each gate from the repository root. The [host](../PIN) was one
arm64 Mac. Each command forced a rebuild and returned 0.

```sh
make -B check TCC=clang CC=clang
make -B check TCC=tcc CC=clang
make -B check 'HOST=clang -O1 -g -fno-omit-frame-pointer -fsanitize=address,undefined -fno-sanitize-recover=all' CC=clang
```

The focused command is `make -B check-finite TCC=tcc CC=clang`.
It runs the finite part of the CLI and transaction tests and the
whole C contract test. The full gate includes these cases.

| Build | Wall time in seconds | Maximum resident size in bytes |
|---|---:|---:|
| Clang | 20.64 | 49,545,216 |
| TinyCC | 22.65 | 114,049,024 |
| Clang with both sanitizers | 209.70 | 237,355,008 |

These are single observations from `/usr/bin/time -l`. They include
compilation and all tests. The sanitizer run reported no fault.
Clang static analysis also gave no diagnostics on the four new
kernel files in C, kernel.c, term.c, twist.c, cube.c, and the store
files db.c, program.c and codec.c.

### Finite evidence

- Before implementation the old checker refused `View` with
  `K_FORM`. Substitution into paired execution observations failed
  with `K_TWIST`. The old store refused the first presentation.
  The [guest example](../examples/cells.lang) now computes the class
  (1,0) at fibre 41. Transport back gives (0,1) at fibre 40.
- The [CLI tests](../test/s2.c) ran 313 finite commands. They cover
  54 [listed refusals](../test/finite/expect.txt) with exact codes
  and sites and three generated bounds on syntax, work and output.
  Check, eval and build agree. Each refusal gives exit 1 and empty
  stdout. A previous destination keeps its bytes. A missing one stays
  absent. The [law files](../test/finite/) include 1,024 assignments
  for each associativity law and a 4,096-assignment lift comparison.
- The [C tests](../test/contract.c) checked all 2,520 balanced
  presentations and 20,160 positions. At one nonuniform ordering
  they compared all 64 raw continuations on eight inputs. Of all
  256 binary probes, 16 descended and 240 failed. The tests read
  both dual outputs for every passing row and position.
- For the two-element carrier they checked all 16 product tables,
  both proposed units and four possible twist rows. Four passed,
  112 failed the monoid laws and 12 failed the twist. Cyclic
  examples of sizes 1 through 6 checked 91 products. The guest
  also checked the six permutations and the absorbing projection.

The C test measured these successful kernel passes. The arena column
counts allocated chunk payloads. This includes space for the parsed
input and domain. It excludes headers and the separate source buffer.
The [bounds](CELLS.md#bounds-and-trust)
apply to each pass. Both compilers gave the same values.

| Source | Work units | Report bytes | Arena bytes |
|---|---:|---:|---:|
| examples/cells.lang | 7,572 | 4,741 | 636,448 |
| test/finite/monad.lang | 75,437 | 2,699 | 1,716,048 |
| test/finite/dual.lang | 125,641 | 3,686 | 1,737,568 |
| test/finite/action.lang | 41,251 | 5,754 | 973,936 |
| test/finite/interval.lang | 10,036 | 408 | 524,288 |
| test/finite/varying.lang | 290,295 | 3,864 | 4,343,728 |
| test/finite/projection.lang | 4,828 | 2,223 | 524,288 |

### Storage and prior gates

- The [SQL tests](../test/transactions.c) added 104 finite commands
  with 65 expected failures and seven full file replays. They also
  check both examples together. The first combined run detected a
  binder that hid the earlier definition q. The example now uses a
  fresh name. All 69 kernel definitions check in one context.
- Rename and binder changes preserved all ten keys in the observation
  test. A reverse row edit changed exactly six keys. A failing
  dependent path rolled back the entire edit. Both the broken
  product and the valid action that broke its contract rolled back.
  A change of raw positions with equal output classes changed four
  source keys. Each affected certificate link was removed.
- A new rules 2 file held 78 definitions. TinyCC wrote the file.
  Clang checked it, renamed stock to stockList and closed the file.
  TinyCC checked it again. The SHA-256 digest matched across each
  closed move. The stock key survived the rename. The answer key and
  four callers survived both moves. The old rules 1 scratch file
  gave `STORE_VERSION`. Target requests for image and answer gave
  `STORE_TARGET`. No weight certificate checker exists.
- S3 retained 155 CLI commands, 17 diagnostic checks, 235 SQL commands,
  116 expected SQL failures and two reader observations. At 0, 1,
  32 and 1,024 callers, rename took 118 VM steps, no full scan, no
  reads of refs and one changed row. The import tests still replay
  18 accepted files and reject 78 imports.
- S2 retained 82 refusal fixtures. With the new example it ran
  504 commands and checked 11 golden files. Inventory gave 70.
  Transport of point 0 at fibre 17 gave `point (fiber 18 2) 1`.
  The 155 bijections, 727 transported points, 414 scalar calls and
  the earlier kit and printer tests passed.

The checks cover bounded data on one host. Cross-host transfer,
power loss and other file locking implementations remain open.
These results imply no general soundness or security theorem.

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

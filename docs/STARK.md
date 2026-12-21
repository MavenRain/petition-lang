# Machine trace proof

Use the [S6 machine](LOOKUP.md) and a checked [S7 pair](WEIGHTS.md).
Profile 1 is a bounded transparent STARK with FRI. It opens each
point of each oracle. This costs more than a sampled check. It
lets the verifier check every equation for this small machine.

A proof covers one SELECT, each COUNT and EMIT, and the final
stop. The compiler checks the weights and certificate separately.
No model runs. Use [PTF1](FORWARD.md) for a separate proof of
the integer forward pass. The PTS1 equations below cover the
machine only.

**The input is recoverable.** The table, target, commitment and
output are public. The verifier can try at most 32 addresses.
The proof also contains the token. Do not use this profile for
a secret input. See [disclosure](#disclosure-and-reuse) and the
separate [private input profiles](ZERO-KNOWLEDGE.md), including
the opt-in [PTZ3 files](POST-QUANTUM.md) and
[PTZ4 live exchanges](LIVE.md).

## Commands

Use a checked source and two fresh target paths. Use a third new
path for the proof. Run these commands from the repository root.

```text
build/langc weights examples/lookup.lang snapshot -o build/example.ptw
build/langc certificate examples/lookup.lang snapshot build/example.ptw -o build/example.ptc
build/langc trace-commit examples/lookup.lang snapshot 513
build/langc prove-trace examples/lookup.lang snapshot 513 build/example.ptw build/example.ptc -o build/example.pts
build/langc verify-trace examples/lookup.lang snapshot COMMITMENT 00ff build/example.ptw build/example.ptc build/example.pts
```

Replace `COMMITMENT` with the 192 lower case hex digits from
`trace-commit`. Get the expected input and output independently
of the proof. The sample has two bytes, 00 and ff. Use one empty
argument for an empty output. Omit `-o NEW` to write binary proof
bytes to standard output. The checker prints `ok` only on success.
A refusal gives exit 1. Usage or file errors give exit 2.

The source must check first. Select the resolved table declaration.
Use one decimal token with no sign or leading zero. Require regular
input files. A new output uses exclusive creation after the prover
checks its own result. The commands have no store write operation.
They use record version 2 and checking rules 6.

## Judgment

The guest gives `a : Address t` and `runTrace a : Trace a`.
Check the [laws](../test/stark/laws.lang) over all addresses.
They relate the reference trace, machine, integer layer, output,
first step and final state. [Transport](../test/stark/transport.lang)
checks the changing family at an empty record. The
[last position](../test/stark/last.lang) exercises prediction 64.
A guest path gives no authority to issue a file proof.

The host takes a checked program P and immutable PIT1 table t.
It resolves the program key from the whole source. Check the
complete weight W and certificate C with `rom_check(P,W,C)`.
Use the selected table and its exact dependency key. A file cannot
supply the trusted key. In [the C API](../src/stark.h), the caller
supplies the result of that resolution and a prepared table.

The verifier takes (P, W, C, I, Y) separately from the proof. I is
the input commitment. Y is the claimed byte string, including its
length L. Require exactly one record j whose token u gives I.
Require its payload to equal Y. The required witness is the unique
ordered prediction trace at this address. Its first L rows emit Y
in order. Row L emits 256 and halts. There is no later prediction.

The [prover](../src/stark_prove.c) starts from the checked physical
trace. The [verifier](../src/stark_verify.c) reads openings. It
does not regenerate a proof or call the prover. The S7 target
check includes its own complete reference comparison.

## Bytes and domain separation

Write unsigned integers in big-endian order. The size unit is one
byte. Define H(tag,A,B) on two byte strings. Use these fields in
order.

```text
50 54 53 01 | u8 tag | u32 size(A) | A | u32 size(B) | B
```

Use [`KECCAK[832](N,768)`](../src/stark_hash.c) with 24 rounds,
a 96-byte rate and pad10*1. The first unused byte gets bit 0.
The last rate byte gets bit 7. Use a new block on an exact
boundary. Use little-endian byte order within the permutation
lanes. Take the first 96 bytes of the resulting state. There is
no SHA-3 or SHAKE suffix. This is the custom instance from
[SPEC section 7](../SPEC.md#s1-choice-for-the-192-bit-analysis).

| Tag | A | B |
|---:|---|---|
| 1 | 32-byte resolved key | Entire PIT1 frame |
| 2 | PTW | PTC |
| 3 | Result of tag 1 | u16 token |
| 4 | u8 tree, u16 index | One encoded point |
| 5 | u8 tree, u8 height, u16 index | Left digest then right digest |
| 6 | 360-byte statement | Prior roots then three counter bytes |

Use the full digest in each field. The fixed profile includes
the machine and decoding versions. Tag 1 includes the machine
and decoding bytes of PIT1. Tag 2 binds both complete files.

### Wire format

Use exactly 28,168 bytes. There are no variable cuts.

| Start | Bytes | Value |
|---:|---:|---|
| 0 | 8 | Hex 50 54 53 01 01 01 06 01 |
| 8 | 96 | Program digest, tag 1 |
| 104 | 96 | Target digest, tag 2 |
| 200 | 96 | Input commitment I, tag 3 |
| 296 | 64 | L, Y and zero fill to 63 payload slots |
| 360 | 448 | 64 rows of seven bytes each |
| 808 | 10,240 | 64 odd points, five base elements per point |
| 11,048 | 8,192 | 128 extension elements of the quotient |
| 19,240 | 864 | Nine roots in order |
| 20,104 | 8,064 | The six folded words in order |

The first eight bytes give PTS, format 1, machine 1, decoding 1,
log2 trace length 6 and log2 expansion 1. Check the whole header
against the expected statement. Each seven-byte row uses the
[S6 layout](LOOKUP.md#trace-format-1). Keep every S6 padding slot.
Extend the slots through row 63 with the same seven ff bytes.
The ordinal, position and halt use one byte each. The current input
and emission each use two. These five values are the even points.

## Field and domains

Use p = 2^251 + 17 * 2^192 + 1 from the specification. The base
field F uses 32 unsigned bytes per element. Refuse integers at
least p. Use E = F[v]/(v^2 - 3). Encode a + b v as a then b.
Since p is 5 modulo 12, 3 is a nonsquare. Use the
specified primality of p as a premise.

The [arithmetic](../src/stark_field.c) stores Montgomery residues
with R = 2^256. For an internal product, each word times a word
plus a word and carry fits in 64 bits. Each low word of the
accumulator can be cancelled because p is 1 modulo 2^32. All
partial sums are below p^2 + R p, less than R^2. After division
by R the result is below 2p. One subtraction suffices.

Let w = 3^((p-1)/128). Check w^64 = -1 and w^128 = 1. This gives
order exactly 128. Use D = (w^i) for i from 0 to 127, in order.
Use the even indices for the 64 trace points T. Their vanishing
polynomial is Z(X) = X^64 - 1. On the odd points Z is -2.

Interpolate each column on T. Evaluate it on all D. Use the
[inverse transform](../src/stark_fft.c) of all 128 values to
check that coefficients 64 through 127 are zero. Refuse a high
coefficient in any column before batching. Apply the same rule
from index 63 to each coordinate of the quotient.

## Execution constraints

Write (J,P,C,S,H) for ordinal, position, current input, emitted
symbol and halt. A prime indicates evaluation at w^2 X. At row i
let F0 be 1 at i = 0, M be 1 at i < L and A be 1 at i <= L.
They are zero elsewhere. The public columns are fixed as follows.

| Row | J0 | P0 | S0 | H0 |
|---|---:|---:|---:|---:|
| i < L | j | i | Y[i] | 0 |
| i = L | j | i | 256 | 1 |
| i > L | 255 | 255 | 65535 | 255 |

Interpolate the seven public columns on T with degree below 64.
Use token t0 from the unique selected record. Form these residuals
in this order.

```text
c0 = J - J0
c1 = P - P0
c2 = F0 (C - t0)
c3 = M (C' - S)
c4 = (1 - A) (C - 65535)
c5 = S - S0
c6 = H - H0
c7 = M (P' - P - 1)
```

Check all eight at each point of T. Row 0 has current input t0.
For i < L the emission must equal Y[i]. Feedback forces the next
input and position. M is zero on the last slot, including when
L = 63. The stop has no successor. With L = 0 the first row is
the stop. All later rows are fixed padding. This proves uniqueness
by induction and gives the S6 final state. Conversely the S6 rows
satisfy each equation. The largest encoded word is 65,535. Each
comparison is an equality of bounded words or an increment within
64 positions. None can wrap modulo p.

## Commitment and FRI order

Commit to each complete vector in increasing domain index. At a
trace leaf use five 32-byte elements in column order, even for a
compact row. At each other leaf use one extension element. Use
tag 4 for leaves. Hash adjacent pairs with tag 5 until one root
remains. Height 1 is the first level above the leaves. Indices
start at 0 on each level.

For a challenge after k roots, use tag 6 with the ordered roots
0 through k-1 followed by three bytes. They are k, coordinate
(0 then 1) and attempt (0 through 127). Take the first 32 output
bytes. Clear the high four bits and reject values at least p.
Restart the counter for the second coordinate. Refuse if either
counter is exhausted. On independent uniform blocks, conditioning
on success gives uniform coordinates. Each candidate is accepted
with probability above 1/2. This calculation concerns sampling
only. No random permutation premise is needed for the exact
checks below.

1. Tree 0 commits to the five trace columns. Derive alpha after
   that root. Let B be the sum of alpha^i c_i for i from 0 to 7.
   Use E for the coefficients. Each product has degree at most
   126. All c_i vanish on T, so Z divides B.
2. On the odd points divide B by -2. Interpolate Q from these
   64 values. Tree 1 commits to Q on D. Require degree at most
   62. Check Z Q = B on all odd points. It holds on T by the
   individual checks. A polynomial of degree at most 126 that
   vanishes at 128 distinct points is zero.
3. Derive beta after two roots. With trace columns T0 through T4,
   form V = Q + beta T0 + beta^2 T1 + beta^3 T2 + beta^4 T3 +
   beta^5 T4. Check tree 2 on this vector.
4. At round r from 0 to 5 use the challenge after 3+r roots.
   The current domain has n = 128 / 2^r points. For i below n/2
   take x = w^(i 2^r), a = V[i] and b = V[i+n/2]. Check this
   value at x^2 in the next word.

```text
Vnext[i] = (a + b)/2 + challenge (a - b)/(2 x)
```

   Commit the next word in tree 3+r. It replaces V. The sizes are
   64, 32, 16, 8, 4 and 2 points. Check all 126 pairs. The last
   two values must agree. Each fold combines the even and odd
   parts of the preceding polynomial. It takes a degree below
   2d to a degree below d. A degree below 64 thus gives a
   constant after six folds.

The wire groups all roots before the folded words. A challenge
uses only its specified prefix. The verifier recomputes each
root from complete openings. The final word has its own root.
No lookup uses an index from a proof.

## Exact check and limits

Consider the relation above for an externally fixed checked
program, target, commitment and output. Assume exact field and
byte operations, the S6 table invariants, correct source resolution
and a correct S7 certificate check. The proof is a classical byte
string. Account for a false acceptance under these premises.

| Term | Contribution | Reason |
|---|---:|---|
| Arithmetization | 0 | All eight equations hold separately on all rows. Induction fixes every word. |
| Low degree | 0 | All column coefficients and both quotient coordinates are checked to their bounds. Every FRI pair is checked. |
| Commitment openings | 0 | Each oracle has one complete vector. All uses read that vector. No authentication path substitutes for a missing value. |
| Noninteractive challenges | 0 | The first three checks hold for every possible sequence of challenges, including zero and repeated challenges. |

The sum is zero for the stated decision. For any finite number of
adaptive submissions, the set of accepted false instances is
empty under the same premises. This argument counts no unqueried
leaves. It needs no bound on the number of classical or quantum
queries used to choose the submitted bytes. A collision cannot
replace the expected table, its exact checked target or an
unchecked row. Two matching input commitments in one table cause
refusal. The argument applies even if the protocol hashes are
treated as arbitrary deterministic functions with their given
interfaces. It gives no guarantee of successful issuance in that
model.

These statements concern the checked relation only. They give no
bound for trusting a digest in place of an external program or
certificate, identifying an original source by its store key alone,
the concrete hash against a quantum adversary, or implementation
defects. The 192-bit post-quantum goal stays in SPEC. There is no
security rating, general quantum reduction or result for sampled
openings here.

### Resource bounds

The verifier accepts one proof size. The target limits are 40,590
and 24,704 bytes. The table has at most 4,404 bytes and 32 rows.
The S7 comparison covers at most 2,048 predictions. The proof
workspace has 128 domain elements, 640 trace elements, 256
extension elements and nine digests. File sizes never control
these arrays. The check uses nine trees, with 510 leaves and
501 internal nodes. There are eight extension challenges and
at most 2,048 candidate blocks. There is no retry after the cap.

One verification uses at most 3,093 protocol hashes. Count 34 for
the program, target and possible inputs, 1,011 tree hashes and
2,048 candidate hashes. A framed hash of n bytes needs
floor(n/96)+1 permutations. The corresponding upper bounds are
792, 2,141 and 17,408 permutations. For the last term, each
prefix of k roots needs k+4 permutations per attempt. The total
is 20,341. These counts exclude source resolution and the
separate S7 checks.

## Disclosure and reuse

All columns are public. There is no private column and no mask.
Use this model only for public tables and public executions.
The proof size is fixed. The header discloses the output length
and bytes. The first row discloses the ordinal and token. All
feedback and the stop are visible. The input commitment also
permits enumeration without a proof. Repetition is linkable.
The target sizes and timing can disclose information. This
profile provides no protection for those observations.

For a valid statement, enumerate the table tokens and recompute
I. There is one match. Use the row, token and Y to recover all
64 rows. Interpolation fixes the other points. Each root then
fixes the next challenge. The quotient is unique by its degree.
Every folded word is determined by the preceding word. Canonical
encoding therefore fixes all the proof bytes. Reconstruction
requires no information beyond the public inputs. A failed
counter search or ambiguous match causes refusal. This argument
does not provide secrecy for the public inputs.

The [independent constructor](../test/stark_oracle.h) walks the
PIT1 bytes. It uses a separate permutation and framing, direct
Lagrange sums, a separate quotient calculation and separate FRI
folds. It compares all bytes and constructs inconsistent proofs
with fresh roots. It shares base and extension arithmetic with
the implementation. The [arithmetic check](../test/stark_math.c)
uses a second byte calculation. The [sampler check](../test/stark_sampler.c)
forces rejection and exhaustion. See [validation](VALIDATION.md#s9-checks).

## Refusal codes

| Code | Check |
|---|---|
| SP_SIZE | Exact proof length |
| SP_TARGET | Resolved target and S7 check |
| SP_INPUT, SP_OUTPUT | Canonical input, unique selection and exact output |
| SP_HEADER | All 360 public bytes |
| SP_FIELD | Canonical field encoding |
| SP_AIR | The eight row equations |
| SP_DEGREE | All trace and quotient degrees |
| SP_ROOT | A complete ordered commitment |
| SP_QUOTIENT | The polynomial identity off the trace domain |
| SP_FOLD, SP_FINAL | The pair equations and terminal constant |
| SP_BUDGET, SP_MEMORY | Domain, counter or fixed workspace |

The CLI can give an earlier source, file or S7 diagnostic.
For example, a short PTC gives `W_SIZE` before a proof read.

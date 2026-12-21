# Public integer forward proof

Use PTF version 1 for one input to one [profile 1 block](WEIGHTS.md).
A proof covers each prediction through stop. The input token, all
intermediate values and the output are public. Do not use this
format for private data. The [private lookup proofs](ZERO-KNOWLEDGE.md)
bind a private input to a public output, a committed output or a
predicate. [PTZ3 files](POST-QUANTUM.md) and
[PTZ4 live sessions](LIVE.md) support all three modes.

| Check | What it establishes |
|---|---|
| [PTR1](LOOKUP.md#trace-format-1) | A local record of the SELECT, COUNT and EMIT steps |
| [PTW1 and PTC1](WEIGHTS.md#total-check-and-feedback) | The stored coefficients give the reference decisions at every allowed address |
| [GGUF](GGUF.md#preservation-and-selection) | The file preserves the original bytes and contains the requested blocks |
| [PTS1](STARK.md) | A STARK with FRI for one public machine run |
| PTF1 | A separate STARK with FRI for the integer layer, feedback and stop on one public run |

The PTF1 verifier reads the layer openings. It does not accept a
machine proof, certificate or saved trace in their place. The
standalone statement uses the checked pair. The inserted statement
also checks the base, the complete new file and the selected route.
Prove each requested execution separately. A proof for one block
does not cover a sequence of blocks.

## Commands

Run from the repository root. Use fresh output names. Start with
the [standalone pair](../README.md#check-standalone-weights).

```text
build/langc trace-commit examples/lookup.lang snapshot 513
build/langc prove-forward examples/lookup.lang snapshot 513 build/example.ptw build/example.ptc -o build/example.ptf
build/langc verify-forward examples/lookup.lang snapshot COMMITMENT 00ff build/example.ptw build/example.ptc build/example.ptf
```

Use the 192 lower case hex digits from the first command in place
of COMMITMENT. Get both the input and the expected output outside
the proof. Token 513 gives bytes 00 and ff. Use one empty argument
for the zero-length output of token 257. Exclude stop from the
output argument. Use a single decimal token with no leading zero
or sign. A successful verifier prints `ok` and one newline.

For an insertion, replace the two target paths with the entire
request for [check-gguf](GGUF.md#scope-and-requests). Put
`--gguf` before it. For example, given a checked base and its
two-route image, use the same ordered groups in both commands.
Here both names denote the same content at distinct source slots.

```text
build/langc prove-forward test/forward/laws.lang duplicate 513 --gguf BASE FILE 1 cases W C 255 duplicate W C -o NEW
build/langc verify-forward test/forward/laws.lang duplicate COMMITMENT 00ff --gguf BASE FILE 1 cases W C 255 duplicate W C NEW
```

BASE and FILE are the two regular input files. W and C are the
paths to the checked PTW and PTC. The selected name must occur
once. In this example `duplicate` selects ID 255 and slot 4. An
equal key at slot 3 cannot select slot 4. Accept one through four
groups with distinct slots and increasing IDs from 1 to 255.
No default route exists. The CLI uses source slots. There is no
store write or proof registration.

The commands first check the source. Supply stable regular files.
The prover checks its own result before it opens a new destination
with exclusive creation. Omit `-o NEW` for binary stdout. A refusal
gives exit 1, empty stdout and no new file. Usage and host I/O
errors give exit 2. A failed output stream can contain partial data.
Keep the inputs and directory stable until the command ends.

## Public statement

The [C interface](../src/forward.h) takes a resolved program and
prepared immutable table. Use separate valid objects and a disjoint
proof buffer. The caller supplies the checked dependency key, the
complete ordered PIT1 map and table, both complete target files,
an input commitment and the claimed bytes with their length L.
In GGUF mode supply both images, the entire resolved request and
the selected ID. Each entry has its own key, table, slot and pair.
The [reader](../src/gguf_reader.c) verifies preservation. It gathers
all dense tensors, including the masked zeros. It compares the
recovered PTW and embedded PTC byte for byte with the supplied
pair for each route. Use those same immutable bytes for the proof.
The original tensors have no execution rule here.

The [statement check](../src/forward_claim.c) uses record version 2,
rules 6, machine 1, decoding 1 and integer profile 1. Keep schema 2.
Require the single inner route to block 1, the complete PTW directory,
all 13 masks and all coefficients. Check the certificate across the
whole table. Check the key and snapshot, each map entry and the
bounds. Match the [input commitment](STARK.md#bytes-and-domain-separation)
at exactly one token u at ordinal j. Require the external output
Y to equal the payload there. A missing or ambiguous match fails.

The [witness calculation](../src/forward_witness.c) takes the checked
coefficient block and u. No table payload, case list, trace or
claimed length selects a gate, a down column or a logit. Each
winning byte supplies the next input. The [verifier](../src/forward_verify.c)
uses its own openings and equations. It links without the witness
calculation, either prover, the weight compiler or the GGUF writer.
The common target check still includes the S7 reader and S6 scan.

The [guest laws](../test/forward/laws.lang) compare both integer
traces, the machine, the record scan, the output and the halt at
the exact address. The [last step](../test/forward/last.lang)
checks the final byte and stop at the largest bound. Guest laws
cannot issue a file proof. No kernel or store format changes.

## Format 1

Require 1,399,240 bytes. All multi-byte numbers in the proof are
big-endian. No alignment bytes, alternate versions or trailer
are legal. The header has 360 bytes. Use H with the exact
[PTS1 framing and permutation](STARK.md#bytes-and-domain-separation).
Keep the PTS family prefix in H. The protocol header, purpose tags
and tree numbers below distinguish the new statement.

| Start | Bytes | Value |
|---:|---:|---|
| 0 | 4 | Hex 50 54 46 01 |
| 4 | 4 | Count, selected ID and two-byte slot |
| 8 | 96 | Program digest H(1, key, entire PIT1) |
| 104 | 96 | Target binding below |
| 200 | 96 | H(3, program digest, two-byte token) |
| 296 | 64 | One byte L, then Y and zero fill to 63 bytes |
| 360 | 81,280 | 64 rows of 635 two-byte words |
| 81,640 | 1,300,480 | 64 odd points, 635 field elements per point |
| 1,382,120 | 8,192 | 128 extension elements for the quotient |
| 1,390,312 | 864 | Nine ordered roots |
| 1,391,176 | 8,064 | Six folded words with 126 extension elements in all |

For the standalone pair use count 0, ID 1 and slot 0. Put
T = H(2, PTW, PTC) at 104. For a checked insertion use its
positive count, ID and slot. Put H(8, T, H(7, BASE, FILE))
at 104. Hash the complete files. A change in another valid
addition changes the bound input to H. Recompute and compare
the entire header. The proof supplies no trusted selection.

At the 64 trace points use unsigned encoding for column 2. Use
signed two's complement for all other columns. Decode each word
into a signed 32-bit value before field conversion. Rows p from
0 through L are live.
After row L every word is zero, even beyond the context bound.
This padding is specific to PTF1. The [PTR1](LOOKUP.md#trace-format-1)
and [PTS1](STARK.md#wire-format) row padding stays seven ff bytes.

## Opened integer rows

Use N in 1 to 32 and B in 0 to 63. Use P = B+1, Hdim = NP,
and D = 64. The input is one token from the checked 16-bit map.
Reserve P independent context slots and P predictions. A live
row p uses p+1 slots. It emits Y[p] if p < L. Row L emits
256 and halts. There is no feedback from stop.

Use the [coefficient layout](WEIGHTS.md#coefficients) unchanged.
Each signed I8 code has scale 1 and no fractional bits. Read byte
b as b for b below 128 and as b-256 otherwise. Multiply before
adding in increasing column order. Use signed 32-bit products,
sums and quotients at scale 1. For a division by d > 0, divide
the magnitude. Increment when twice the remainder exceeds d,
or equals d with odd quotient. Restore the sign. Only the RMS
divisor uses a ceiling. For a sum of squares S require the
least positive d with 64 d squared at least S.

The first 16 retained lanes, in order, are A[j], X[0..5], C and
F[0..7]. The next nine lanes are Y[0..8] of the layer. Call the
latter result lanes to distinguish them from the claimed bytes Y.
All indices in the following table start at zero.

| Columns | Meaning |
|---|---|
| 0 to 5 | Ordinal J, position Pn, current input U, symbol Z, halt Ht, context size Cn |
| 6 to 21 | Token plus absolute position E |
| 22, 23, 24 to 39 | S1, d1, normalized vector V1 |
| 40 to 44 | Query Q, key K, value V, first key K0 and first value V0 |
| 45 to 48 | Current score Self, greatest score High, winning slot Best, attention projection O |
| 49 to 64 | First residual R |
| 65, 66, 67 to 82 | S2, d2, normalized vector V2 |
| 83 | Selected address up projection Up |
| 84 to 147 | Gate G[q] |
| 148 to 211 | Clamp Dq[q] |
| 212 to 275 | Hard SiLU A[q] |
| 276 to 339 | Selected hidden product Bq[q] |
| 340 to 348 | Down projection W, also the result lanes of the second residual |
| 349, 350, 351 to 375 | S3, d3, normalized vector V3 of 25 lanes |
| 376 to 632 | One logit for each z from 0 through 256 |
| 633, 634 | Highest and second highest scores |

### Example for token 513

Use the standalone commands above. The output field at byte 296
starts with hex 02 00 ff. Each row occupies 1,270 bytes. To find
column c in a row, add 2c to its start. The ordinal is 1. Read
the sums at columns 22, 65 and 349. The final divisor is at 350.

| Start | Position | Input | Symbol | Halt | S1 | S2 | S3 | d3 |
|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| 360 | 0 | 513 | 0 | 0 | 8 | 11 | 335 | 3 |
| 1,630 | 1 | 0 | 255 | 0 | 15 | 16 | 97 | 2 |
| 2,900 | 2 | 255 | 256 | 1 | 15 | 16 | 97 | 2 |

Each of these rows ends with 18 and 14. Zero fill starts at byte
4,170 and ends before byte 81,640. The entire example proof has
SHA-256 `cfa3413b140c202bdf1ce1f4c45a685393cb543f3f3b6cea2df9f59326416beb`.
This checksum identifies the example. Use the verifier for the
relation.

### Reconstruction of omitted lanes

The [mask check](../src/rom_reader.c) precedes the first use of
a coefficient. The following reduction depends on that check.

1. In the address lanes only A[j] can be nonzero. A feedback
   embedding has no address component. The value and output
   matrices of attention are diagonal on these lanes. Neither
   operation adds an address elsewhere. The last eight lanes
   of the block are always zero. The result lanes start at zero
   and only the down matrix can change them.
2. Q and K have only lane zero. The first key is 1. Every
   subsequent key is 0. Q is always 8. The causal scores are
   exactly 1 at slot zero and 0 at each later visible slot.
   At p = 0 there is only one score. The two carried columns
   retain the first K and V. All other K and V entries are zero.
   The first slot wins uniquely. No future slot participates.
3. At hidden index h = aP+q the seven gate coefficients depend
   only on q. Check this for all h. Every up coefficient is 1.
   The up projection is zero for a different from j. Therefore
   the hidden product is Bq[q] for a = j and zero otherwise.
   This determines even those units that cannot contribute to
   W. Columns for q at least P are zero. The writer computes
   all Hdim units. The verifier uses their exact factorization.
4. The first residual contributes zero in the result lanes.
   The down projection contributes zero elsewhere. The second
   residual is the concatenation of R and W in the retained
   lanes. Every other coordinate is zero. Use all 257 output
   rows. Never select a score from a claimed answer.

## Bounds and rounding

Apply the [S7 bounds](WEIGHTS.md#bounds) before narrowing.
The calculations below also justify the short division equations.
They hold at the trace points. The other coset uses polynomial
evaluation only.

| Quantity | First prediction | Later live prediction |
|---|---:|---:|
| S1, d1 | 8, 1 | 15, 1 |
| S2, d2 | 11, 1 | 16, 1 |
| Up | 2 | 1 |
| One nonzero hidden product | 6 | 3 |
| Each absolute result coordinate | 6 | 3 |
| S3, d3 | 335, 3 | 97, 2 |
| Normalized A[j] | 1 | 0 |
| Each normalized absolute result coordinate | 2 | 2 |

The first two gains and all final gains are 1. The absolute
embedding entries are at most 1. The query-key product is 8 or
0. Divide it exactly by 8. The first residual has A[j] equal
to 2 at p = 0 and 1 later. The first two normalizations are
exact. Each position uses six low bits. If p and q differ in
b bits, the gate is 3-6b. Its first six terms have absolute
partial sums at most 18. The last term is -15. The range is
-33 to 3. Clamp gate+3 to 0 through 6. The product of gate and
clamp is 18 when p = q and zero otherwise. Divide exactly by
6. These operations implement hard SiLU. Causal hard attention
uses no exponentials or softmax.

The only nonzero hidden product is at jP+p. The down partial
sums have magnitude at most 6. Each live column has nine signs.
The last square sum is S2 plus nine times 36 or nine times 9.
The largest threshold is 576. With d3 = 3, 2/3 rounds to 1
and both signs of 1/3 round to zero. With d3 = 2, both signs
of 1/2 round to zero. Both signs of 6/3 and 3/2 give magnitude
2. Thus each result coordinate satisfies
`3 V3[16+k] = (4-d3) W[k]`. This identity uses the exact input
ranges in the table. It is not a general division rule.

Each logit adds nine terms of magnitude 2. All partial sums
have magnitude at most 18. One sign mismatch reduces the score
by 4. A 9-bit code in 0 to 256 has exactly one match and at
least one neighbor at distance one. Stop and zero are such a
pair. Require the strict maximum 18 and second score 14. Check
all logits in order. Refuse an out-of-range code or a tie for
first. A tie for second is valid.

## Equations

Use the [field and domains](STARK.md#field-and-domains) of PTS1.
Fix the prime p = 2^251 + 17 times 2^192 + 1. Use the quadratic
extension with v squared equal to 3. Each base coordinate uses
32 unsigned big-endian bytes below p. Write a+bv as a then b.
Map signed integers to their residues. Take w = 3^((p-1)/128)
and check its order. In this section i is the row index. Put the
64 rows on w^(2i). A prime on a column advances its argument by
the factor w squared. It reads the next row on the trace domain.

Interpolate all columns with degree below 64. Use 85 fixed public
columns. Their trace values are as follows.

- Live, First and Last indicate i <= L, i = 0 and i = L.
- Pos is i on live rows. Expected is Y[i] before stop and 256
  at stop. Both columns are zero after stop.
- Embed has the 16 retained input lanes. Use u at i = 0 and
  Y[i-1] at later live rows. Add the absolute position row.
  Use zero lanes after stop.
- Pulse[q] is 1 on live row q and zero elsewhere, for q in
  0 through 63. Use More = Live - Last.

The [equation list](../src/forward_air.c) below fixes transcript
order. Each equality contributes left side minus right side.
Within one vector use increasing indices. A group of equations
inside a single loop uses the given order at each index. Use
`m[id]` for the actual decoded matrix with structural zeros.
Retain the lane order in the row table.

### Linear part

Use these 493 equations in order.

1. Check J = j Live and Pn = Pos. Check
   `2 U = 2 u First + 255 (Live - First) + sum(2^i E[8+i])`
   for the eight feedback bits. Require Z = Expected, Ht = Last
   and Cn = Pn + Live. Require E = Embed.
2. Require d1 = Live and V1 = E times the lane gains of m[3].
   Require Q, K and V to be the projections by m[4], m[5]
   and m[6] in that order. Require High = Live, Best = 0 and
   O = m[7][j,j] V0. Require R = E with O added in lane 0
   of the retained vector.
3. Require d2 = Live and V2 = R times the lane gains of m[8].
   Require Up = m[10][jP,j] V2[0]. For q from 0 to 63 require
   G[q] to equal the dot product of row q of m[9] with V2
   when q < P and zero otherwise. Only V2[1..7] contribute.
   Then require Dq[q] = 6 Pulse[q] for that q.
4. For k from 0 to 8 require
   `W[k] = sum(m[11][47+k,jP+q] Bq[q])` over q below P.
   Require d3 = 2 Live + First, V3[0] = First and V3[1..15] = 0.
   The checked m[12] gains are all 1.
5. Require each logit to equal its row of m[13] times V3.
   Require the two scores to be 18 Live and 14 Live. Require
   `4 Z = sum(2^k (V3[16+k] + 2 Live))` over all nine signs.

### Quadratic part

Use these 150 residuals in order. Each must be zero on every
trace point. Use sq for the sum of squares.

```text
More (U' - Z)
More (Pn' - Pn - 1)
First (K0 - K)
First (V0 - V)
More (K0' - K0)
More (V0' - V0)
(1 - Live) K0
(1 - Live) V0
S1 - sq(E)
8 Self - Q K
8 High - Q K0
S2 - sq(R)
for q = 0..63
    6 A[q] - G[q] Dq[q]
    Bq[q] - Up A[q]
S3 - sq(R) - sq(W)
for k = 0..8
    3 V3[16+k] - (4 - d3) W[k]
```

Check these equalities even on padding. Also require the exact
zero fill. On each live row check the three ceiling inequalities,
positive sums through 335 and divisors from 1 to 3. Require the
winning causal slot and both scores. Scan the opened logits as
signed integers in -18 through 18. Require a single top score,
the stated second score and the corresponding symbol. No opened
word controls an array size, selector or matrix offset.

## Commitment and FRI

Use the [PTS1 tree and challenge rules](STARK.md#commitment-and-fri-order)
with the full PTF1 header. Use tree IDs 16 through 24 in order.
The root count k in the challenge remains the number of prior
roots. It is independent of the tree ID. Use leaf tag 4, node
tag 5 and challenge tag 6. Keep the two coordinate counters
and the limit of 128 attempts each. Refuse exhaustion.

1. At each of the 128 points commit all 635 coordinates as field
   elements in column order. Expand the even words before hashing.
   Check degree below 64 for each column separately. Take alpha
   after this root. In equation order start B at zero and set
   B = alpha B + residual at each step.
2. Divide by X^64 - 1. On odd points the divisor is -2. Interpolate
   the quotient from those 64 values. Check both coordinates of
   the opened quotient for degree below 63. Commit all 128 values.
   Require the division identity at every odd point.
3. Take beta after two roots. To the quotient add each trace
   column c multiplied by beta^(c+1), starting at c = 0. Commit
   this extension vector. Use the [six PTS1 folds](STARK.md#commitment-and-fri-order)
   with the new roots. For each round take the challenge after
   the previous root. At x and -x with values a and b require
   `(a+b)/2 + challenge (a-b)/(2x)` at x squared. Commit the
   new vector. The successive sizes are 64, 32, 16, 8, 4 and 2.
   Require the last two entries to agree.

The verifier recomputes all nine roots. It checks each field
encoding and all 126 pairs across the six rounds.
The final word has its own root. Only the specified prefix of roots
enters each challenge.

## Exact check and disclosure

For the fixed public inputs assume correct parsing, resolution,
S6 preparation, S7 coefficient checks and S8 image checks where
applicable. Assume exact byte and field arithmetic and the stated
prime. Each signed two-byte word has magnitude at most 32768.
The unsigned input is at most 65535. Even before the equations
force valid values, the largest sum of squares has 25 terms.
Every individual integer residual has magnitude below 2^36.
Thus residue equality cannot hide an integer mismatch. The C
reader checks the comparisons with bounded integers and evaluates
the polynomial products in the field.

The start fixes the address and the first embedding. Induction
on the live rows fixes the causal prefix. The mask argument and
the equations fix the three normalizations, both projections
of the gated map, the down sum, the final scores and one symbol.
More requires feedback and the next position until stop. It
vanishes at the last row, even for L = 63. For L = 0 the first
row halts. In either case the output, halt and all padding are
fixed. Conversely a checked profile 1 execution gives these
integers. The [writer](../src/forward_prove.c) refuses a failed
domain or challenge check.

Every trace polynomial is fixed by its 64 even values and degree.
Each residual has degree at most 126. The composition vanishes
at the 64 even points. The quotient has degree at most 62.
The division identity holds at 128 distinct points, so it is a
polynomial identity. The batched word has degree below 64. Each
fold halves this degree bound. All checks on the individual rows
and columns precede acceptance. They apply for every challenge
sequence, including zero and repeated challenges. There are no
unopened points in the argument. No probability estimate for a
sampled verifier follows.

**The proof discloses the input.** Both statements disclose the
token, ordinal, output, length and all live decisions. PTF1 also
opens the layer intermediates. All data is public. There are no
private columns or masks. Enumeration of at most 32 tokens can
recover the input even without the proof. Repetitions are linkable.
The file choices, sizes and timing can disclose further data.
A digest alone cannot establish the source, the target or its
history. The argument assumes the correct implementation, compiler,
host and file operations. There is no private-input, zero-knowledge
or concrete post-quantum security claim for PTF1. See
[PTZ4](LIVE.md) for the live 192-bit private lookup soundness bound
and [SPEC](../SPEC.md#remaining-work) for the items that remain open.

## Limits and diagnostics

A live execution has at most 64 predictions, 2,080 causal scores,
131,072 hidden visits and 16,448 logits. The largest hidden index
is 2,047. The largest gate index is 14,335. The largest down index
is 18,431. The largest logit coefficient index is 2,312. Use
the [checked tensor bounds](WEIGHTS.md#bounds) for every offset.
The full S7 certificate pass also checks all addresses. The
[GGUF limits](GGUF.md#bounds-and-release) apply to all groups
before the selected calculation. The base limit is 8 MiB. The
file limit is 10 MiB. The two images stay in memory for a
routed CLI call.

The workspace contains 128 domain points, 635 trace columns and
85 public columns of 128 base elements each. It also holds two
vectors of 128 extension elements and nine 96-byte digests.
These fields total 2,970,464 bytes before any host padding.
The proof buffer, source arena, decoded input files, temporary
arrays, stack and runtime costs are separate. Only the checked
sizes control allocations. The writer frees the workspace before
its verification pass. Each pass has 510 tree leaves, 501 internal
nodes and at most 2,048 challenge blocks. This is a full-opening
check. The proof size is independent of N, B, L and the chosen
container.

| Code | Cause |
|---|---|
| FW_SIZE | Missing buffer or wrong proof length |
| FW_TARGET, FW_ROUTE | Program, target pair or inserted image mismatch |
| FW_INPUT, FW_OUTPUT | Invalid token, nonunique commitment, syntax or output mismatch |
| FW_HEADER | Wrong format or public binding |
| FW_AIR | An integer opening, row equation, order check or padding failed |
| FW_FIELD, FW_DEGREE | Noncanonical element or excess degree |
| FW_ROOT, FW_QUOTIENT | A commitment or division identity failed |
| FW_FOLD, FW_FINAL | A pair or the final constant failed |
| FW_BUDGET, FW_MEMORY | Domain, sampling or workspace failure |

The CLI can first report a source, file, route or certificate
error. See the [validation record](VALIDATION.md#s12-checks).
The tests use local constructed data. The real base and
`exact4mix.gguf` remain unchecked for this task. Keep other
precision, smooth SiLU, softmax, multi-block execution, generic
loader support and deployment outside this result.

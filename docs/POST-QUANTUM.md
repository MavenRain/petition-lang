# PTZ3 and the 192-bit target

This page covers noninteractive PTZ3 files. For a bound with
the fixed permutation on false acceptance and commitment binding,
see [PTZ4 live verification](LIVE.md). A live verifier must
generate its own offer and challenges.

PTZ3 is an opt-in, experimental STARK with FRI for the same
[private lookup relation](ZERO-KNOWLEDGE.md#statement) as PTZ1
and PTZ2. It supports both a standalone pair and a checked GGUF
route. There is no trusted setup or lattice assumption.

**Conditional result.** In the quantum random-oracle model (QROM)
below, the probability of accepting **any false statement** is
less than `2^-208` for at most `2^192` total oracle queries. This
uses one shared budget across attempts, statements and modes.
For up to `2^32` honest proofs the additional distinguishing
advantage from the proof files is below `2^-222` in the
[programmable model](#what-the-proof-files-reveal).
Relating a witness to a particular value committed earlier
requires a [separate condition](#honestly-created-commitments).

These are bounds for ideal oracles. The program instantiates them
with a custom Keccak sponge. Its concrete quantum security, the
hiding and binding of the separate input and output commitments
and the operating system's entropy are assumptions. **There is
no 192-bit rating for the executable.** Use this profile for
local experiments. See [limits](#limits) before using private data.

## Running PTZ3

Follow the [example setup](ZERO-KNOWLEDGE.md#commands) through
`zk-commit`. Agree on the version, target, input commitment and
claim independently. Put `--ptz3` before the disclosure on both
commands. For example, with token 257 and the example files,
substitute the published commitment for `INPUT_ID`.

```text
build/langc prove-zk examples/private.lang choices --ptz3 --predicate nonempty build/choices.ptw build/choices.ptc -o build/nonempty.ptz < build/choice.secret
build/langc verify-zk examples/private.lang choices INPUT_ID --ptz3 --predicate nonempty build/choices.ptw build/choices.ptc build/nonempty.ptz
```

Expect `ok`. Removing `--ptz3` from verification must fail.
Changing `nonempty` to `empty` must also fail. The same option
works before `--public` and `--committed`. The commitment and
opening commands are unchanged. Public output is the default
disclosure. Omitting the version on both commands preserves the
original PTZ1 and PTZ2 formats. The verifier never auto-detects
a version or retries another one.

| Disclosure | Prover and verifier in [zk.h](../src/zk.h) | Proof bytes |
|---|---|---:|
| Public | `zk3_prove`, `zk3_verify` | 6,939,024 |
| Committed | `zk3_prove_committed`, `zk3_verify_committed` | 8,526,224 |
| Predicate | `zk3_prove_predicate`, `zk3_verify_predicate` | 6,939,024 |

The claim types and the 66-byte input and 128-byte output openings
stay the same. Use the separate `Zk3Proof`, `Zk3CommittedProof`
and `Zk3PredicateProof` buffers. Allocate them off the stack.
Keep the proof, public claim and private openings disjoint.
The [prover](../src/zk_prove.c) checks its output before release.
The [verifier](../src/zk_verify.c) needs neither opening.

## Protocol and encoding

Keep the [field and trace](ZERO-KNOWLEDGE.md#trace-and-field)
and [equations](ZERO-KNOWLEDGE.md#commitment-and-responses).
Take `p = 2013265921`, `K = 4096` and `N = 32768`. The trace
domain H has K points. The evaluation coset D has N points
disjoint from H. Use **32** independent lanes. The prover commits
one vector at each point, containing all 156 witness columns W
(311 for committed output), followed by 32 R and 32 S masks.
Every field element is a canonical four-byte big-endian integer
below p. The first and second permutation share the selector.

| Offset | Bytes | PTZ3 file |
|---:|---:|---|
| 0 | 296 | PTZ header through input commitment, version byte 3 |
| 296 | 8 | Mode (0 public, 1 committed, 2 predicate), then seven zeros |
| 304 | 96 | Length byte and result padded with zeros, or result commitment, or predicate digest |
| 400 | 57,344 | 512 roots of 112 bytes in block order |
| 57,744 | 2,621,440 | 32 pairs of blinded responses in lane order |
| 2,679,184 | Remainder | 2,560 opening records in draw order |

Check the [whole target](ZERO-KNOWLEDGE.md#statement) first.
Reconstruct the entire 400-byte header from the expected claim.
All input and result commitments, policy encodings and route
bindings follow the [existing rules](ZERO-KNOWLEDGE.md#protocol).
The private nonces remain 64 bytes each. For committed output,
[check](../src/zk_claim.c) that distinct values have distinct
pre-permutation states outside words 2 through 9. Equal results
may repeat. Each opening begins with the leaf's fresh 112-byte
salt. Follow it with the vector and six 112-byte siblings
from the leaf upwards, using the position bits low to high.
The record size is 1,664 bytes or 2,284 for committed output.

### Oracle inputs

Use the [framing](../src/stark_hash.c) `PTS`, byte 1, one tag,
then two strings each prefixed by its four-byte big-endian byte
length. The following four domains are exclusive to PTZ3.
The implementation uses `KECCAK[832](frame, 8 * bytes)` with a
96-byte rate, 24 rounds and `pad10*1`. After the first rate
block, permute before each further block. Truncate the last
block to the specified length. See
[FIPS 202, Algorithms 8 and 9 and section 5.2](https://nvlpubs.nist.gov/nistpubs/FIPS/NIST.FIPS.202.pdf#page=26).
This is a custom instance with no named SHA-3 or SHAKE designation.

| Tag | First string | Second string | Output bytes |
|---:|---|---|---:|
| 48 | Four-byte big-endian index in D | Salt and vector | 112 |
| 49 | Left digest | Right digest | 112 |
| 50 | First 57,744 proof bytes | Public equation inputs below | 786,544 |
| 51 | First 112 bytes of the tag 50 answer | All 2,621,440 response bytes | 77,824 |

For tag 50, [encode](../src/zk_transcript.c) the actual public
inputs to the constraints as 6,888 bytes. Take the 25 input
start words, 12 input final words and 12 result final words.
For each of 32 rows take a two-byte token, one eligibility byte
and 25 possible result start words. Use big-endian integers,
eight bytes per word. Use zero for unused entries. Start words
are the public state immediately before the last permutation,
with private bytes omitted from absorption. Final words undo
the last iota. See [claim construction](../src/zk_claim.c).
Consequently the first oracle input fixes the whole relation
used in the field checks, even for adaptive choices of table or
predicate. No uniqueness assumption on a short store key is
needed for this step.

### Challenge order

1. Commit to 512 ordered binary trees on consecutive groups of
   64 points. Obtain tag 50 once. Reserve the first 112 bytes
   as the label for tag 51. Use the remaining 64 disjoint
   12,288-byte strings in pairs per lane, input then result.
   Ignore the second string if there is no result permutation.
   Take the [equation weights](../src/zk_air.c) in the original
   order. Use the high 31 bits of each big-endian four-byte word,
   reject values at least p and also reject zero for the scale c.
2. For each lane send B on the 8,192 points `D[4i]`, then the
   12,288 coefficients of F. The required equalities are
   `B = R + u.W` and `F = P(W) + c S`. Here P is the polynomial
   of weighted constraints with public shifts. Require
   `F[0] + F[K] + F[2K] = 0` in coefficient notation.
3. Obtain tag 51 once. From its first 65,536 bytes allocate
   128 bytes to each tree. Take the low six bits per byte and
   keep the first five distinct offsets in order. Use the
   remaining 32 disjoint 384-byte strings for 12 field coins
   per lane for [FRI](https://drops.dagstuhl.de/entities/document/10.4230/LIPIcs.ICALP.2018.14).
   Reject if any strip runs out. Rejection sampling is equivalent
   to using independent infinite tapes and aborting on exhaustion.
4. Authenticate every opened vector and require both equalities
   at each opened point in **every** lane. In addition to the
   full 12 FRI folds, interpolate the supplied B and require
   coefficients K through 2K-1 to vanish. Thus the degree
   condition is deterministic, independent of the fold coins.
   F is already supplied in degree-below-3K form.

### Work and sampling limits

The prover makes 32,768 leaf calls, 32,256 internal node calls
and two transcript calls. Its self-check adds 17,922 calls,
giving 82,948 in all. A separate verifier adds another 17,922.
The count uses the [game](#game) below. A transcript call may
require many permutations in the implementation.

The [private sampler](../src/zk_prove.c) needs
`width * 2560 + 32 * (4096 + 12287)` accepted field words,
at most 1,320,416. It reads at most 512 pools of 4,096 words,
plus 3,670,016 bytes of salts. Nonces are separate. The prover
clears its workspace before starting the self-check. See the
[validation record](VALIDATION.md#ptz3-checks) for buffer sizes.

For an honest run with independent uniform draws, including
fresh oracle answers, a candidate fails with conditional
probability at most 1/16. This includes the nonzero scale and
the possible four repeated offsets among 64. If n candidates
must yield k successes, exhausting them requires at least
`r = n-k+1` rejections. Sum over subsets of r draws to get
an upper bound `2^(n-4r)` on exhaustion.

| Draws | n | Maximum k | Number of streams | Bound after summing streams |
|---|---:|---:|---:|---:|
| Private fields | 2,097,152 | 1,320,416 | 1 | `2^-1009796` |
| Equation weights | 3,072 | 1,913 | 64 | `2^-1562` |
| Tree offsets | 128 | 5 | 512 | `2^-359` |
| FRI coins | 96 | 12 | 32 | `2^-239` |

The sum is below `2^-238` per fresh run. This is a completeness
estimate. OS failures and availability are outside the estimate.
Soundness below always treats exhaustion as a refusal.

## Quantum soundness

### Game

Replace only tags 48 through 51 by independent random functions
with the stated input frames and output lengths. Allow quantum
superposition queries. Count an entire answer as **one** query,
even for tag 50. Other parts of the public relation, including
the Keccak computations inside the circuit, stay fixed and
independent of these oracles. Allow arbitrary computation and
initial information independent of the sampled functions.
Charge prior queries that produced any oracle-dependent advice.

The adversary may adaptively choose classical targets, expected
claims and proof strings. Count all calls, including honest proof
generation, preprocessing and verification, under a common bound
Q. Parallel calls count separately. A complete verification costs
`2 + 2560 * (1 + 6) = 17922` calls. Charge that much for each
submitted proof even if it fails early. This convention also
covers the output bookkeeping below. No budget resets on changing
the program, mode, input, key, user or file.

A win is acceptance for a statement with **no witness**. A
witness is one eligible row and input nonce satisfying the
commitment, plus the independent output nonce in committed mode.
The verifier checks every public execution, weight, certificate
and route outside this relation. Those deterministic checks
must be correct. A win concerns the actual checked target and
claim supplied by the caller. Proving knowledge, hiding a small
public table and binding a human intention to a digest are
separate questions.

### Two bounds for fixed oracle records

Fix a well-formed first query describing a false statement.
Fix also one vector per point, with some points possibly absent.
A position agrees only when present and **all** lane equalities
hold there. Put `e = 4752`. Call a first answer exceptional if
all required weights can be drawn and there exist response
polynomials of the required degrees and zero sums agreeing
on at least N-e positions. The responses
may be chosen after seeing the entire answer. For this argument
ignore FRI and fill absent vectors arbitrarily before drawing
the first answer. Any exceptional answer is still exceptional
after such a completion.

**First bound.** The following specializes the
[distance argument](ZERO-KNOWLEDGE.md#ideal-soundness). Distance
counts positions jointly across all W columns. Denote by C the
degree-below-K code on D. Its distance `28673 > 6e`.

* If W is farther than e from joint codewords, consider one
  lane with its fixed R. If the span of W contains a vector
  farther than 2e from C, include it in a basis. The uniform
  combination has independent uniform basis coefficients. With
  the others fixed, at most one coefficient can put the shifted
  blend within e of C, by subtraction.
* Otherwise each span vector has a unique codeword within 2e.
  This decoder is linear. Scalar multiplication preserves the
  bound and the discrepancy on adding two vectors is a codeword
  of weight at most 6e. The union of the residual supports has
  more than e positions, since decoding each W column otherwise
  gives a joint approximation. If any shifted blend succeeds,
  fix one as reference. The codeword difference of two successes
  decodes their difference by uniqueness. Relative to the
  reference, residuals at any e+1 chosen support positions
  are nonconstant affine forms of the random coefficients.
  At least one vanishes on success. A union bound gives
  `(e+1)/p` per lane. This also bounds the previous case.
* If W is within e, fix its joint decoding. The decoded wires
  must violate at least one equation on H. Otherwise the initial
  bits, XOR, rotation, chi and round links implement the checked
  permutations. Boolean selectors, their sum and eligibility
  select one allowed row because there are at most 32 rows and
  p exceeds 32. The same selector supplies both permutations.
  The free initial bits yield the required nonce or nonces.
  This would be a witness.
* In this last case the sum of P over H is a nonzero polynomial
  of degree at most two in the random weights. Each constraint
  has a distinct equation multiplier and position weight pair,
  or its own multiplier for a global sum. Rotating a public
  weight merely reindexes a term. The two circuits have separate
  weights. For success in a lane, `(F-P)/c` evaluated with the
  decoded W must agree with the committed S outside at most
  2e positions. Its degree is below 3K. There is at most one
  such polynomial since `20481 > 4e`. Thus S determines this
  candidate before the challenges, or success is impossible.
  Adding c times its sum to the nonzero polynomial cannot
  cancel it identically. The polynomial zero bound over
  independent sets of size at least p-1 gives `2/(p-1)`.

Each required event is per lane with an independent coin strip.
The existence of a common agreeing set only restricts success.
Thus an upper bound for an exceptional first answer is

```text
A = ((e+1)/p)^32 + (2/(p-1))^32.
```

**Second bound.** Fix a nonexceptional first answer and the
entire second input. The label must identify one first answer.
The responses fix the polynomials by interpolation. Incorrect
degrees, noncanonical encodings or incorrect sums fail
deterministically. Otherwise there are more than e missing or
inconsistent positions. Write d_i for their counts by tree.
If a tree has fewer than five agreeing points, acceptance is
impossible. Else draw without replacement. At draw r, given
previous successes, the factor for tree i is
`1 - d_i/(64-r)`. The arithmetic mean bounds the geometric mean
over the 512 trees separately for each draw. Thus the probability
of accepting the sampled points is at most

```text
B = product for r = 0..4 of (1 - e/(N - 512*r))^512.
```

The fold tests and all sampling refusals can only reduce these
probabilities. Multiplying A by B would be unjustified. A first
answer can already permit consistent responses.

### From fixed records to adaptive quantum queries

Use the compressed oracle of
[Chung, Fehr, Huang and Liao, sections 4 and 5](https://arxiv.org/pdf/2010.11658#page=10)
(CFHL). Here is the database property and the transition
calculation for this protocol. It is important to handle
incomplete trees, queries made out of order and changes to
existing records.

Use one finite oracle input domain for all four framed message
types. Extend every output with independent bits to the maximum
length. Write M for the size of that common range, so
`M >= 2^896`. Giving access to the whole answer suffices. A
prefix XOR query can use uniform superposition on the unused
answer bits, invariant under XOR. Only the specified prefix
matters to the protocol. Invalid input forms contribute no
records to the property.

In a database of input-answer pairs, a position is present
under a root if the database contains the ordered path of tag 49
records and a canonical tag 48 leaf with the correct index and
width. Other branches need only their digest. In the absence
of digest collisions at most one such vector exists per position.
This follows by following the position bits from the fixed root
for six steps. Missing records never count as successful tests.

Mark a database bad if **any** of the following holds.

1. Two distinct leaf or node inputs share a 112-byte digest,
   including across those two types, or two distinct first
   inputs share a 112-byte label.
2. It contains a tag 50 record for a false statement with
   responses as in the exceptional event above. At least N-e
   agreeing positions must have paths in this database. No
   tag 51 record is needed for this event.
3. It contains all records needed to accept some false proof,
   including tags 50 and 51 and the queried paths.

These properties are existential and persist when adding
records. A missing point in item 2 cannot be completed by
the prover for free. Arbitrary completion is used only in the
upper bound for a fixed set of present points.

Fix a query address x and all records **except** at x. If these
records already make the database bad, there is no good starting
state. Otherwise consider putting a uniform answer at x. There
are at most Q other occupied addresses.

* Inserting a leaf or node can cause a collision or complete
  a needed path only by matching a prior digest, a child named
  in a node or a root named in a first query. Even allowing the
  two children of x itself, the list has at most
  `(512+4) Q` entries for Q at least one. To see the path
  condition, use the occurrence of the new record nearest the
  root. Its digest was already required there.
* Inserting a first record names already fixed roots. Its label
  might match an earlier label or a label already used in a
  second query. There are at most 2Q such guesses. Otherwise
  item 3 cannot become true. Item 2 costs at most A because the
  entire relation and the available vectors are fixed and the
  label is disjoint from the coin strips.
* Inserting a second record finds at most one first record by
  its label. If one exists it is nonexceptional. With responses
  in the second input already fixed, item 3 costs at most B.
  An earlier second record without a matching first record
  was accounted for in the previous case.

Consequently, for each x and fixed remainder of the database,
the fraction of ordinary answers that can enter the bad set
from a good state is at most

```text
eta = A + B + (512+4) Q / 2^896.
```

This local statement does not assume that a quantum query
actually samples an independent new answer. To get a quantum
bound, fix x, its Fourier answer register and the database
outside x. In this block of the compressed query, let L be the
bad destination answers. The empty symbol is outside L by
monotonicity. The zero Fourier label gives the identity. For
the other labels the matrix in
[CFHL, Lemma 4.3 and Figure 1](https://arxiv.org/pdf/2010.11658#page=12)
has magnitude `1/sqrt(M)` from empty to a given ordinary answer
and at most `3/M` between distinct ordinary answers. The
good-to-bad submatrix contains no diagonal entry. Its squared
operator norm is at most its squared Frobenius norm, bounded by
`|L| (1/M + M (3/M)^2) <= 10 eta`. This also bounds transitions
that overwrite a record. A direct sum over blocks takes the
maximum. Starting empty, at most one address per query becomes
occupied. Between queries the algorithm cannot act on the
database. By the triangle inequality the bad amplitude after
Q queries is at most `Q sqrt(10 eta)`.

For the final measurement use
[CFHL, Corollary 4.2 and Theorem 5.7](https://arxiv.org/pdf/2010.11658#page=15).
Record full input-answer pairs during classical verification.
Output the distinct pairs for one accepted false proof, padding
to `l = 17922` distinct addresses with unused queries as needed.
The relation on the tuple asks whether it contains the records
of such a proof. Choosing a winning proof can use unlimited
local computation since the finite witness test is independent
of the four oracles. The bookkeeping fits the verification charge
above, including repeated path records. A successful tuple in
the compressed database implies item 3. The measurement costs
at most `sqrt(l/M)` in amplitude. If there is no submission the
win probability is zero. Otherwise l is at most Q and

```text
Pr[any win] <= (Q sqrt(10 eta) + sqrt(l/M))^2
            <= 20 Q^2 eta + 2 Q / 2^896.
```

At `Q = 2^192`, the far term is below `2^-598`, the near term
below `2^-956`, B below `2^-599` and eta below `2^-597`.
The result is below `2^-208`. Smaller shared budgets only
improve it. There is no independent per-proof allowance.
Run `make check-zk` to reproduce the [integer bound](../test/zk3_budget.c).
It rounds every division upwards with 1,024 fractional bits
and checks the distances, openings, digest widths and final
inequality. The reduction above requires separate review.

## Honestly created commitments

An existential proof may be used with a commitment issued
earlier. To infer the original value, every possible opening
for that program and ID must agree on the value. It is enough
to consider the at most 32 tokens or 32 distinct result byte
strings of that program. The [result reader](../src/zk_output.c)
requires membership in the table even when opening separately.
Use the same authenticated program, table and commitment type
at issuance and verification.

Here is a sufficient **additional assumption** on the fixed
permutation used by the circuit. Fix all 1,088 bits outside
words 2 through 9 of the 1,600-bit input. Varying the remaining
512 bits gives a set of inputs A. For every two such distinct
sets A and B, assume that **at most** a fraction `2^-248` of A
has a 768-bit output prefix also attained anywhere on B.
This condition has not been established for Keccak-f[1600].

Within a given program the [input tokens](../src/lookup.c) are
distinct. They enter outside the nonce words. For committed
results the public check above gives the same separation for
different values, including values of different lengths. The
nonce is XORed into exactly the eight free words. Thus a fresh
uniform nonce samples A uniformly, even conditional on the
prior history and the value chosen before that draw.

For up to `2^32` honestly issued IDs of each type, the probability
that **any** of them admits a different value is bounded by
`2^33 * 31 * 2^-248 < 2^-210`. Count all draws, even discarded
ones. Outside this event every witness uses the intended values.
Adding the QROM soundness bound gives less than `2^-207` for
accepting any inconsistent claim against such IDs. For a public
output or predicate only the input ID needs this issuance rule.
An adversarially chosen ID retains only the existential guarantee.
The file verifier cannot certify how a nonce was chosen.

**Why this threshold.** As a calibration, consider a uniform
permutation in isolation. Fix A and B as above. Expose all
outputs on B. At most `2^512 * 2^832` full outputs share a
prefix with these. Draw 512 distinct inputs uniformly from A.
At each draw more than `2^1599` outputs remain, so the chance
of matching any B prefix on all draws is below `(2^-255)^512`.
If the overlap condition fails, more than `2^264` inputs in A
match. Even after 511 draws more than `2^263` of those remain.
For any such permutation the conditional probability of all
matches is at least `(2^-249)^512`. Dividing bounds the chance
of failure for this pair by `2^-3072`. A union bound over
fewer than `2^(2*1088)` ordered pairs gives less than `2^-896`.
This calculation concerns a uniformly sampled permutation. It
provides neither a concrete Keccak bound nor a justification
for replacing the four transcript functions with random oracles.

## What the proof files reveal

Fix the public facts for each true statement, including the
commitments. Compare honest files with simulated files given
just those facts. Allow up to `m = 2^32` classical requests,
chosen adaptively, and at most `q = 2^192` oracle queries in
total including those used to answer requests. The observer
may keep quantum state and query before and after each file.
Assume independent uniform private draws and no leakage from
the prover state. Model tag 48 as a **programmable** quantum
random oracle. A proof request is answered atomically. No
private opening, intermediate buffer or timing is part of
the simulated file.

### Simulation

1. Choose an independent random digest for every index and
   compute the trees and first query normally.
2. Draw B uniformly below degree K per lane and F uniformly
   below degree 3K subject to the zero sum. Compute tag 51
   normally and use the actual point sampler.
3. Draw all W coordinates at the 2,560 opened points uniformly
   and independently. Recover each opened R by subtracting
   the blend of W from B, and each opened S as `(F-P)/c`.
   Draw an independent salt for each opened point. Program
   only its tag 48 input to the digest chosen in step 1.
   Return the file with the ordered sibling paths.

The [mask argument](ZERO-KNOWLEDGE.md#what-the-masks-hide)
continues to hold at equality in the opening budget. Each W
column has 1,536 fixed trace positions and 2,560 independent
free ones. Differences vanish at the fixed positions, hence
are their vanishing polynomial times a polynomial of degree
below 2,560. At the sampled points the first factor is nonzero
and interpolation of the second is bijective. The distinct
indices are essential. Independent R and S make B and F uniform
and independent of W even given the first weights, since P
for a valid witness sums to zero and c is nonzero. Thus the
sampler may depend on the blinded replies. The simulator can
use the same rejection limits, including sampling a dummy
mask tape of the public size to reproduce the success or
abort bit. Accepted uniform field values are independent of
the pattern of rejected words.

### Quantum queries to salted leaves

First modify the real prover to replace the oracle value at
**every** salted leaf by a fresh uniform digest just before use.
Sample the salt as part of this step, after fixing the field
words. By [Grilo, Hövelmanns, Hülsing and Majenz, Theorem 1](https://arxiv.org/pdf/2010.15103#page=7)
the change in distinguishing advantage is at most

```text
m N (sqrt(q / 2^896) + q / (2 * 2^896)) < 2^-304.
```

Indeed there are at most mN adaptive replacements with maximum
point probability at most `2^-896` each, conditional on prior
choices. In the theorem's game the prover obtains a digest by
querying the point after the replacement. Charge those calls
too. There is one leaf per index per request. All other tags
are independent. With replacements, the chosen digests are
independent of the witness columns and salts.

Next omit replacements at unopened points, one **proof** at a
time. After assigning the independent digests, nothing in the
proof generation needs to consult the hidden leaf inputs again.
Keep the assigned digests in the trees. A failed request with
no file can omit all its replacements. In the branch omitting
these writes, the inaccessible salts of this proof are unused
and uniform, even conditional on the disclosed data and any
prior state. A query address specifies one index. Its expected
squared amplitude on the omitted set is therefore at most
`2^-896`, summed over the entire query. Later replacement
tables may override an entry, which only shrinks this set.

For clarity, couple both executions with the same base oracle,
random tapes and subsequent operations. The difference of the
two query unitaries vanishes off that set and has norm at most
two on it. In a telescoping expansion use the execution without
the hidden writes **before** the differing query. Cauchy-Schwarz
bounds the expected norm difference by `2 sqrt(2^-896)` there.
Keep later operations identical by implementing the later
writes as overlays on the respective oracles. Summing over
calls and proofs gives at most `2 m q / 2^448 <= 2^-223`.
This covers quantum access to undisclosed inputs after seeing
their authentication paths. The resulting visible distribution
is exactly the simulation above. Together the two changes cost
less than `2^-222`.

## Limits

* The proof is for the bounded lookup, exact public prechecks
  and the four ideal functions. The numeric bound does not
  transfer automatically to the concrete sponge. Real tags
  use the same public permutation, also computed inside the
  relation. A permutation security result for one digest
  would not supply this joint random-oracle assumption.
* Soundness is existential. Binding a previously chosen row
  or a later opening to an external intent additionally requires
  binding of the concrete commitments and authentic agreement
  on the program, files, route, mode and expected claim. The
  file simulation leaves the public commitments fixed. It
  gives no hiding bound for those commitments by themselves.
* The table, program, target, mode and public assertion remain
  visible. A unique output, several predicates or a disclosed
  nonce can identify a row. Repeated IDs link proofs. A proof
  can be replayed. Use fresh independent openings, masks and
  salts. Filesystem and process access, timing, faulty randomness
  and implementation faults are outside these games.
* The [fully opened machine](STARK.md) and
  [integer forward](FORWARD.md) proofs still check the public
  relation directly. They disclose the token. The bounds on
  this page do not extend to PTZ1 or PTZ2, arbitrary programs,
  another arithmetic profile or a hardware inference run.
  No formal verification or external audit is implied.

See the [validation record](VALIDATION.md#ptz3-checks) for
the scope of the executable tests.

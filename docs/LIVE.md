# PTZ4 live private lookups

PTZ4 is an interactive, transparent STARK with FRI. It proves
the same bounded lookup as [the proof files](ZERO-KNOWLEDGE.md#statement).
It uses an online verifier, two passes and large commitments. It
requires no reference string, trusted setup, lattice assumption or
secret verification key. Each message is classical.

## What reaches 192 bits

| Question | Result | Conditions |
|---|---|---|
| Can a quantum prover persuade the verifier of a false lookup, or change a committed value? | Probability below `2^-257` for **any** such event in at most `2^192` offers and `2^192` attempts | Fresh independent uniform verifier coins, the verifier's own offer, exact fixed statement, correct implementation |
| Does the wire reveal more than the agreed public information? | Honest verifier simulation advantage below `2^-197` over at most `2^32` sessions (including discarded draws and interrupted attempts) and as many input and result issuances each | Ideal fresh independent uniform private and verifier randomness, the [generator assumption](#generator-assumption), the stated disclosure rules and correct implementation |
| Does an archived exchange prove anything to a new verifier? | No | Run the protocol again |
| Can I apply these bounds to a PTZ3 file? | No | [PTZ3](POST-QUANTUM.md) uses a separate quantum random-oracle model |

The first result is statistical. It allows unlimited computation
between messages and uses the actual fixed Keccak function. It
requires neither collision resistance nor a random-permutation
assumption. The second is computational. It explicitly includes
hiding the input and output IDs. No result here establishes the
generator assumption for Keccak, certifies the system entropy
source or gives the executable an unconditional security rating.
See [operational limits](#operational-limits) before using private
data.

## Running the protocol

The verifier and whoever creates the input commitment first agree
on the **exact** program, table, target, route and offer. The offer
is a public random message created by the verifier. Protect the
verifier's copy against changes. Only accept an offer that the
verifier generated independently for this context. Never accept a
replacement offered with a proof. Opening checks alone cannot
tell how an offer was sampled.

To exercise two processes over a local socket, from the repository
root run the following with the standard host.

```text
make build/s2-test
build/s2-test --zk4
```

The [test](../test/zk4_cli.h) connects the stdin and stdout of
two `langc` processes to opposite ends of a local socket pair. It
also runs a [separate verifier](../test/zk4_reader.c) with the
public example compiled into the reader. See
[validation](VALIDATION.md#ptz4-checks) for the checks.

### Prepare an offer and claims

Follow the [example setup](ZERO-KNOWLEDGE.md#commands) through
creation of `build/choices.ptc`. Use new paths throughout. First
the verifier runs

```text
build/langc zk4 examples/private.lang choices offer -o build/offer
```

Give the input issuer and prover an authenticated copy of that
file. For this example put the ASCII digits `257` and an optional
final LF in a private `build/choice.txt`. The issuer runs

```text
build/langc zk4 examples/private.lang choices commit build/offer -o build/input.secret < build/choice.txt
```

Give the verifier and prover the resulting 448 lowercase hex digits
as `INPUT_ID`. Send the 82-byte private file only to the prover.
To commit to a result, the prover also runs

```text
build/langc zk4 examples/private.lang choices result build/offer -o build/result.secret < build/input.secret
```

Agree on the resulting `RESULT_ID` separately. Keep the 144-byte
file for the authorized recipient. All new files use exclusive
creation with mode 0600. If publication of an ID fails, the command
removes its newly created opening. The offer is public and has
14,440 bytes. Do not use the legacy openings or IDs here.

### Exchange messages

Choose **one** of the pairs below. Substitute the agreed IDs. Run
the two commands as peers on a fresh authenticated duplex stream,
with each stdout connected to the other stdin. A shell pipeline
alone has only one direction. Keep stderr separate. The commands
will reject terminal input or output. They do not start a server.

For an exact result use

```text
build/langc zk4 examples/private.lang choices prove build/offer INPUT_ID build/input.secret --public 00ff build/choices.ptw build/choices.ptc
build/langc zk4 examples/private.lang choices verify build/offer INPUT_ID --public 00ff build/choices.ptw build/choices.ptc
```

For a predicate use

```text
build/langc zk4 examples/private.lang choices prove build/offer INPUT_ID build/input.secret --predicate nonempty build/choices.ptw build/choices.ptc
build/langc zk4 examples/private.lang choices verify build/offer INPUT_ID --predicate nonempty build/choices.ptw build/choices.ptc
```

For a committed result use

```text
build/langc zk4 examples/private.lang choices prove build/offer INPUT_ID build/input.secret --committed RESULT_ID build/result.secret build/choices.ptw build/choices.ptc
build/langc zk4 examples/private.lang choices verify build/offer INPUT_ID --committed RESULT_ID build/choices.ptw build/choices.ptc
```

For an inserted block replace the two target files on **both**
sides with `--gguf BASE IMAGE ID TABLE PTW PTC ...`, using the
[complete ordered request](FORWARD.md#commands). The verifier
rechecks the entire target and uses its own slot, input ID and
claim. It accepts only after the second pass. Require verifier
exit 0 with `ok` on its stderr. Prover exit 0 means that it sent
its messages. There is no receipt to replay.

`langc zk4` uses three exit statuses:

* Exit 0: verifier acceptance (`ok` on stderr), completed prover
  send, or completed local `offer`, `commit`, `result` or `open`.
* Exit 1: protocol, claim, offer, opening, symlink/non-regular/size-mismatch
  or live-record refusal (`ZK_OFFER`, `ZK_RECORD`, `ZK_HEADER`,
  `ZK_FIELD`, `ZK_FOLD`, `ZK_SUM`, `ZK_AIR`, `ZK_BUDGET`,
  `ZK_INPUT`, `ZK_OUTPUT`, `ZK_PREDICATE`, `ZK_OPENING`,
  `ZK_TARGET`, `ZK_ROUTE`), or an earlier source, table,
  certificate or GGUF size refusal.
* Exit 2: usage (`USAGE`), terminal (`isatty`), file I/O (`IO`,
  or `G_IO` for GGUF images, including missing or unreadable files
  or write failure), transport (`ZK_CHANNEL`), memory (`ZK_MEMORY`)
  or entropy (`ZK_RANDOM`) failure. When the verifier refuses
  (exit 1) and closes the stream, the prover commonly exits 2 with
  `ZK_CHANNEL`.

The recipient checks the output opening separately. In this
example expect `00ff`.

```text
build/langc zk4 examples/private.lang choices open build/offer RESULT_ID < build/result.secret
```

For direct use see [zk4.h](../src/zk4.h). All `zk4_*` functions
return `ZkError`, decoded by `zk_code` and `zk_cause` in
[zk.h](../src/zk.h) (including PTZ4-specific `ZK_OFFER`,
`ZK_RECORD` and `ZK_CHANNEL`). The verifier calls `zk4_offer`,
the issuer calls `zk4_commit` and the optional result step uses
`zk4_commit_output`. Supply a `Zk4Claim` and a fresh `Zk4Channel`
to `zk4_prove` and `zk4_verify`. In `zk4_prove`, pass `result == NULL`
outside `ZK4_COMMITTED` mode (passing a non-NULL pointer returns
`ZK_OPENING`). Both callbacks must finish the exact transfer,
return 1 only on success and retain no buffer. Use distinct buffers,
an immutable checked table and trusted local callbacks. Close the
channel on error. Always discard failed state. After use clear
private buffers with `zk_forget`.

## Commitments

This is a receiver-randomized commitment in the spirit of
[Naor's construction](https://research.ibm.com/publications/bit-commitment-using-pseudorandomness).
The two encodings, the vector argument and all parameters below
are specific to PTZ4. The [implementation](../src/zk4_commit.c)
uses big-endian integers on the wire and little-endian bytes
inside Keccak lanes. A seed has 80 bytes.

### Generator

Use the 24-round permutation Keccak-f[1600] in `KECCAK[704]`,
with rate 896 bits and `pad10*1`. See
[FIPS 202, sections 3 through 5](https://nvlpubs.nist.gov/nistpubs/FIPS/NIST.FIPS.202.pdf#page=18).
The three generators `G_d(r)` absorb one block each. Their
fixed input is the following eight-byte header followed by the
seed `r`.

| Offset | Meaning |
|---|---|
| 0..2 | ASCII `PTZ` |
| 3 | Version byte 4 |
| 4 | 1 input, 2 result, 3 point |
| 5 | Seed length byte 80 |
| 6..7 | Output length in bytes, 224 for an ID or 2,688 for a point |

XOR `01` at byte 88 and `80` at byte 111 in hex, starting from
zero outside the message. Apply the permutation and take lanes
0 through 13. Repeat the permutation before every further 112-byte
block, without changing the state between calls. Return two or
24 blocks. These are custom fixed functions. No SHA-3 or SHAKE
designation or NIST security strength applies to them.

### Values

A verifier offer begins with `50 54 5a 04 4f 01 00 00` in hex
and the 96-byte [program identifier](../src/stark_claim.c). Next
come 32 independent 224-byte masks for inputs and 32 more for
results. Draw them uniformly before any value is committed.
The offer belongs to one independently agreed program and target.

A label `i` is a position in this array. An input uses its token's
row. For a result use the first row with the **same length and
bytes**, in the second half. This makes duplicate outputs share a
label. Reject outputs outside the table. A value issuer sends

```text
ID = mask[i] XOR G_d(r)
```

The private opening is the two-byte token followed by `r`, or
a length and up to 63 result bytes padded with zeros to a total
of 64 bytes, followed by `r`. All seeds are fresh and independent.
Commitment IDs refer to their particular offer and role.
`zk4_open_output` rejects nonzero padding and checks membership
before recomputing the ID.

**Binding of both IDs.** Fix the functions and two different
labels, including the roles. Fix any two seeds. Equality of the
IDs requires one specific XOR of the two independent masks. This
has probability `2^-1792`. Union over every label pair and every
ordered seed pair, before the prover sees the offer. The chance
that **any** value can be changed under this offer is bounded by

```text
D = choose(64,2) * 2^1280 / 2^1792 < 2^-501.
```

This holds for malicious issuers, even after observing the
masks. The conclusion is uniqueness of the value, without
requiring uniqueness of the seed. No overlap property of
Keccak images is used. The table, canonical label map and offer
must stay fixed. No such result follows for an offer chosen by
a dishonest issuer or for a replacement table.

### Evaluations

Let `p = 2013265921`. A point `x` contains `n` field elements.
Use 188 for a public or predicate claim, 343 for a committed
output. The verifier chooses `n+55` uniform elements `h` before
receiving any point commitments. Define a linear map to 56
field elements by

```text
U_h(x)[j] = sum over i from 0 to n-1 of h[i+j] x[i],   0 <= j < 56.
```

Take `n+56` field elements `(A(r), B(r))` from `G_3(r)`, splitting
after `n`. Refuse on exhaustion. One commitment is the canonical
four-byte encoding of each coordinate, in order, of

```text
(x + A(r), U_h(x) + B(r)).
```

The verifier retains all 32,768 records and checks the range
of every coordinate. An opening at an index gives the seed
and the vector. Recompute and compare the whole record at
that index. The live protocol uses no compressed tree roots.

**Binding of all evaluations.** Fix a pair of seeds with defined
pads. Equality of first parts fixes the difference
`v = x - x' = A(r') - A(r)` independently of `h`. If `v` is zero
the vector is unchanged. Otherwise let `k` be its last nonzero
coordinate. Equality of second parts requires
`U_h(v) = B(r') - B(r)`. Condition on `h[0..k-1]`. In equation
`j` the coefficient of the next fresh variable `h[k+j]` is
`v[k]`, which is nonzero. All other terms are already determined.
There is exactly one suitable value at each of the 56 steps.

Union over all seed pairs. The chance that **any** commitment
under this key admits two vectors is bounded by

```text
V = 2^1280 / p^56 < 2^-450.
```

The event already covers every vector and index, so it needs no
factor for the number of points. The claim fixes the dimension
before the key draw. The actual deterministic generator can be
arbitrary for this argument. The secret seed is needed for
hiding. Both binding arguments work without trusting its source.

## Message order

[The verifier](../src/zk4_verify.c) and [prover](../src/zk4_prove.c)
use exactly the following sequence. No length, route, proof version,
claim or field parameter is taken from the peer. Do not freeze
a verifier tape, accept a recording as input to a replay checker or
expose future coins. Aborts count toward the attempt budget.

First the prover sends a 752-byte [header](../src/zk4_claim.c).
Compare against bytes computed from the local target and claim.

| Offset | Bytes | Contents |
|---:|---:|---|
| 0 | 200 | PTZ target prefix with version 4, program and certificate binding including any route |
| 200 | 96 | [PTS framing](POST-QUANTUM.md#oracle-inputs), tag 64, complete offer then empty string |
| 296 | 8 | Mode byte 0 public, 1 committed or 2 predicate, then seven zeros |
| 304 | 224 | Expected input ID |
| 528 | 224 | Exact length and result, result ID or predicate digest, zero-padded |

The header detects disagreements. The verifier builds the
[actual equations](../src/zk4_claim.c) directly from its own
complete inputs. A matching short digest never selects an input
for those equations.

Run the following pass **twice**, starting the second only if
the first passed. Sample independent random bytes at each
verifier step. The verifier's code draws them after the
preceding message has been saved. The prover starts each
pass with the same private witness but new masks and point seeds.

| Sender | Bytes per pass | Message |
|---|---:|---|
| Verifier | 4,096 | Tape for `h` |
| Prover | `32768 * 4 * (n+56)` | All vector commitments in point order |
| Verifier | 786,432 | 16 pairs of 24,576-byte equation tapes, input then result |
| Prover | 1,310,720 | All 16 blinded response pairs in lane order |
| Verifier | 7,168 | 1,024 index bytes, then 16 tapes of 384 bytes for FRI |
| Prover | `1024 * (80+4n)` | Seed followed by vector for each requested index in order |

An index byte `b[j]` selects `32*j + (b[j] mod 32)`. There is
one independent draw per group, always 1,024 distinct points.
The verifier authenticates the records, checks the response
degrees, folds and equations, then discards the pass. No
challenge is computed by hashing the prover's messages.

Total prover traffic is 68,289,264 bytes for public or predicate
disclosure and 110,191,344 bytes for a committed result. Verifier
traffic is 1,595,392 bytes. These figures exclude offer, IDs,
transport and private files. Each endpoint retains at most
one pass of working state. See the [allocation sizes](VALIDATION.md#ptz4-checks)
before provisioning concurrent sessions.

For field sampling take the high 31 bits of each four-byte word.
Read the verifier tapes and point generator outputs in big-endian
order. The prover reads its [private field masks](../src/zk_prove.c)
in native byte order. These words never cross the wire and either
order preserves the uniform distribution. Skip values at least `p`.
Also skip zero for each nonzero scale. Consume bounded disjoint
tapes, ignore unused tails and refuse on exhaustion. For the
verifier this is equivalent to drawing from independent infinite
uniform tapes and aborting if a prefix is too short. Aborting
can only decrease false acceptance.

## Trace and equations

Use the PTZ [trace and field](ZERO-KNOWLEDGE.md#trace-and-field)
with `K = 4096`, `N = 32768`, trace domain `H` of size K and
disjoint evaluation coset of size N. Keep the same bit-column
order. Trace row `64*b+t` holds bit `b` in round `t`. Use 48
rounds, with the remaining **16** rows per bit chosen uniformly
and independently for each column. Extend to degree below K.
There are 156 witness columns, or 311 in committed mode where
both generators share selector column 155. Each committed point
vector puts those witness columns first, followed by all 16 R
masks (lanes 0 through 15) and then all 16 S masks (lanes 0
through 15).

[The constraints](../src/zk_air.c) check the following properties.

1. Round zero is binary. It fixes the header, padding and zeros of
   the generator state, except for the 640 bits of words 1 through
   10. These bits are the seed.
2. Constrain every theta, rho, pi and chi wire and all transitions
   after iota. Use constant `t mod 24`. The transition from round
   23 to 24 includes the capacity and the last iota. There is no
   reinitialization and no free second seed.
3. Require all 64 selector positions of round zero to be Boolean.
   Over the first 32 positions require sum one and forbid every
   ineligible position, treating unused table rows as ineligible.
   The sum cannot wrap because `32 < p`. The program has distinct
   tokens. The public eligibility test compares the actual output
   or applies the exact predicate. For committed results it allows
   every table row. The verifier [checks the complete target](../src/zk_claim.c)
   and all public row executions independently.
4. For each possible index, undo its public mask on the expected
   ID and interpret the result as two 14-word blocks. Remove
   the last iota in each block. The outputs of chi in rounds 23
   and 47, words 0 through 13, must equal the selected blocks.
   For committed output enforce the same equations with a
   separate seed and the same selector at the corresponding
   result label. Each check is linear in that selector because
   every possible expected bit is public.

The two circuits in each lane have separate 24,576-byte equation
strips (input then result; ignore the result strip outside
committed mode). Within each circuit strip sample the following
arrays sequentially: all mix coefficients (156 for input, 155
for result), then all gate coefficients (156 for input, 155 for
result), then 25 binary weights, then 25 initial weights, then
14 final weights for block 0 (round 23) followed by 14 final
weights for block 1 (round 47). Next, for the input circuit
alone, sample count, eligibility and nonzero scale `c`. Finally
sample 64 groups of 48 row weights in bit-major order. Each
equation has its own multiplier and row index, or its own global
coefficient. A seed word (words 1 through 10) has its binary
check but no public initial value; its 10 initial weights at
indices 1 through 10 are still consumed from the tape and then
zeroed rather than skipped. Reindex rotations, inter-round links
and block comparisons by moving public weights exactly as for the
[earlier relation](ZERO-KNOWLEDGE.md#commitment-and-responses).

Let `W` denote all witness columns. Write `P(W)` for the weighted
residual. It has degree below `3K` because the public weight
polynomials have degree below K and the gates are at most
quadratic. Its sum on H is zero for a valid trace. The constant
term for a global subtraction is spread uniformly over H.
Per lane the prover commits in advance to independent uniform
masks R of degree below K and S of degree below `3K` subject
to zero sum on H. Use the same encoding and response equations
as [PTZ3](POST-QUANTUM.md#protocol-and-encoding).

```text
B = R + u.W
F = P(W) + c S
```

Send B at the 8,192 evaluation points of stride four, then the
12,288 coefficients of F. Check the 12 complete
[FRI folds](https://drops.dagstuhl.de/entities/document/10.4230/LIPIcs.ICALP.2018.14)
of B. Interpolate B and independently require every coefficient
from K onward to vanish. For F require
`F[0]+F[K]+F[2K] = 0` in coefficient notation. This exactly
tests the sum on H since K is invertible. Evaluate both sides
of both equations at every requested point in every lane.

## Statistical soundness

Fix an authenticated statement before drawing the pass key.
A statement is true when at least one eligible row and the
required seeds satisfy the commitment equations at that exact
target. The claim is existential. With binding it also respects
earlier openings of the IDs. It is not a proof of who holds
an opening. An online relay can enlist another prover.

An adversary may choose statements adaptively, retain arbitrary
quantum state, compute the concrete permutation and its inverse,
and abort at any time. It can even have unbounded computation.
The interface measures each message as classical bytes and fixes
it in verifier memory. Future verifier draws must be independent
of all prior state, including adversary advice. Count every
offer and every attempt, including failures and partial runs.
Use at most `2^192` offers and `2^192` attempts across all modes.
The proof counts every prefix that reaches each challenge. It
does not require independent behavior by the prover.

### One pass

Exclude the bad key event of probability at most V. Every
stored commitment either determines a unique vector or has
no opening. Complete missing vectors arbitrarily **before**
the challenge. This can only help a prover. Fix all vectors,
including all R and S columns, and set `e = 4778`. Call the
first challenge exceptional if there exist admissible B and F
responses agreeing at `N-e` or more points jointly for all
lanes. Ignore the fold check in this upper bound.

Here is the [fixed-vector argument](POST-QUANTUM.md#two-bounds-for-fixed-oracle-records)
with the live dimensions. Distance counts positions over the
entire tuple. The degree-below-K code has distance
`N-K+1 = 28673 > 6e`.

* If W is farther than e from every tuple of codewords,
  take the span of its columns. When some span vector is
  farther than `2e` from the code, put that vector in a
  basis. The random combination is uniform in this span.
  Fix all but its coefficient. At most one coefficient can
  put the blend shifted by R within e, by subtraction.
* Otherwise decoding within `2e` is unique throughout the
  span. This decoder is linear. Scaling preserves decoding.
  On addition the difference of the two candidate codewords
  has weight at most `6e`. The residuals after decoding have
  joint support larger than e, since otherwise W itself is
  near. Fix one successful blend if any. Differences of two
  successful blends decode by subtraction and uniqueness.
  At any `e+1` chosen positions of the residual support the
  residuals relative to the reference success are nonconstant
  affine forms of the random combination. A success must
  zero at least one form. A union bound gives `(e+1)/p` per
  lane, also covering the previous case.
* If W is within e, fix its decoded tuple. For a false statement,
  at least one trace equation on H is violated. The sum of P on
  H is then a nonzero polynomial of degree at most two in the
  weights. Each violated local equation contributes its own
  multiplier and row-weight monomial. The two output blocks
  use separate weights. Moving public factors to the selector
  preserves each monomial. The global sum uses its own weight.
* In this last case `(F-P)/c` for decoded W has degree below
  `3K` and must agree with the fixed S outside at most `2e`
  positions. There is at most one such polynomial, since
  `N-3K+1 = 20481 > 4e`. Thus S fixes this candidate before
  any weights, or success is impossible. Adding c times its
  sum cannot cancel the nonzero polynomial identically. The
  polynomial zero bound over independent sets of size at
  least `p-1` gives `2/(p-1)` per lane.

All 16 necessary lane events use independent coin strips.
Outside the exceptional event, after the complete replies
there are more than e disagreeing points. If group j has
`d_j` bad points, the chance of missing every one is the
product of `1-d_j/32`. The arithmetic-geometric mean bound
gives the last term below. Uniform infinite tapes with an
abort at each finite limit yield the same upper bound.

```text
L = ((e+1)/p)^16 + (2/(p-1))^16 + ((N-e)/N)^1024
  < 2^-232.
```

### Repetition and lifetime

The bound L applies after fixing any good public key and
history. Condition on the first pass, including any private
state it leaves behind. The second pass draws a fresh key
and fresh challenges, and the same false statement must pass
again. The probability of both passes succeeding with good
keys is at most `L^2`. Union bound the two bad key events and
the bad offer events separately. Including inconsistent
openings of either value, the lifetime probability is below

```text
2^192 * (D + 2 V + 2^-464) < 2^-257.
```

This calculation never replaces a hash with a random oracle.
It applies to the concrete deterministic encodings described
here under the stated verifier and implementation conditions.
See the [integer upper-bound checks](../test/zk4_budget.h).

## Privacy

The [formal proof](../proof/README.md#the-theorem) gives the conditional
simulation and comparison bounds below. It lists the [remaining
assumptions](../proof/README.md#what-remains-external). A separate
[two-server lookup](SHARING.md) obtains perfect privacy for a different
service using secret shares and private channels.

This section concerns a verifier that follows the protocol and a
possibly quantum observer of that verifier's view. It covers an
adaptive sequence of true claims with fresh independent seeds, at
most `2^32` sessions and at most that many input and result issuances
each. Count discarded draws. Give the observer the program, table,
target, mode and disclosed bytes or predicate. If the outcome of
a predicate or a refusal is public, keep it fixed as well. Use one
fresh commitment per private value. There are no private openings
in this view.

### Generator assumption

For each of the three exact, public `G_d` above, give a test
one classical sample. The sample is either `G_d(r)` for a uniform
secret 640-bit r or a uniform string of the same output length.
The seed is never given to the test. Assume that the absolute
difference in acceptance probabilities is at most `2^-246` for
the quantum tests used below.

More precisely allow an observer budget of `2^192` elementary
operations, including advice preparation, memory access and local
evaluations of the public functions. Charge the tests in the
assumption for this observer **plus** the rest of the experiment,
including the public inputs, one hybrid index, sampling up to
`2^32` sessions and their issuances and running the honest parties
or simulator. Count that overhead even when the observer does no
work itself. The tests can know the witness values and generate
all independent randomness other than the challenge seed. They
have no advice correlated with that seed. This is a single-sample
pseudorandom-generator assumption about these fixed functions,
with explicit reduction overhead. It is not a consequence of
digest width, the permutation checks below, a collision bound,
the random-oracle model or a FIPS security designation.

### Simulation argument

First hold the true public claim, including both IDs when present,
fixed. In an honest execution sample the verifier's independent
coins and hence the opened positions privately in advance. This
leaves the distribution unchanged. It is a step in the proof,
never permission for a live prover to learn future challenges.

1. For each **unopened** point replace the output of the point
   generator by an independent uniform string. One replacement
   costs at most `2^-246`. A test given one challenge sample can
   use it at the chosen position, since that seed is independent,
   is used nowhere else and will never be revealed. It computes
   everything else normally. An adaptively chosen next session
   can be included in the test. Index the hybrids chronologically,
   using a no-op when a slot is absent. At opened points generate
   the real seeds and the real deterministic pads.
2. After unbiased sampling, every unopened commitment now consists
   of uniform independent field elements, even conditional on its
   vector, key and all opened records. Both halves of the pad
   are independent. For the moment set aside sampling failures.
3. At the requested positions each witness column is uniform and
   independent of the private trace. Its 1,024 unused trace
   evaluations are uniform. With the 3,072 fixed trace values,
   prescribing any 1,024 values on the disjoint coset specifies
   exactly one polynomial of degree below K by interpolation.
   Different columns and passes use independent masks.
4. Conditional on all W and the verifier coins, B is uniform of
   degree below K. F is uniform of degree below `3K` with zero
   sum on H because P has zero sum and c is nonzero. R and S are
   independent, including across lanes. Thus B and F have these
   same distributions independently of W. Draw only the opened
   W values and all B and F polynomials. Recover R and S **at
   opened points only** from `B-u.W` and `(F-P(W))/c`. Reindexing
   the rotations moved only public factors, so these evaluations
   need no unopened W. Compute the opened commitments using
   their genuine seeds. The resulting view has the required
   distribution in message order and needs no private opening.
5. This gives simulation from the public claim. To include the
   hiding of the IDs themselves, now replace each fresh input or
   output generator answer by a uniform string. This costs at
   most two more single-sample changes per session. XOR with
   the fixed masks preserves uniformity. The preceding simulator
   uses only public bytes, so it can still compute the view with
   these IDs. No circuit witness for a changed ID is needed.
   When an ID is externally fixed, leave it as public input and
   claim only the additional privacy of the live messages.

### Sampling and total advantage

Even at a draw requiring a nonzero field element the chance
of rejection is at most `1/16` for a uniform word. Needing b
successes in a words and running out entails at least
`a-b+1` rejections. Union over subsets of that many draws,
bounding their number by `2^a`. The failure probability is at
most `2^-(4(a-b+1)-a)`. Exhaustion always refuses. These numbers
use the largest mode.

| Draw | Available words | Required | Failure at most |
|---|---:|---:|---:|
| Field masks per pass | 2,097,152 | 580,592 | `2^-1024` |
| Vector key per pass | 1,024 | 398 | `2^-1024` |
| Equation tape per circuit per lane | 6,144 | 3,465 | `2^-1024` |
| FRI tape per lane | 96 | 12 | `2^-244` |
| Uniform string for a point pad | 672 | 399 | `2^-424` |

For actual opened pads, testing exhaustion alone is also a
single-sample test. Its probability is at most `2^-424 + 2^-246`.
For unopened pads, charge the replacement and then the uniform
failure probability. Include even partial exchanges on failure
by charging their entire probability. Couple each uniform finite
sampler to independent uniform field draws until it exhausts.
The simulator can sample unrestricted field values for the
hidden masks. Its verifier tapes have the honest distribution.
The contribution of a discrepancy on any exhaustion is bounded
by the union below.

```text
per session <= (2 * 32768 + 2) * (2^-246 + 2^-424)
               + 32 * 2^-244 + 256 * 2^-1024
over 2^32 sessions < 2^-197.
```

This is an advantage against one simulated view. Comparing two
real selections with identical disclosures via that view costs
at most twice this advantage, below `2^-196`. The
[arithmetic test](../test/zk4_budget.h) uses upward rounding.
The argument does not cover a deviating verifier that adapts
the set of openings, a verifier that can reset the prover or a
compromised endpoint.

## Implementation evidence

The [production round](../src/keccak_round.h) separates the
linear steps and the nonlinear step. [sp_permute](../src/stark_hash.c)
applies these, followed by iota, exactly 24 times.
[The step test](../test/keccak.c) checks against
[FIPS 202 algorithms 1 through 7](https://nvlpubs.nist.gov/nistpubs/FIPS/NIST.FIPS.202.pdf#page=19).

* Theta, rho and pi are linear over bits. The production code
  uses XOR, permutations of words and rotations with fixed
  counts between 1 and 63. The shifted parts of a rotation
  have disjoint support. Hence equality on 1,600 basis states
  suffices for every input. The test derives the coordinates
  by recurrence and lists the affected bits independently.
* Chi first copies its five-word row. Each output bit then uses
  only the same bit position of that row. Testing all 32 inputs
  at each row and bit covers its truth table. Generate the 24
  iota words independently with the specified feedback rule.
* Composition now gives the specified permutation under the C
  unsigned integer semantics and the stated structure of the
  code. As a separate integration check, compare all 25 lanes
  to the [NIST empty SHA3-512 example, page 37](https://csrc.nist.gov/CSRC/media/Projects/Cryptographic-Standards-and-Guidelines/documents/examples/SHA3-512_Msg0.pdf#page=37).
  Only this test uses that example's suffix and rate.
* [PTZ4 relation tests](../test/zk4_relations.h) independently
  construct the padded 112-byte block, compare the three complete
  generator outputs, both field record sizes and the state before
  and after **both** permutations for both roles. They also
  exercise changed output blocks, links, selectors, eligibility
  and exhausted tapes. [PTZ3](POST-QUANTUM.md) still uses the
  earlier 96-byte rate and its own framing tests.

This is an implementation argument supported by executable checks.
It relies on the structure just described and a correct compiler.
It is not a machine-checked C proof or a proof of pseudorandomness.

## Operational limits

* Use the verifier's original offer, a fixed authenticated context
  and the independently agreed claim. The local party is responsible
  for the provenance and integrity of its files and channels. The
  verifier cannot recover that provenance from offer bytes. The
  CLI reads offer and private opening paths as regular files
  without following a final symlink.
* The statistical calculation uses ideal fresh verifier randomness.
  [The host](../src/zk_random.c) reads `/dev/urandom` and refuses
  on a failed draw. There is no silent deterministic fallback.
  For actual host randomness, add the distinguishing advantage of
  replacing the **entire** verifier random tape by ideal coins.
  For the privacy calculation also include all private draws.
  Let `h_s` and `h_p` be these joint costs for soundness and
  privacy respectively, each for the whole lifetime. The bounds
  become `2^-257 + h_s` for false acceptance or changed values
  and `2^-197 + h_p` for simulation under the generator assumption.
  Comparing two real views costs at most `2 * (2^-197 + h_p)`.
  For example, the [arithmetic test](../test/zk4_budget.h)
  checks that `h_s, h_p <= 2^-194` keeps all three below `2^-192`.
  Those two inputs are sufficient conditions. The test cannot
  establish them for an operating system.
* Quantum soundness here is for a classical, live interface. No
  public transcript verifier has this guarantee. Do not expose a
  snapshot of running verifier state, let a peer change retained
  records or reset a party with the same random tape. The program
  does not maintain a global count of offers or attempts.
* An output, several predicates or disclosure of an opening may
  identify a unique row. Repeated IDs link sessions. Timing,
  traffic scheduling, storage, swap, local memory, denial of
  service and compromised endpoints are outside the games.
  Protect private files and enforce timeouts in the transport.
* The result applies to the checked bounded machine and integer
  reader. It does not establish that a model ran or apply to
  arbitrary programs, other proof versions or another parameter
  choice. No independent security audit is implied.

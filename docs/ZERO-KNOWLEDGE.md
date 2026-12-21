# Zero-knowledge execution

PTZ is an experimental, transparent STARK with FRI for one
private lookup. Each proof shows that an allowed input opens
the expected commitment and satisfies the requested output
claim. The verifier knows the program, full table, integer
target and input commitment. It needs neither private opening.

| Mode | Additional public claim | Default bytes | PTZ3 bytes |
|---|---|---:|---:|
| Public (PTZ1) | Exact output and length | 4,751,720 | 6,939,024 |
| Committed (PTZ2) | Fresh commitment to the output and length | 6,021,520 | 8,526,224 |
| Predicate only (PTZ2) | A specified condition on the output holds | 4,751,760 | 6,939,024 |

In [private.lang](../examples/private.lang), 257 and 65535 both
return `00ff`. The public answer leaves two possibilities. Token
513 returns the empty string and 258 returns `00`. Each of those
outputs identifies a unique row. A proof of `nonempty` leaves
three possible rows. A proof of `empty` identifies 513. Use a
committed result when the verifier needs a binding result now
and someone may need the bytes later. A zero-knowledge proof
cannot hide what the public statement implies.

Use this profile to test the protocol locally. The
[security boundary](#security-boundary) matters for sensitive
data. [PTZ3](POST-QUANTUM.md) meets the numerical target in
a quantum random-oracle model. [PTZ4](LIVE.md) uses an online
verifier for statistical soundness and commitment binding.
Its [privacy calculation](LIVE.md#privacy) assumes an honest
verifier and pseudorandom generator output. The commands and
proof files below are separate from PTZ4. [PTS1](STARK.md)
and [PTF1](FORWARD.md) continue to disclose the selected input.

## Commands

Run from the repository root with new output paths. The compiler
checks the source for each command.

```text
make build
make check-zk
build/langc check --json examples/private.lang
build/langc weights examples/private.lang choices -o build/choices.ptw
build/langc certificate examples/private.lang choices build/choices.ptw -o build/choices.ptc
```

For the public example, put the three ASCII digits `257` in
`build/choice.txt`. One trailing LF is allowed. Supply the token
on standard input. Keep both that file and the new opening private.

```text
build/langc zk-commit examples/private.lang choices -o build/choice.secret < build/choice.txt
```

This command creates a 66-byte file with mode 0600 and
writes 192 lowercase hex digits and LF to stdout. If it cannot
write the commitment, it removes the opening file and exits 2.
Send the commitment through the channel used to agree on the
statement. Substitute those digits for `INPUT_ID` below.
Choose one mode. The commands share an input opening here for
comparison. Use fresh input commitments to avoid linking proofs
by the same ID. Proving reads exactly 66 private bytes, checks the target
and verifies the proof before publishing it. No command replaces
an existing output file. Agree on the expected claim separately.
Never derive it by reading the proof under test.

The commands below show the defaults. To use
[PTZ3](POST-QUANTUM.md#running-ptz3), insert `--ptz3` immediately
before the disclosure flag on both commands. Use the same
`zk-commit` and `zk-open` commands for PTZ1, PTZ2 and PTZ3.

### Public output

The verifier supplies the exact result in lowercase hex. Omitting
`--public` preserves both original PTZ1 command lines. For public
and predicate proofs, omitting `-o` writes binary proof bytes to
stdout.

```text
build/langc prove-zk examples/private.lang choices --public build/choices.ptw build/choices.ptc -o build/choice.ptz < build/choice.secret
build/langc verify-zk examples/private.lang choices INPUT_ID --public 00ff build/choices.ptw build/choices.ptc build/choice.ptz
```

Expect `ok` and exit 0. Change `00ff` to `00` and expect refusal.
For the empty output use an empty argument.

### Committed output

Give the prover two new paths. The argument after `--committed`
names the private result opening. The required `-o` names the
public proof. The command prints only a 192-digit output
commitment and LF. Use that commitment as `OUTPUT_ID`.

```text
build/langc prove-zk examples/private.lang choices --committed build/result.secret build/choices.ptw build/choices.ptc -o build/committed.ptz < build/choice.secret
build/langc verify-zk examples/private.lang choices INPUT_ID --committed OUTPUT_ID build/choices.ptw build/choices.ptc build/committed.ptz
```

Verification prints `ok`. The verifier can retain the commitment
without learning the selected length or bytes from the file.
The 128-byte private opening has mode 0600. It holds one length
byte, 63 result bytes padded on the right with zeros, and an
independent 64-byte nonce. Each proof uses a fresh output nonce,
even for the same input opening. If publishing either file or
the commitment fails, the command removes files it just created.

Only a recipient allowed to learn the result should run the
following command. It checks the opening against the program
and commitment, then prints the lowercase hex bytes and LF.
An empty output prints just LF. Use the same output commitment
for proof verification and opening. Both checks are needed to
associate a revealed value with the execution.

```text
build/langc zk-open examples/private.lang choices OUTPUT_ID < build/result.secret
```

### Predicate only

Both sides provide the condition. The prover refuses a false
condition and writes no proof. Success proves the condition
without creating an output commitment or result opening.

```text
build/langc prove-zk examples/private.lang choices --predicate nonempty build/choices.ptw build/choices.ptc -o build/predicate.ptz < build/choice.secret
build/langc verify-zk examples/private.lang choices INPUT_ID --predicate nonempty build/choices.ptw build/choices.ptc build/predicate.ptz
```

| Condition | Meaning |
|---|---|
| `empty`, `nonempty` | The result has zero bytes, or at least one byte |
| `length=1..4` | Inclusive byte length range, with endpoints from 0 through 63 |
| `prefix=00`, `suffix=ff`, `contains=00ff` | Match whole bytes at the start, end or anywhere |
| `one-of=empty,00,00ff` | Exact membership in a list of 1 through 32 distinct values |

Use decimal bounds without leading zeros and nonempty lowercase
hex strings of at most 63 bytes. In a list use the word `empty`
for zero bytes. Supply the same list order to verification.
The condition itself is public. Two conditions can accept the
same rows and still require different proofs.

### Targets and C API

For an inserted block replace `PTW PTC` in both proof commands
with `--gguf BASE FILE ID TABLE PTW PTC [...]`. Use the complete
[route list](FORWARD.md#commands). The selected table name still
follows the program. The [CLI test](../test/zk_cli.h) selects
the second of two slots, then changes the route, target mode
and base separately.

The [C API](../src/zk.h) takes the same immutable resolved
`ForwardTarget` as PTF1. Allocate the large proof on the heap
or in static storage. Use distinct buffers. Call `zk_commit`
to create an opening and public commitment. Keep the opening
out of logs and erase it with `zk_forget` when done. Pass
`zk_verify` an independent `ZkClaim` for public output.

| Mode | Prover | Expected claim | Verifier |
|---|---|---|---|
| Public | `zk_prove` | `ZkClaim` | `zk_verify` |
| Committed | `zk_prove_committed` | `ZkCommittedClaim` | `zk_verify_committed` |
| Predicate | `zk_prove_predicate` | `ZkPredicateClaim` | `zk_verify_predicate` |

The table above covers PTZ1 and PTZ2. For PTZ3 use the separate
`zk3_prove`, `zk3_verify`, `zk3_prove_committed`,
`zk3_verify_committed`, `zk3_prove_predicate` and
`zk3_verify_predicate` functions with `Zk3Proof`,
`Zk3CommittedProof` and `Zk3PredicateProof` in [zk.h](../src/zk.h).
See [Running PTZ3](POST-QUANTUM.md#running-ptz3).

Use `zk_open_output` for separate opening and `zk_parse_predicate`
to construct a typed condition. An error makes all output
buffers unusable. `zk_code` and `zk_cause` in [zk.h](../src/zk.h)
distinguish size, target, route, statement, predicate, opening,
field, path, FRI, constraint and resource failures, as well as
channel, offer and live-record failures used by [PTZ4](LIVE.md).
The PTZ1, PTZ2 and PTZ3 verification link excludes the prover and
entropy source.

## Statement

The verifier first runs the [S7 reader](WEIGHTS.md#total-check-and-feedback)
over all reachable predictions. It checks the weights, certificate,
token map, bytes, feedback, unique stop and padding at every row.
In GGUF mode it also checks both images, all requested blocks and
the selected ID and slot. An altered unselected row or block can
therefore invalidate a proof.

This finite check leaves a small private relation. For public
output Y let E be the set of matching rows. For a predicate,
evaluate it on every public result to get E. For committed
output E contains every actual row. Reject an empty E.
Require one selector bit per possible row, exactly one set bit
and zeros outside E. The selected token and a secret 64-byte
nonce must open the expected input commitment. For committed
output the same bit must select the value in the expected
output commitment, with its own nonce. The lookup is total
on this finite set. This proves the bounded machine and integer
result by exhaustive public checking plus private selection.
It gives no evidence of hardware execution, other activation
functions, cross-block inference, or arbitrary kernel programs.

## Protocol

This section specifies PTZ1 and PTZ2. For PTZ3 use the
[separate parameters and encoding](POST-QUANTUM.md#protocol-and-encoding).

Use the [PTS1 framed hash](STARK.md) with the 96-byte output
of KECCAK[832], full Keccak-f[1600] and pad10*1. The permutation
and padding follow [FIPS 202](https://csrc.nist.gov/pubs/fips/202/final).
This custom instance has no named SHA-3 designation. Each hash
absorbs `PTS`, byte 1, one purpose byte, then two parts. Each
part starts with its four-byte big-endian byte length.

| Tag | First part | Second part |
|---:|---|---|
| 32 | PTS1 program ID | Two-byte big-endian token, zero byte, 64-byte nonce |
| 33 | Four-byte point index | 64-byte leaf salt and 204 or 359 field words |
| 34 | Left child | Right child |
| 35 | Entire mode-specific header | All block roots in order |
| 36 | Tag 35 seed | Lane and block counter |
| 37 | Tag 35 seed | All polynomial responses in order |
| 38 | Tag 37 seed | Lane and block counter for FRI |
| 39 | Tag 37 seed | Zero and block counter for queries |
| 40 | Program ID | Length byte and 63 padded result bytes |
| 41 | Tag 40 digest | Three zero bytes and the independent 64-byte output nonce |
| 42 | Tag 35 seed | Lane and block counter for the second permutation |
| 43 | One-byte predicate kind | Canonical predicate parameters |

Lane and counter are each four bytes, big endian, starting
at zero. Only the last rate block of tag 32 contains private
data. Its bytes 13 and 14 carry the token. Byte 15 is zero.
Bytes 16 to 79 carry the nonce. The verifier computes the
public state just before the second permutation with those
private bytes zeroed. The equations XOR in the selected token
and leave the 512 nonce bits free. Check the first 12 lanes
against the expected commitment after 24 rounds.

For committed output, compute tags 40 and the public part of
41 for each row. Never send the selected tag 40 digest. Tag 41
has the same frame lengths as tag 32. Each candidate supplies
the state just before its final permutation, with the private
nonce bytes zeroed. The proof fixes all non-nonce bits to the
state selected by the input's one-hot column. Boolean bits at
the nonce positions represent the state after absorbing any
64-byte nonce. The first 12 final lanes must equal the expected
tag 41 commitment.

For tag 43 use kinds 1 through 7 in order for `empty`, `nonempty`,
`length`, `prefix`, `suffix`, `contains` and `one-of`. The first
two have zero parameter bytes. A range uses its two bounds as
bytes. Encode a pattern as one length byte followed by the raw
bytes. A list concatenates these encodings in order. Its length
framing is unambiguous, including zero-byte entries.

### Trace and field

Use p = 2,013,265,921 = 15 times 2^27 plus 1. The
[domain check](../src/zk_field.c) takes g = 31^((p-1)/65536)
mod p and verifies its order. Set K = 4096, N = 32768,
H[i] = g^(16i) for i below K, D[j] = g^(1+2j) for j below N.
H and D are disjoint. This profile uses a small prime for the
bit circuit and 24 independent batches. The public formats
retain their own fields.

Each witness column is a polynomial of degree below K. At
H[64b+t], b is the bit index from 0 to 63 and t is the round
from 0 to 23. Fill the remaining 40 positions of each bit
independently and uniformly. The [witness](../src/zk_witness.c)
uses word operations. The [equations](../src/zk_air.c) use
field arithmetic. For bits use `x+y-2xy` for XOR.

| Columns | Meaning |
|---|---|
| 0 to 24 | Input A, with boolean and frame checks at round 0 |
| 25 to 44 | Four running parity stages for each of five column sums C |
| 45 to 49 | Last parity rotated by one bit |
| 50 to 54 | Theta differences from the two neighboring parities |
| 55 to 79 | A after theta |
| 80 to 104 | Rotated and permuted words after rho and pi |
| 105 to 129 | Chi products, complement of the next bit times the second next bit |
| 130 to 154 | Chi output before iota, then linked by the round constant to the next A |
| 155 | Selection bits at round 0, with the first 32 used for the table |

At the last round compare chi output with the public digest
after undoing the last iota. At the first round require the
selection bits to be boolean, to sum to one over the first 32
positions and to vanish there on absent or mismatched rows.
The weighted sum of the selected token bits fixes the two
token bytes. All input state bits are boolean. The gate equations
propagate this through the permutation.

Committed output adds columns 156 to 310. They repeat columns
0 to 154 for the second permutation. Both circuits read column
155. For each non-nonce bit of the initial output state the
expected value is the sum over rows of that row's public bit
times its selector. Move each bit's weight to the corresponding
selector position for the sum over H. No second selector is
committed. Substituting a different row's result can satisfy
these constraints only when it has the same committed value,
subject to hash binding.

### Commitment and responses

1. Extend every column W to D. For each lane j from 0 to 23
   sample independent polynomials R_j of degree below K and S_j
   of degree below 3K. Choose all coefficients uniformly except
   `S[0] = -S[K] - S[2K]`. This makes the sum of S on H zero.
   Commit 156 W values (311 for committed output), 24 R and 24 S
   values at each D point. Use a fresh salt per point. Split D
   into 2,048 consecutive blocks of 16 leaves. Use four levels
   of ordered binary hashing per block. Tag 35 commits the
   header and all roots before the challenges.
2. Draw independent field coefficients from tag 36 per lane.
   Use a vector u for the W columns, one multiplier per equation,
   a random weight per real bit and round, and a nonzero scalar c.
   The [challenge code](../src/zk_air.c) fixes their order.
   For the additional 155 columns, tag 42 supplies 155 batch
   coefficients, 155 gate coefficients, 25 bit checks, 25
   initial and 12 final coefficients, then 64 groups of 24
   position weights. Combine both circuits into one B and one
   F per lane. Check selection and add each mask just once.
   Each gate equation contributes its multiplier times its row
   weight times its residual. The selector sum has one multiplier.
   Interpolate public weights with zeros on free positions. In a
   rotated or next-round term, move the weight to the source
   index modulo K. This reindexing preserves the sum on H.
   Divide the public constant term by K. The result P(X) has
   degree below 3K, since each term multiplies at most two wire
   polynomials and one weight. The constraint is **sum over H
   equals zero**. Reindexing can change individual terms.
3. Send the values of `B = R + sum_i u[i] W[i]` on D[4i] for
   i below 2K and the 3K coefficients of `F = P + c S`.
   Check `F[0] + F[K] + F[2K] = 0`. The response order is B
   then F for each lane. Tag 37 commits all responses before
   deriving any fold challenges or queries.
4. Derive 12 independent fold challenges per lane from tag 38.
   Use all pairs x and -x of B. As in
   [FRI](https://drops.dagstuhl.de/entities/document/10.4230/LIPIcs.ICALP.2018.14),
   at x squared take the even part plus the challenge times the
   odd part. Compute the even part as `(B(x)+B(-x))/2` and the
   odd part as `(B(x)-B(-x))/(2x)`. Square the domain at each
   step. The last two values must agree. All layers are computed
   from the full blinded first layer. No private column is folded
   in the clear.
5. Take one independent low nibble per tag 39 byte to choose
   one point from each block. Authenticate its complete salted
   leaf and four siblings. Interpolate B from its 2K values.
   At every chosen point, check both B and F against the opened
   W, R and S, using only public shifts. These are the only
   openings of the private oracles.

For field coins take the high 31 bits of successive big-endian
32-bit words. Skip candidates at least p, and zero for c. Refuse
after 256 hash blocks per challenge stream. The prover draws
the nonce, field masks and leaf salts from the OS. It rejects
out-of-range mask candidates and caps the pool at 512 fills of
4,096 words. Any entropy or budget failure aborts publication.

### Wire format

All field words are four-byte big-endian integers below p.
Both headers use the [PTF1](FORWARD.md) route and binding
rules with magic `PTZ`. The public format retains version 1.
The [verifier](../src/zk_verify.c) reconstructs it from the
caller's target and claim before accepting any opening.

| Offset | Bytes | Content |
|---:|---:|---|
| 0 | 8 | Magic, version, route count, ID and two-byte slot |
| 8 | 96 | Program and complete PIT1 identity |
| 104 | 96 | Checked pair binding, including images when routed |
| 200 | 96 | Private input commitment |
| 296 | 64 | Length, output and zero padding |
| 360 | 196,608 | 2,048 ordered roots |
| 196,968 | 1,966,080 | 24 responses of 8,192 values and 12,288 coefficients |
| 2,163,048 | 2,588,672 | 2,048 records of salt, 204 words and four digests from leaf to root |

PTZ2 keeps the first 296 bytes with version byte 2. The verifier
selects the size and reconstructs the header from the expected
mode. Any change to the mode, result ID or predicate changes
the input to tag 35 before the first challenge.

| Offset | Bytes | PTZ2 content |
|---:|---:|---|
| 296 | 8 | Mode byte (1 committed, 2 predicate) and seven zero bytes |
| 304 | 96 | Tag 41 result commitment or tag 43 predicate digest |
| 400 | 196,608 | 2,048 ordered roots |
| 197,008 | 1,966,080 | 24 blinded responses in the PTZ1 order |
| 2,163,088 | 3,858,432 or 2,588,672 | 2,048 records of salt, 359 or 204 words, then four digests |

## What the masks hide

Consider the public-coin protocol with ideal committed oracles
and only the prescribed openings. Fix the statement and the first
round of random challenges. For any honest witness the following
simulator uses only public data.

1. Draw each B uniformly from degree below K and each F uniformly
   from degree below 3K with sum zero on H. These are the real
   distributions. Independent R hides the whole batch including
   all FRI folds. Multiplication by nonzero c and translation by
   a valid P permute the zero-sum space of S.
2. For the requested D points, draw independent uniform values for
   every W column. The difference space of a column consists of
   multiples of the vanishing polynomial of its 1,536 fixed slots
   by polynomials of degree below 2,560. The multiplier never
   vanishes on D. Interpolation onto any 2,048 distinct points is
   surjective with equal-sized fibres. Thus these openings are
   uniform for every possible set of private values.
3. Recover each requested R value by subtracting the public
   combination of opened W values from B. Recover each S value
   as `(F-P)/c` at the same point. No gate needs an extra W
   opening. This gives the exact joint distribution even with
   the full blinded responses visible.

The [mask test](../test/zk_relations.h) constructs two selector
columns with different legal selections and the same 2,048
sampled values. It also checks every wire family before hashing.
These test cases exercise the argument. They cannot by
themselves establish zero knowledge.

For background on randomized interleaved Reed-Solomon codes see
[Ames et al., sections 4.1 and 4.6](https://acmccs.github.io/papers/p2087-amesA.pdf).
For the need to mask the polynomial entering FRI see
[Haböck and Al Kindi, protocol 2](https://opencryptology.org/2024/1037/versions/20260428T172000Z.pdf).
PTZ uses its own equations and parameters. Both PTZ2 modes keep
the same number of free slots and openings per column. The
simulation applies to all 311 columns in committed mode.

### Simulating the file

For a true public statement, fix the input commitment, mode
and corresponding public claim. Model tag 33 alone as an independent programmable
random oracle with classical queries. Assume fresh independent
uniform salts and field masks. In this model the simulator can
also produce the Merkle paths and the Fiat-Shamir transcript.

1. Draw one independent 96-byte digest per point. Build the
   ordered trees and derive tag 35 from the real header and
   these roots, then derive tag 36 (and tag 42 for committed
   output) from the tag 35 seed.
2. Draw B and F as above. Compute tags 37 to 39 normally and
   use the resulting point indices in the opening simulation.
   The query set may depend on B and F because these blinded
   responses are independent of W given the first challenges.
3. For each queried index, draw a fresh 64-byte salt and program
   tag 33 on that index, salt and simulated field words to return
   the digest chosen in step 1. Supply its four siblings. Leave
   all other oracle answers alone.

In a real proof the indexed, salted leaves give the same fresh
digests unless an observer queries a leaf input before disclosure
or guesses an undisclosed one later. Each external oracle query
names one index and guesses one 512-bit salt. For m proofs and
q total external queries a union bound on these guesses and
same-index salt repetitions across proofs is
`(m q + 32768 m (m-1)/2) / 2^512`. This argument concerns the
proof given the public statement. It gives no hiding guarantee
for the statement itself or for an implementation of tag 33
with a fixed hash.

## Ideal soundness

Here the statement and committed oracles are fixed before the
first independent public coins. All responses are fixed before
the independent FRI and query coins. Assume exact field arithmetic,
the specified public checks and binding oracles. Count distance
in positions, jointly over all W columns. Take e = 4,608.

If a consistency check differs at more than e positions, the
chance of missing all of them is at most `(1-e/N)^2048`.
For block i with d_i errors the miss probability is `1-d_i/16`.
Multiply these independent factors and use the arithmetic mean
bound. This also covers the union of errors across lanes.

**Far case.** Suppose the committed columns have joint distance
greater than e from the degree-below-K code. The minimum distance
is 28,673, greater than 6e. For any fixed mask vector R, the
chance that R plus a uniform linear combination of W is within
e of a codeword is at most `(e+1)/p`.

- If the span contains a vector farther than 2e, condition on
  all other basis coefficients. At most one coefficient along
  that vector gives distance at most e, by subtraction.
- Otherwise every span vector has a unique nearest word within
  2e. This decoding map is linear, since the discrepancy for
  addition has weight at most 6e and is a codeword. The union
  of the residual supports has size greater than e. If any
  shifted combination is within e, fix one as a reference.
  Subtracting any two successful shifted words decodes their
  difference uniquely. Relative to the reference, each of
  e+1 chosen support coordinates is a nonconstant affine
  function of the random coefficients. At least one must be
  zero. Apply the union bound.

A B interpolant of degree at least K and below 2K can pass its
12 folds with probability at most `12/p`. In the last difference
each coefficient of degree K or higher has a distinct multilinear
monomial in the fold coins, according to its low 12 index bits.
The final pair consists of opposite nonzero points. Apply the
polynomial identity bound. Thus, barring a missed inconsistency,
each independent lane needs either a close blend or a false
fold acceptance.

**Near case.** Decode W within e. A false statement violates
at least one constraint on H. Otherwise the input bits, one-hot
selection, copied token and permutation give an input witness.
For a predicate the selector also lies in the satisfying set.
For committed output the same selector and the second permutation
give a witness for the output commitment. The additional linear
selection equations and quadratic gates use independent weights
and keep the same degree bounds.
The weighted sum is a nonzero polynomial of degree at most two
in the independent equation and position weights. Each residual
has a distinct multiplier or multiplier-position pair.

For each lane, if consistency misses at most e positions in the
full domain, `(F-P)/c` computed with decoded W agrees with the
committed S vector except at most 2e positions. There is at
most one such degree-below-3K polynomial since its code distance
is 20,481, greater than 4e. Thus even a dishonest mask fixes a
unique candidate independently of the challenges, or cannot
pass. Its sum times c adds an independent linear term. It
cannot cancel the nonzero constraint polynomial identically.
The probability of a zero sum is at most `2/(p-1)` per lane.

A conservative combined bound for one false statement in this
ideal protocol is

```text
(1-e/N)^2048 + ((e+1+12)/p)^24 + (2/(p-1))^24 < 2^-447.
```

The first two exponents are approximately 447.78 and 449.59.
Refusing exhausted sampling budgets can only reduce acceptance.
For m such trials union bound by m times the single-trial
bound. Use fresh masks on every run.

## Security boundary

For PTZ3 see the [quantum game](POST-QUANTUM.md#game) and
[limits](POST-QUANTUM.md#limits). The next paragraph concerns
PTZ1 and PTZ2.

The ideal calculations above cover the algebraic relation and
the specified opening budget. The file format replaces ideal
oracles with salted Merkle trees and public coins with hash
outputs. The file simulation assumes an ideal leaf hash.
Soundness also needs hash binding and a reduction for adaptive
queries and repeated proofs. The concrete Keccak instance, OS
randomness, quantum queries and full noninteractive construction
have no 192-bit security proof here. No lattice assumption or
trusted setup is used.

Keep private files local. A disclosed nonce can allow a search
over the public table. Revealing the output opening discloses
the result and length. It does not include the input nonce.
Proofs can be replayed. Reusing the same input commitment links
proofs. Several successful predicates on the same commitment
can narrow the possible rows to one. The header identifies
the mode. The table bound, every candidate length and the public
condition are visible. Committed and predicate proofs omit the selected length, which may
still follow from the claim. Process timing, memory,
terminal echo, logs, filesystem access and compromised randomness
are outside the model. Never include a secret in the public
source or choose a secret by editing the public table.

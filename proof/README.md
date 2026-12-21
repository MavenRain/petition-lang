# Petition privacy

[PTZ4](../docs/LIVE.md#privacy) has a **conditional** honest-verifier
privacy theorem. With the specified single-sample assumption and ideal
fresh randomness, the advantage of distinguishing one real view from
the simulator is below `2^-197`. Two selections that disclose the same
information differ by less than `2^-196`. Both bounds cover the whole
lifetime. A [two-server alternative](../docs/SHARING.md) has exact
privacy in a different trust model.

## Check the proofs

Run from the repository root.

| Command | What it checks |
|---|---|
| `make check-privacy-laws` | Petition checks [three bit laws](Privacy.lang), [lifetime bounds](Bounds.lang) and formatting. This also runs in `make check` and `make check-zk`. |
| `make check-privacy` | Also run the [C budget test](../test/zk4_budget.h), build the Lean library, check [theorem dependencies and examples](test/Checks.lean), compare [budget numerators](test/Bounds.lean) with Petition and compare the [C](test/vectors.c) and [Lean](test/Vectors.lean) vectors byte for byte. |

Petition's [finite comparisons](../docs/CELLS.md#complete-finite-comparisons)
enumerate at most four arguments and 4,096 assignments. `relabel` checks
the observation and inverse for all eight triples of mask bits and a
coin. `accumulate` checks all sixteen updates of two answer bits with
two shares of a selector bit. `disclosed` checks the four cases of
simulating either reply bit from the other and the disclosed output.
Run `build/langc build proof/Privacy.lang` to see the counts.

Petition's [kit](../docs/SAFETY.md) checks the lifetime arithmetic in
units of `2^-256`. Each smaller cost rounds up to one. Its checked
`Nat` operations require results strictly below `2^64`. Scaling the
simulation cost by 32 and the two-view cost by 16 therefore checks the
`2^-197` and `2^-196` bounds. With the host allowance included, the
two-view cost itself must fit. Equality with `2^-192` would overflow.
Petition also checks `comparison` over independent budgets for the
two runs. Its arguments count unspent attempts, input issuances,
result issuances and host units, in that order for each run. Zero
remaining maximizes the charge. Subtraction floors at zero, so each
count covers the full permitted range. This is an arithmetic check.
The caller must enforce the lifetime caps.

The whole-experiment proofs use Lean for induction, indexed families
of tapes and unbounded integer arithmetic. [`Budget.nativeBound`](PetitionPrivacy/Budget.lean)
proves that the rounded totals upper-bound the finer calculation.

The optional Lean package uses only the [pinned toolchain](lean-toolchain).
Run `lake build` in this directory to build just the library. To use it
locally, add the following to a downstream `lakefile.toml`, adjusting
the path, then use `import PetitionPrivacy`.

```toml
[[require]]
name = "petitionPrivacy"
path = "../petition-lang/proof"
```

## The theorem

Read [Theorem.lean](PetitionPrivacy/Theorem.lean) in namespace
`PetitionPrivacy.PTZ4`. Fix one observer and its public interaction
tree. It may choose future requests from earlier views. Use at most
`2^32` attempts and as many input and result issuances **each**.
Include discarded draws and interrupted exchanges. Count the program,
table, target, mode, disclosed output or predicate, visible decisions
and externally fixed identifiers as public. Exclude private openings,
side channels, resets and deviations from the honest verifier.

| Result | Statement |
|---|---|
| [`HonestRun.fixedIDs`](PetitionPrivacy/Interaction.lean), [`Honest.fixedIDs`](PetitionPrivacy/Interaction.lean) | Exact simulation of the extended experiment with original IDs, after the unopened point replacements. |
| `simulation` | Ideal host coins give a difference at most `Budget.total` in units of `2^-1024`. |
| `idealHostPrivacy` | The strict single-view and two-view bounds above, via the same simulator. |
| `hostSimulation` | Add the cost of replacing the **joint** host tape once per real experiment. |
| `privacy192`, `sameDisclosure192` | A host cost of at most `2^-194` for each experiment suffices for strict advantage below `2^-192`. |

[Scores](PetitionPrivacy/Score.lean) represent a real probability `p` by
`floor(p * 2^(1024+r))` at every precision `r >= 0`. A cost of `a`
allows an integer gap of `a * 2^r` at that precision. This is equivalent
to a real gap at most `a / 2^1024`. In one direction, add an integer
before rounding. In the other, any positive excess eventually exceeds
one unit at a sufficiently fine precision. `Below` also requires strict
slack in the integer cost. The model uses ordinary properties of means
and event probabilities, so it needs no rationality assumption on a
quantum test's acceptance probability.

## How the proof works

1. [Replace unopened points](PetitionPrivacy/Hybrid.lean). A
   `PointExperiment` branches on a common draw, stops, or supplies one
   fresh generator output. Induction gives one `2^-246` charge per
   replacement. The test accepts the output alone. The continuation
   includes subsequent requests.
2. [Count sampler failures](PetitionPrivacy/Sampling.lean).
   [`Sampling.exactCount`](PetitionPrivacy/Words.lean) proves the
   recurrence by summing the retry rule over all 31-bit word strings.
   Each request rejects at most `2^27` possible words. `Sampler.bound`
   covers any fixed mix of ordinary and nonzero draws up to the cap.
   `Sampling.dominates` proves that a failure implies failure on the
   same tape for a full set of nonzero requests. The exhaustion bound
   therefore covers a mix that varies with earlier observations.
   This implication does not require independence between those
   choices and the tape.
   For successful ordinary draws,
   [`Sampling.unbiased`](PetitionPrivacy/Fairness.lean) pairs the
   tapes producing any two target field lists of the same length.
   This keeps every rejected word and any unused suffix.
   The opened-point test counts 399 ordinary draws, including zeros.
   `Sampling.fieldShort` proves agreement with the field decoder.
   [Opened seeds](PetitionPrivacy/Failures.lean) stay real. Apply the
   generator hypothesis to the exhaustion test alone. The [union
   calculation](PetitionPrivacy/Events.lean) permits arbitrary correlation
   across slots and charges the entire probability of a failed exchange.
3. [Rename uniform coins](PetitionPrivacy/Simulator.lean). For each
   pass, fix independent verifier coins in advance in the proof. The
   [actual indices](PetitionPrivacy/Domain.lean) give two grids sharing
   3,072 trace rows. The [root calculation](PetitionPrivacy/Powers.lean)
   supplies [inverses for the gaps](PetitionPrivacy/Gaps.lean) between distinct powers. [Synthetic
   division](PetitionPrivacy/Division.lean) gives [interpolation](PetitionPrivacy/Interpolation.lean)
   on each grid. Restricting that bijection to the [fixed
   rows](PetitionPrivacy/Geometry.lean) sends the free masks to the
   1,024 opened values in each column. Independently translate the
   response masks to `B` and `F` in all sixteen lanes. The simulator
   recovers `R` and `S` only at the openings. It draws the hidden
   records directly and [recomputes](PetitionPrivacy/Record.lean)
   the revealed records. `sessionCoupling` matches both passes for
   every tape. `Coupling.event` gives a bijection even after restricting
   to the tapes accepted by an arbitrary test.
4. [Replace fresh IDs](PetitionPrivacy/Interaction.lean) after simulation.
   `Honest` requires a valid witness only on the original branches.
   The public simulator runs on any replacement ID. XOR with the label
   mask permutes a uniform string. Make an externally supplied ID part
   of the public claim and omit its issuance to measure only the added
   leakage of the exchange.
5. [Sum the costs](PetitionPrivacy/Budget.lean). Each attempt has
   63,488 unopened points, 2,048 opened points, 32 FRI tapes and
   at most 68 other long tapes. The ID budget is separate. The exact
   integer sum fits the more conservative published formula, which
   allows 256 long tapes. The comparison of two real executions adds
   two simulation costs.

For the general argument about neighboring experiments and agreement
outside a failure event, see [Shoup, *Sequences of Games*](https://www.shoup.net/papers/games.pdf).

## What remains external

* **Generator security.** [Generator.lean](PetitionPrivacy/Generator.lean)
  fixes the three functions, including the header, 640-bit seed,
  padding, permutation and squeeze lengths. `Hiding` assumes the
  [single-sample bound](../docs/LIVE.md#generator-assumption) for each
  eligible test. This includes the `2^192`-operation observer plus the
  cost of the surrounding reduction, including branch data and the
  complete continuation. Each appeal needs eligibility. The tests
  must receive no advice correlated with the fresh seed. Lean does
  not model quantum circuits, count their gates or establish this
  hypothesis from Keccak.
* **Experiment and implementation.** `Refinement` states how an actual
  execution with ideal coins must fit the three stages. The means,
  probability laws, scores and public tree must describe that execution.
  Check fresh independent sampling, the slot limits, the distribution
  of each slot's word tape or revealed seed, and coupling to the
  extended experiment until exhaustion. `OpenTest.uniform` states that
  projecting a uniform string to its 672 high 31-bit words gives the
  uniform product distribution. These are obligations on the caller.
  The type system cannot tell whether a public continuation secretly
  captures witness data. Both selections must have the same public
  strategy, including the response to any public failure.
* **Trace and encoding.** `Witness` requires full terms of the stated
  degrees, a zero-sum residual and agreement with the local equations.
  The derivation from the C AIR for every true trace, the FFT, mask
  generation, wire encoding, control flow and C memory behavior are
  outside the proof. The [implementation tests](../docs/VALIDATION.md#ptz4-checks)
  exercise these boundaries on particular inputs.
* **Host coins.** `Run.randomness` is a separate lifetime hypothesis
  covering private draws and verifier randomness. No claim about a
  particular OS entropy source follows from passing the checks.

The result concerns privacy. [Statistical binding and live
soundness](../docs/LIVE.md#statistical-soundness) use separate
arguments. A saved transcript carries no fresh verifier challenge.

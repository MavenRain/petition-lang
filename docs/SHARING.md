# Private lookup with two independent servers

**Yes, the row can be hidden perfectly from either server.** This
requires a different service from [PTZ4](LIVE.md). The input owner
shares a selector with two parties and an authorized recipient gets
the answer. There is no public input ID, result ID or portable proof.
Use this model only when the sender can be trusted to submit a valid
selection and the servers follow the protocol. The [stronger option](#if-a-party-can-cheat)
below addresses a different threat model.

This is a design study with [executable definitions and proofs](../proof/README.md).
It adds no endpoint, CLI mode or wire version. A local owner who
only wants to read its own public table can already do so directly.
The reason to involve servers here is to deliver a result to a
different party or to hold it for later release.

## Participants and channels

* The owner knows the token. It validates the agreed program and
  target, maps the token to an occupied row and chooses fresh,
  independent, exactly uniform query coins. An unrecognized token
  is a local refusal. A visible refusal must be treated as disclosure.
* Servers A and B hold the same validated public table with the same
  ordering. Each receives just its query share. Use independent
  operators and keep both shares out of any common logging, backup,
  support or monitoring system.
* Each server sends its answer to the authorized recipient, which
  receives neither query. Bind messages to the same request, roles,
  table version, target, mode and authorization. Refuse mismatches,
  missing responses and replays. These are requirements on a service.
* Assume ideal private authenticated point-to-point channels. Public
  context, mode, participation, sizes and scheduling are fixed or
  disclosed. Ordinary computational encryption or a pseudorandom
  source for the shares introduces its own computational assumptions.

The observer is passive. It may see either one fixed server's view,
the recipient's view, or the recipient and that same server together.
It can compute without limit. It cannot read the owner's randomness
or collect both query shares, even at different times for the same
request. The proof permits adaptive requests under a fixed
observation policy. It gives no protection against a moving corruption
that eventually obtains both sides.

## Protocol

Use the random-subset scheme of [Chor, Goldreich, Kushilevitz and
Sudan, section 3.1](https://web.cs.ucla.edu/~miodrag/cs259-security/chor95private.pdf).
Apply it bitwise to an entire fixed-width public payload. Separating
the owner from the recipient and considering their allowed views are
specific to this study.

1. Prepare 32 entries `T[j]` using [the checked lookup](LOOKUP.md).
   Zero-fill unused slots. Use zero-based indices. The owner checks
   `i < occupied` before sharing. Bit `j` of a query has weight `2^j`.
2. Draw a uniform 32-bit word `q`. Send `q` privately to A and
   `q XOR (1 << i)` privately to B. These are additive shares over
   the two-element field of the one-hot selector.
3. Each server computes `A(s)`, the XOR of every `T[j]` for which
   its local word `s` has bit `j` set. The empty XOR is the all-zero
   payload. The server sends this fixed-width answer to the recipient.
4. The recipient XORs the two answers. Each row other than `i` occurs
   zero or two times. Row `i` occurs once, so the result is `T[i]`.

For example, let `q = 0x80000002` and `i = 1`. A includes rows 1 and
31. B receives `0x80000000` and includes row 31. The two copies of row
31 cancel, including its length byte. This case is in the
[executable checks](../proof/test/Checks.lean).

### What can be released

| Requested behavior | Public payload or server action | Payload traffic |
|---|---|---|
| Exact result | One length byte and at most 63 bytes, padded on the right with zeros. The example packs byte zero in the low byte. | Two 4-byte queries and two 64-byte answers, 136 bytes total |
| Predicate only | Precompute the predicate on each **occupied** row and zero-fill unused slots (`j >= occupied` set to bit 0). Return only a single answer bit per server, encoded as byte 0 or 1. If the original policy reports only true claims, an observed failure is public too. | Two 4-byte queries and two 1-byte answers, 10 bytes total |
| Hidden result | Retain the two answer shares privately. For a later authorized release send both answers to the recipient. | 8 bytes now and 128 bytes on release |

These counts exclude metadata, validation, channel protection and
failure handling. The hidden-result row is a proposed storage policy.
Use an independent, stateful reference with immutable, versioned
associations and a release policy. It gives up PTZ4's independently
checkable opening against an ID. Either server can prevent release.
There is no proof here of storage integrity, availability or stateful
deferred share release.

Duplicate outputs work unchanged. Disclose only what is authorized.
If several predicate answers identify a row, that inference is already
possible from the authorized results.

## What is proved

* [Recovery](../proof/PetitionPrivacy/Sharing.lean) holds for every
  table, all 32 possible indices, any query coins and any payload
  width. The definition works on padded slots too. The service must
  enforce occupancy and the relation to a real token.
* [One server](../proof/PetitionPrivacy/Server.lean) can be simulated
  by drawing a uniform local word and computing its answer from the
  public table. For A the change of coins is the identity. For B it
  toggles bit `i` and is its own inverse. Its view is independent of
  the row even when rows have **different** outputs.
* [The recipient together with either server](../proof/PetitionPrivacy/Server.lean)
  can be simulated given the table and `y = T[i]`. Simulate the local
  query and answer `a`. Put `a XOR y` in the other answer slot. Keeping
  just the two ordered answers gives the recipient's simulator. An
  individual answer can lie in a small subspace of the payload space.
  The proof uses its actual distribution.
* [Adaptive composition](../proof/PetitionPrivacy/Adaptive.lean) gives
  a reversible mapping on complete, fresh coin tapes for every finite
  schedule, including early stops. For a fixed payload width,
  `sameTables` erases the row for one server, `sameDisclosures` retains
  the authorized result for the joint view and `sameReplies` covers the
  recipient alone. `sameAnyTables`, `sameAnyDisclosures` and
  `sameAnyReplies` allow the payload width to vary from step to step
  (such as mixing 512-bit exact results and 1-bit predicates) with each
  width disclosed. Each of these six results covers a uniform per-step
  observation policy (all server-only or all immediately disclosed),
  rather than mixed unreleased and released requests or stateful
  deferred release; `Schedule.adaptive` supports custom per-step action
  sums. When the public schedules agree, both experiments have exactly
  the same number of accepting tapes for every test. The distinguishing
  advantage is zero under these assumptions, with no generator, query
  budget or hardness hypothesis.

## If a party can cheat

Two shares alone do not certify a one-hot input. The two local
calculations are linear, so arbitrary shares specify a linear
combination. Either server can return an incorrect value. Private
channels authenticate the sender, with no guarantee that the sender
computed correctly. A noncollusion agreement alone establishes none
of these facts.

One narrow option is a trusted intake party. It validates a token
and distributes its two shares once, under an agreed public reference.
The parties then trust intake for input consistency and privacy.
If that trust is unavailable, consider verifiable secret sharing and
secure multiparty computation.

For example, in a synchronous system with private channels, a BGW
protocol can provide perfect security for one static malicious
corruption among four computing parties. The thresholds are `t < n/3`
for malicious faults and `t < n/2` for passive faults. See
[Asharov and Lindell, theorem 1](https://eccc.weizmann.ac.il/report/2011/036/revision/2/download/#page=1).
The threshold counts **all** corrupted participants in the chosen
model. External input and output parties need specified roles and
secure interfaces too.

A candidate functionality would accept one shared token, verify
membership against the agreed table, derive the selector internally
and emit only the authorized bytes, predicate or shared output.
For an existing selection it would read the same previously accepted
secret state. Secure evaluation alone cannot certify an external
fact about the origin of a submitted token. Agreement on the input
source, a refusal policy, authenticated state, joint randomness and
reconstruction rules would all be part of the service. The
two-server proof does not implement or certify that functionality.

**Decision.** For an honest sender and two independent, passive
operators, the simple protocol gives exact privacy with small
messages. For an untrusted sender or a requirement to verify a
prior commitment, keep PTZ4 under its stated assumptions or specify
and verify the stronger service before changing protocols.

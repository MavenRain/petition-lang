# petition-lang specification

S1 specification with S2 limits and S3 storage, 2026-12-18 UTC.
[The request](design/DESIGN.md) sets
the requirements. [The plan](docs/PLAN.md) assigns them to slices.
Section 9 records the rulings and remaining work. The
[status](docs/STATUS.md) records what actually runs.

## 1. Purpose

A program describes a checked computation over GitHub links and finite
data. In the first example a reviewer selects a record from a snapshot
of a repository's issues. The result is the exact byte sequence for
that address, followed by a stop symbol.

TinyCC builds the compiler. The compiler checks definitions, lowers an
entry to an abstract machine and constructs transformer weights. The
target is a new GGUF with one or more added transformers. The compiler
must check that the weights implement the machine for every allowed
input. The current JSON kit cannot do this.

The design determines the core domain types and operations. The kit's
inventory types are examples. They confer no extra language features.

## 2. Programs and refusal

Text is input. Definitions have one surface form.

```text
def NAME : TYPE := TERM
```

Resolve each name to a checked definition before use. Check the type
before the body. The kit accepts earlier definitions and a fixed domain.
It rejects `family` in guest text, `axiom`, `def rec`, self references,
forward references, duplicate names and names reserved by the core
or domain. Keep these restrictions until a checked replacement exists.
Refuse unknown names, ill-typed terms and unproved obligations. No
program writes its own target or asserts that a certificate is valid.

### Safety condition

For each accepted entry and every inhabitant of its declared input
type, evaluation must terminate with a value of the declared result
type. No permitted run may trap. Check all reachable operations, even
inside functions, projections, folds and results stored for later use.
An evaluator timeout, a successful sample or a successful process exit
cannot discharge this obligation.

The executable fragment has finite domains. Establish bounds
by construction, complete enumeration or a proof checked by the kernel.
The checker must refuse when it cannot finish the check or prove a
bound. It must give a diagnostic before a run or a target write.
Normalization inside the checker also needs checked arithmetic and
bounded resource use.

| Obligation | Refuse when |
|---|---|
| Arithmetic | A reachable intermediate can exceed its representation, or a divisor can be zero |
| Elimination | A possible input lacks a case, or a projection or index can be invalid |
| Iteration | There is no checked upper bound for the full computation, including nested work |
| Encoding | A length, offset, token or allocation size can exceed a checked limit |
| Output | The byte sequence and final stop cannot both fit |
| Realization | The selected arithmetic or routing can change any required result |

For example, let M be the largest 64-bit unsigned integer. An exported
addition with both operands ranging from 0 through M is unsafe.
`M + 0` fits. `M + 1` does not. A proven precondition must hold for
every caller, including the entry boundary. Reject a call that relies
on an unchecked promise. Prove a branch unreachable before using that
fact to omit a check. Do not replace overflow with wraparound.

The guarantee concerns the checked program in its specified machine
and arithmetic model. It trusts the kernel and the certificate checker.
The host compiler, loader, deployed arithmetic implementation and
hardware must implement that model. Corrupt storage, external faults
and loss of host resources lie outside the guarantee. Check predictable
resource bounds before execution. Refuse malformed external inputs at
the boundary before constructing a typed input.

### S2 acceptance boundary

See the [decision procedure, argument and limits](docs/SAFETY.md).
Preflight the entire source for all commands. Require a checked output
size, complete normal forms and a finite plan for each callable kit
entry. The plan checks full input intervals and each intermediate.
Use one reduction budget per file. Keep the embedded helpers private.
An unknown bound is a refusal. The kit has no weight backend.
S6 checks the [machine bounds](docs/LOOKUP.md#bounds-and-refusals).
For S7 require the [integer bounds](docs/WEIGHTS.md#bounds) for
generation, reading and every reachable prediction. Check the
stored coefficients before release. For S8 apply the
[container bounds](docs/GGUF.md#bounds-and-release) as well.
Check the actual stored coefficients after conversion.

## 3. Type formers and kernel

The only program type formers are first-class finite observational
quotients of cell monads and their duals. A carrier from the kit may
serve as an encoding only after its construction and eliminations meet
this condition. Declaring an unrestricted list, function or product
as another primitive former would change the design.

[The kit matrix](formers/tcc-json.md) marks F1 through F15 as done
for the JSON kit. Its scope ends there.

| Kit facility | Obligation for petition-lang |
|---|---|
| F1 to F4, F9 to F11 | Derive the needed finite products, choices, lists and dependent operations from the permitted formers |
| F5 to F8 | Check the laws and bounds of each lifted operation |
| F12 and F13 | Give computational paths, dependent transport and congruence in the kernel |
| F14 and F15 | Check universes, indices, constructors and their substitutions without adding guest formers |

The kernel is univalent, Dedekind and cubical by requirement. It must
provide Glue, computational paths and local truncation. Specify
formation, introduction, elimination, computation and substitution.
Test face compatibility and filling. A path must compute to its stated
endpoints. Use `Path A x y` at one type and `PathP` over the exact
varying family when the index changes. Do not identify every proof
globally. Erase a proof only after checking that it cannot change the
observable result.

### Equality and execution dimensions

Keep separate contexts for Dedekind equality and twisted execution.
Use names, 0, 1, meet and join for `Path` and `PathP`. Use filling for
path inversion. The twisted computational interval uses independent
coordinates. For execution dimensions
x = (p,n) and y = (q,m), check the following operations.

```text
zero       = (0,1)
one        = (1,0)
rev x      = (n,p)
meet x y   = (meet p q, join n m)
join x y   = (join p q, meet n m)
```

Check the two endpoints, involution and the two De Morgan laws.
Substitute in each coordinate. Keep equality and execution
substitutions separate. Swapping execution coordinates does not add
a primitive complement to the equality interval. A bridge between
the contexts requires its own checked rules.

### S2 kernel profile

The [kernel rules](docs/KERNEL.md) specify contexts, formation,
introduction, elimination, substitution and computation. Use the
finite universe of labelled fibres and checked bijections. Check
the complete maps as well as the endpoints. Use one proof file
per context. Its judgments have no program elimination into the kit.
Use the [kernel examples](test/kernel/computation.lang) for evidence.
The kit's `Eq` is separate. Neither profile can declare an unchecked
program former. Section 4 gives the first finite program types.

## 4. Structures

For a given carrier C, specify a finite family of observations with
finite result types. Two cells are equivalent exactly when every
declared observation agrees, including each reverse observation.
Retain the index or supply the dependent transport before comparing
cells. The quotient must expose the class, its observations and a
checked way to define functions on classes.

A representative change must preserve each operation. For example,
`bind` must respect equivalent input cells and pointwise equivalent
continuations. Require unit and associativity laws. Derive `map` and
check identity and composition. State the dual with reversed arrows,
counit, coextension and the dual laws. Supply the corresponding
proofs for both directions of observation.

For the finite monoid action, check unit and composition.
Give the twist an involution. Check that it preserves the unit,
reverses product order and exchanges the two observations. Refuse an
action that separates equivalent representatives.

### S4 finite profile

Use a basic two-point fibre A. Keep its label. A presentation
`V : View A` has eight positions. Each of the two observation rows
has type positions to `El A`. Every pair must occur twice. For
example, take A to be `fiber 40 2` and use these rows.

| Position | 0 | 1 | 2 | 3 | 4 | 5 | 6 | 7 |
|---|---|---|---|---|---|---|---|---|
| Forward, `El A` | 0 | 0 | 0 | 0 | 1 | 1 | 1 | 1 |
| Reverse, `El A` | 0 | 0 | 1 | 1 | 0 | 0 | 1 | 1 |

Form `CellQ V` and `DualQ V` separately. In either type identify
positions exactly when **both** observations agree. Thus 0 and 1
agree. Only the reverse observation separates 0 and 2. Keep the
ordered pair as the value. There is no choice of a representative.
Require equal presentations, including their indices. To change the
fibre, transport both rows and the value along a checked universe
path. Use `PathP` over that varying type.

Take S to be the two directions. The cell monad is the reader
`T A = A^S`. The unit repeats its input. Bind selects direction s
of the continuation at the input's observation in s. Map binds
the unit after the supplied map. The dual is the product comonad
`D A = A x S`. Encode (a,s) by (a,a) for the forward direction and
by (a,the other point) for the reverse direction. The counit reads
a. Coextension applies the observer and keeps s. Reverse the arrows
in the unit and extension laws to get the counit and coextension
laws. The adjunction pairs `A -> T B` with `D A -> B`. Check that
it pairs the units and preserves composition. Check both sets of
laws. Limit the indices A, B and C to two-point fibres.
Each quotient has four values. There are 16 continuations and 16
dual observers per pair of indices.

Use a monoid of one to six elements with a checked involution.
Supply the whole product table and both actions. Check descent
before the action laws. Reversing a cell exchanges its observations.
Reversing a step exchanges the two actions and twists its element.
Check both coordinates. The [permutation example](test/finite/action.lang)
uses six elements and has two different products in opposite orders.

See [the finite rules](docs/CELLS.md) for the judgments, complete
enumerations, bounds and trust. The [guest example](examples/cells.lang)
computes on classes. The two quotient types are the program formers.
Tables and finite law comparisons are restricted kernel judgments.
There is no general function, product or list former in this profile.

The kit gives `pure`, `map` and `bind` on Option, Sum with a fixed
error type, and List. It gives `filter` on Option and List, and a
bounded list unfold. It folds Nat, lists and declared families.
A petition-lang implementation must justify the chosen carrier,
finite bound and quotient law for each operation it uses. No kit
operation is admitted merely because it runs.

### S5 bounded words

Use the [link rules](docs/LINKS.md). Start with the two points of
a binary fibre. A dual step keeps the value and one direction. A
reader step gives two values. In S5 use these steps only for the
fixed link widths. No larger carrier enters a binary S4 table.
Check both readings of each bit and the order of all fields.
Take a quotient by the two observations at each exact index.
Check descent before using a constructor, projection or parser.
The link products and alternatives have fixed layouts and checked
eliminations. Neither `On` nor `Together` supplies data.

### S6 bounded sequences and tables

Use the [finite presentations](docs/LOOKUP.md#finite-presentations)
at the checked indices. Repeat the binary construction for each
fixed field. A length selects the occupied slots of a sequence.
A tag selects the active arm of a byte or stop. Observe the table
headers in order and the occupied data in reverse order. Observe
an address by ordinal and token. Observe a position by the count
and the remaining length. The address fixes the record for the
state, output and trace. Check both readings at every address.

Keep the S5 product limits of eight leaves and 1,376 bytes. A table
can take 4,404 bytes. Keep it as a separate index. The fixed cuts
and both readings determine all occupied fields. Each elimination
must descend to the classes. These rules add no general kit former.

### S7 finite layer

Use [Rom t](docs/WEIGHTS.md#guest-judgments) at one exact S6 table.
Check the immutable tensor data and every address. Keep this large
value outside products. Its only result operation gives a trace at
the requested address of t. No external byte string, certificate
or proof comparison can enter the guest as a layer.

## 5. Core types and link normalization

A link is a checked value. A snapshot is a separate finite input with
a content identity and a matching collection index. A valid link alone
cannot establish that the repository exists, that a collection is
enabled or that the caller can read it.

| Type | Meaning | Checked representation |
|---|---|---|
| `Codebase` | A GitHub repository link | A normalized owner and repository under the fixed host |
| `Issues r` | Its issue collection | The issues tag indexed by r |
| `Discussions r` | Its discussion collection | The discussions tag indexed by r |
| `Pulls r` | Its pull request collection | The pulls tag indexed by r |

Use this conservative input grammar for the first profile. Each
length counts ASCII bytes.

- Start with the literal `https://github.com/`. Require exactly one
  slash between components.
- Accept 1 to 39 owner characters. Use ASCII letters or digits with
  optional single hyphens between them. This subset omits managed
  usernames that require an underscore.
- Accept 1 to 100 repository characters from ASCII letters, digits,
  period, underscore and hyphen. Refuse the whole segments `.` and
  `..` and a final `.git` in any ASCII case. Permit `.github`.
- End at the repository for `Codebase`. For collections require the
  exact suffix in section 6. Reject further path segments, a trailing
  slash, escapes, credentials, ports, query strings, fragments,
  whitespace and non-ASCII bytes.
- Convert ASCII uppercase letters in owner and repository to lowercase.
  Compare the resulting pair. Render it once with the fixed prefix
  and the suffix for its type. Never follow redirects or guess aliases.

The longest accepted codebase link has 159 bytes. The longest
collection link has 171 bytes, including `/discussions`. Check the
bound before allocating or decoding. The grammar selects a finite
subset. See GitHub's
[repository names](https://docs.github.com/en/repositories/creating-and-managing-repositories/creating-a-new-repository),
[owner and repository comparison](https://docs.github.com/en/rest/repos/repos#get-a-repository)
and [managed usernames](https://docs.github.com/en/enterprise-cloud%40latest/admin/managing-iam/iam-configuration-reference/username-considerations-for-external-authentication).
The strict prefix and suffix policy is a language choice.

In the kernel, `codebase "https://github.com/Acme/Shop"` introduces
a value only after validation. The [boundary parser](docs/LINKS.md)
can instead return a typed error. A byte literal has an explicit
length. Do not decode it or use a NUL terminator to find its end.
Keep the original bytes in the syntax record. Convert values by the
two normalized fields. An input can change the record without changing
the resulting value.

## 6. Core operations

| Operation | Type | Rendered suffix |
|---|---|---|
| `issuesOf` | `(r : Codebase) -> Issues r` | `/issues` |
| `discussionsOf` | `(r : Codebase) -> Discussions r` | `/discussions` |
| `pullsOf` | `(r : Codebase) -> Pulls r` | `/pulls` |

All three operations are total. The language never fetches a URL.
S5 covers codebases and collections. Defer individual issue,
discussion and pull request links. A parser at the boundary must return
a typed result or an explicit error. It must check the collection kind
and expected repository. For example, the issue collection of
`https://github.com/Acme/Shop` renders as
`https://github.com/acme/shop/issues`. The same suffix on
`https://github.com/acme/fork` cannot inhabit that type.

Check parse after render on every link. For the same r, combine the
three round trips in one outer `Path`. Both sides must retain the
collection indices. In the following law schema, `Parsed A` denotes
the checked boundary result for A, including its error alternative.
The right side contains three successes.

```text
Path (Prod (Parsed (Issues r))
           (Prod (Parsed (Discussions r)) (Parsed (Pulls r))))
     (pair (parseIssues r (render (issuesOf r)))
           (pair (parseDiscussions r (render (discussionsOf r)))
                 (parsePulls r (render (pullsOf r)))))
     (pair (ok (issuesOf r))
           (pair (ok (discussionsOf r)) (ok (pullsOf r))))
```

For `p : Path Codebase r s`, the index varies along p. Use a separate
dependent law over the three exact families.

```text
PathP (fun i => Prod (Issues (p i))
                     (Prod (Discussions (p i)) (Pulls (p i))))
      (pair (issuesOf r) (pair (discussionsOf r) (pullsOf r)))
      (pair (issuesOf s) (pair (discussionsOf s) (pullsOf s)))
```

The [guest laws](test/links/laws.lang) check both schemas. They use
the derived layouts from section 4. Comparing rendered text alone loses
the index. Test invalid grammar, wrong collection and wrong repository
separately.

Use `at p i` for the application written `p i` in the schema. A
restricted law context can bind an arbitrary r, an accepted spelling
of r, or two codebases with a path between them. The result must
be a Path or PathP. These contexts give no program function type.
Check the [structural argument](docs/LINKS.md) before reducing a
parser on an arbitrary rendering or spelling. Check the four round
trips, the canonical image of every accepted spelling and transport
of the exact product. A successful example cannot prove a schema.

## 7. Machine, target and proofs

### Bounded lookup

The initial machine uses SELECT, COUNT and EMIT. Fix a nonempty
table of N records for `Issues r` and a payload bound B. Each address
has a distinct input token. Bind the table order, token map and bytes
to the program. An empty record is valid. An unknown address or an
overlong record is a refusal. A zero byte is data. Stop has a separate
code outside the 256 byte values.

1. SELECT consumes exactly one address token. Set the position to 0.
   Reject a preamble or a second address token.
2. COUNT gives the current position for the selected record.
3. EMIT returns the byte at that position if it precedes the end.
   Feed that byte back and advance the position by one. At the end
   emit stop once and halt. Do not read a byte past the record.

A record of length L needs L byte emissions and one stop. Reserve
capacity for B + 1 predictions. Check the input and context budget
separately. A zero-length record stops on its first prediction.
When B is 63, the longest legal record stops on prediction 64.
A trace records the address, position, emitted symbol and halt state.
Check initialization, each transition and the unique final stop.
After halt, allow only canonical padding in a fixed-size proof trace.

The reference case has 32 addresses and at most 63 payload bytes each.
These are test sizes. The [reference table](docs/PLAN.md#7-gguf-target)
identifies the three inputs by SHA-256. Their experiments measure
recall on one CPU. They supply neither a general exactness proof nor
a demonstrated insertion into a pretrained model.

### S6 reference machine

Use the [finite rules and byte formats](docs/LOOKUP.md). Take a
separate local snapshot at a checked collection `c : Issues r`.
An `IssueTable c N B` has 1 to 32 ordered rows. Each has 0 to B
bytes, where B is 0 to 63. Use distinct address tokens 257 through
65535. A byte has its own value as its token. Stop is 256. Use
machine version 1 and decoding rules 1. Bind the canonical collection
bytes, sizes, token map and complete rows in one snapshot identity.
Keep the full index in each subsequent judgment.

Use one input slot, B+1 context slots and B+1 predictions. These
are separate bounds. Check every address against a direct reading
of the snapshot before accepting a table. From position zero check
each COUNT, EMIT, feedback byte, next position and halt. Require the
exact output and one final stop. A fixed trace has B+1 rows. Require
the specified padding after halt. No operation can resume a halt.
An address law checks the exact dependent result at every address.
Use `trace` to write a checked run. Use `check-trace` to check
an external trace at the same table and address.
No link supplies the table. No reference trace proves a model run,
a weight certificate or a cryptographic statement.

### Weight certificate and file

Start with one standalone Llama-style ROM layer. Use
`exact4mix.gguf` as the read-only [reference fixture](probe/CAPABILITY.md#selected-standalone-fixture).
Generate the new weights independently. Keep the reference file
unchanged. Defer insertion into a pretrained base until the standalone
case passes. The full target still permits several transformers.

Use a dedicated C reader built with TinyCC. For each invocation,
resolve the requested entry to exactly one declared route. Verify
the route, tensor identifiers and certificate before decoding.
Refuse a missing or ambiguous route. Do not assume that an existing
loader will run added tensors. The S1 header probe cannot route a run.

Certify fixed-point integer arithmetic first. For each quantity, state
the signedness, width, scale and admissible range. For each operation,
state the intermediate width, rescaling step, rounding direction and
tie rule. Prove each bound before narrowing. The mixed-precision
fixture supplies no fixed-point certificate.

Bind the checked program, table, machine version, token map, transformer
selection, weight bytes and arithmetic rules to one certificate. Specify
all intermediate widths, scales, rounding, activation approximations,
accumulation order, position convention and decoding rules before
accepting a format. Check intermediate bounds and the exact decoded
symbol for every reachable step of every address. Require a unique
winning token or a fully specified and proved tie rule.

Use a complete comparison with the reference evaluator or a checked
proof covering the same cases. Check the encoded weights after storage
conversion. Include zero bytes, empty and full records and the last
stop. Refuse a missing case, an unsupported operation or a changed
output. A successful run on a sample cannot certify the other inputs.

### S7 standalone profile

Use [profile 1](docs/WEIGHTS.md). The entry is a named, checked
`IssueTable` definition. Its resolved record key selects one route
to one 64-channel block. Bind its exact collection, ordered map,
snapshot, checking rules, tensor set and arithmetic. Use the
canonical PTW version 1 weights and separate PTC version 1
certificate. Both use the same input, context and prediction
limits as S6. Keep the single address token separate from stop
and from the 256 possible feedback bytes.

Use integer RMS normalization, causal hard attention, an absolute
position embedding and a gated feed-forward map. Use the signed
codes, rounding and range checks in the profile. Require a unique
winner among 257 logits. Check each encoded coefficient and every
reachable prediction. Construct the output and both trace padding
regions from these decisions. Compare with the S6 direct scan at
each address. Neither a digest nor a saved trace supplies a step.
This local check issues no claim about inference or security.

### S8 insertion

For insertion, open the selected base read-only. Use a new output file.
Preserve its metadata and every original tensor. Add tensors and
routing metadata under `petition.` with distinct identifiers for each
transformer. Reject name collisions, invalid offsets, overlap and
unsupported layouts. Bind each route to its entry, tensor set,
arithmetic profile and certificate. Validate the intended loader's
selection. Storing extra tensors alone cannot establish routing.

Reopen the new file before publishing it. Compare each original
tensor by name, shape, storage type, payload length and byte hash.
Check the added weights and route for each entry. Refuse a mismatch.
Never replace the input file. A standalone fixture can test the
writer but cannot discharge preservation or routing for a base model.

Use [insertion profile 1](docs/GGUF.md). Accept only its bounded
little-endian GGUF version 3 subset. Use one through four explicit
routes. Resolve a name to a distinct checked table slot on each
route. Require the exact key, slot, route number, base, PTW, PTC
and ordered tensor set. A route mismatch gives `G_ROUTE` at the
first file field that does not agree with the request
([request rules](docs/GGUF.md#scope-and-requests)).
Use dense signed I8 at scale 1. Set each
omitted coefficient to zero. Check each such zero on input.
Derive the layer from the stored bytes. Check all predictions and
the complete traces again. Require exact byte preservation of the
original metadata, tensor records and relative data section.
Publish only the reopened and checked file at a new name.

Use the [indexed block judgment](docs/GGUF.md#indexed-block)
for lossless storage in the guest. Its introduction and elimination
check the coefficient relation at an exact table and route.
Keep program resolution and file access in the host.

### Execution proof

Use a transparent hash-based STARK with FRI only. No lattice
assumption is permitted. First prove the abstract-machine run and
check the weight certificate at compile time. Bind the public
program and machine identifiers, input commitment, certificate
identity and claimed output to the statement. Check the start,
allowed transitions, output and stop. A trace proof establishes
execution of that machine. It does not prove an inference run.

Before claiming zero knowledge or post-quantum security, specify the
public and private data, leakage through lengths, masking, field,
hash, transcript, FRI parameters and total soundness error. Require
a proof for the stated adversary. A target in bits is a design goal.
The later proof must also cover the added layers' integer forward
pass, including the exact rules for SiLU, RMSNorm and softmax where
used. No proof implementation or security claim ships in S1.

### S1 choice for the 192-bit analysis

The user set a 192-bit post-quantum target and delegated the field
and hash choice. Study this pair first. These are research parameters.

- **Hash.** Use `KECCAK[832](N, 768)` in the notation of
  [FIPS 202, section 5.2](https://nvlpubs.nist.gov/nistpubs/FIPS/NIST.FIPS.202.pdf#page=28).
  Use the full 24-round permutation, a 768-bit rate, an 832-bit
  capacity and the specified `pad10*1` padding. Return one 96-byte
  block. N is a byte-aligned, length-delimited encoding that includes
  the protocol version and purpose. Separate leaves, internal nodes,
  transcript challenges and content commitments. This is a custom
  instance of the Keccak family. FIPS 202 gives it no named SHA-3
  or SHAKE designation.
- **Trace field.** Use the [STARK prime](https://docs.starknet.io/learn/protocol/cryptography)
  `p = 2^251 + 17 * 2^192 + 1`. The factorization
  `p - 1 = 2^192 * (2^59 + 17)` permits power-of-two evaluation
  domains for [FRI](https://drops.dagstuhl.de/entities/document/10.4230/LIPIcs.ICALP.2018.14).
  The exponent here counts factors of two. It gives no security level.
- **Challenge field.** Study `F_p[u]/(u^2 - 3)` for the algebraic
  challenges. Since p is 5 modulo 12, quadratic reciprocity makes 3
  a nonsquare. The extension has p squared elements. Specify canonical
  encodings and unbiased challenge sampling before use. Prove range
  constraints where a field value represents a machine integer.

The hash has room for a wide digest and capacity in one output block.
[Theorem 5.5 on sponge security](https://arxiv.org/pdf/2609.28469#page=30)
treats preimages and collisions under a random permutation assumption.
It cannot certify this concrete permutation or the whole proof system.
No lattice or discrete logarithm assumption enters this choice.

S9 must bound the combined error from the arithmetization, low-degree
test, commitments and transformation to a noninteractive proof against
quantum queries. Account for reuse across proofs and explicit resource
limits. Verify the masking and leakage model independently. Revise
the parameters if the proof falls short. Never lower the target to
make the estimate pass.

### S9 full openings

Use [PTS version 1](docs/STARK.md) for one S6 execution. Check
the entire S7 pair at the resolved program. Require a unique
match for the expected input commitment and exact output bytes.
Use 64 trace slots, including padding, and 128 evaluation points.
Check each row equation, degree and quotient. Check all nine
ordered commitments and the six FRI folds to a constant. The
proof is 28,168 bytes. Refuse noncanonical field encodings.

The [bounded argument](docs/STARK.md#exact-check-and-limits)
uses complete openings. Every challenge sequence must pass the
exact checks. The [public disclosure](docs/STARK.md#disclosure-and-reuse)
includes the token and trace. Keep the 192-bit target. No claim
about a private input, concrete quantum security or an integer
forward pass follows from this profile.

### S12 public integer forward pass

Use [PTF version 1](docs/FORWARD.md) for one execution of
profile 1. Check the same program, complete table, ordered map,
PTW, PTC, input commitment and claimed output. In the inserted
case check the whole GGUF request and both images. Bind the
selected ID and slot. A standalone pair gives no insertion claim.
Resolve all indices outside the proof. Never use the proof or
certificate to select a coefficient or prediction.

Require each [integer row](docs/FORWARD.md#opened-integer-rows).
Check both embeddings, all three RMS operations, projections,
causal hard attention, both residuals, the gate, hard SiLU, up
and down values, all 257 logits and the unique winning symbol.
Use the signed widths, masks, accumulation order and rounding
of the S7 profile. Use the checked zero lanes and repeated gate
rows to recover every omitted coordinate. Softmax is absent
in this profile. Other activations need separate rules.

Require the exact initial address and each feedback byte.
Check the position, context use, output and unique final stop.
Require zero words at every later PTF slot. Check all 635 trace
columns at 64 slots, the [equations](docs/FORWARD.md#equations),
degrees, quotient, nine commitments and all six FRI folds.
The proof has 1,399,240 bytes. Keep PTS1 separate. Both formats
disclose the input. PTF1 also opens the intermediate values.

### S13 zero-knowledge execution

Use [PTZ](docs/ZERO-KNOWLEDGE.md) for the private
selection of an S6 input. Check every public address through
stop using the S7 integer reader. Bind the whole target and, for
an insertion, the same GGUF files, request, route and slot as
PTF1. Keep the program, table and target public.
Supply an independent expected commitment to the selected token
and a fresh 64-byte private nonce. The prover alone receives the
opening. Never use the public PTS1 token digest for this relation.

The verifier supplies the mode and claim independently. Preserve
PTZ1 for a public length and exact result. PTZ2 has two modes.

- For committed output, bind the length and padded result to the
  program using a separate fresh 64-byte nonce. Prove both openings
  with the same selector. Release the private result opening only
  to an authorized recipient.
- For predicate-only output, prove that the selected result passes
  the exact public condition. Apply it to bytes, including empty
  results. Equal results must have equal eligibility.

Keep each mode's file size independent of the selected length.
Neither PTZ2 mode includes the result or its length in the clear.
An exact output or condition may identify a unique row.

Require exactly one eligible selector and bind its token to the
commitment inside the proof. Use the [masked STARK with FRI](docs/ZERO-KNOWLEDGE.md#protocol)
with 24 batches, a disjoint evaluation coset, fresh blindings
and 2,048 salted openings. Keep PTS1 and PTF1 unchanged. PTZ
has its own field, frame and [error analysis](docs/ZERO-KNOWLEDGE.md#ideal-soundness).
Distinguish the ideal oracle result from a security claim for
the noninteractive implementation.

### PTZ3 quantum model

Keep PTZ1 and PTZ2 as specified above. Choose [PTZ3](docs/POST-QUANTUM.md)
explicitly at both endpoints for the 192-bit experiment. Keep the
same private relation and three disclosures. Require 32 independent
lanes, 512 trees of 64 points, five distinct openings per tree,
112-byte salts and tree digests, two separately framed transcript
queries and a full degree check in addition to FRI. Bind all public
equation inputs before generating the first challenge. For
committed output require that different values have different
[fixed input bits](docs/POST-QUANTUM.md#honestly-created-commitments)
to the last permutation. Refuse an unexpected version without
retrying another profile.

In the [quantum random-oracle game](docs/POST-QUANTUM.md#game),
bound the probability of any false acceptance below `2^-192`
with at most `2^192` total queries across proofs. Include the
verification cost. Check the [numerical bound](test/zk3_budget.c)
and state the [file privacy model](docs/POST-QUANTUM.md#what-the-proof-files-reveal)
separately. These ideal-oracle results alone give no rating to a PTZ3 file.

### PTZ4 live soundness

Use [PTZ4](docs/LIVE.md) for the live 192-bit target. Preserve
the existing file formats. Keep the S13 private relation, public
checks and three disclosures. For PTZ4 use the verifier's original
offer, 80-byte secret seeds, 224-byte input and result IDs and
two successive Keccak-f[1600] calls per value. Bind tokens by row
and equal result strings by their first occurrence. Reject an
opening with inconsistent length, padding or table membership.

Require [the exact message order](docs/LIVE.md#message-order).
Check two independent passes of 16 lanes each. Retain all 32,768
point commitments before drawing equation weights. Receive all
blinded responses before drawing one opening per group of 32
and the FRI coins. Check the complete degree test and FRI on
each lane. Never accept a prerecorded exchange as a live proof.

Include value and vector binding in the [statistical soundness
bound](docs/LIVE.md#statistical-soundness). For at most `2^192`
offers and `2^192` attempts, require a total probability below
`2^-192` with uniform verifier randomness, even for quantum
provers. Use the actual fixed generator for this calculation.
State [honest verifier privacy](docs/LIVE.md#privacy) and the
conditions on the generator and host entropy separately.
Check the [upper bounds](test/zk4_budget.h) and the
[permutation implementation](test/keccak.c).

## 8. Host, store and updates

TinyCC is the host. [PIN](PIN) lists the tested tool versions. See the
[capability report](probe/CAPABILITY.md) for tests and limits.
The JSON build is a regression target for the kit. Only the checked
GGUF writer can produce deployable output for petition-lang.

Store typed, resolved, checked definitions and their dependency edges
in one portable file. Hash a versioned canonical encoding of the
type, body and resolved references. Keep display names, locations
and binder spelling out of identity. Compare stored content before
reusing a hash. Refuse a collision. Keep names in a separate index.
Rename one binding without rewriting callers. Its cost with respect
to caller count must be constant.

For a content update, perform these steps in one transaction.

1. Resolve the proposed edit. Compute the transitive set of affected
   callers, tests, contracts and proofs. Keep unchanged versions
   available to readers until commit.
2. Reuse valid typing for unchanged types. Recheck changed bodies.
   In dependent types, check the dependencies used in conversion.
   Equal spelling alone cannot justify reuse. Recompute hashes and
   resolved references that change.
3. Require all affected tests, specification contracts, proofs and
   safety checks to pass. Invalidate any certificate tied to old
   content. Reject a target that lacks a current certificate.
4. Commit the definitions, edges and bindings together. On failure,
   abort the entire update. Keep the prior state observable. Report
   a stable code, definition, source span, dependency path and fix
   hint. Support lookup by name, hash and caller.

A contract specifies a definition. It has no blockchain role.
Use SQLite for the first store. Move a closed, consistent database.
Never copy a live store while ignoring its journals.
The S1 experiment checks one rollback and a read-only reopen.

### Storage profile

Use [record version 2 and checking rules 6](docs/STORE.md#identity-version-2).
S3 and S4 used record version 1 with rules 1 and 2 respectively.
S5 and S6 used record version 2 with rules 3 and 4.
S7 used record version 2 with rules 5. S8 uses schema 2.
Reject earlier records and rules. Recheck source in a fresh file.
Use SHA-256 on the complete binary type and body record. Use local
indices for binders and content digests for globals. Keep a separate
slot reference for each occurrence. Two names with equal content can
have different dependents. Count type and body references as possible
conversion inputs. Pin the embedded domain and refuse a rule mismatch.

The [transaction rules](docs/STORE.md#relations-and-changes) apply to
both profiles. Resolve each profile in its own context. Check the
submitted scope even if the type key did not change. Reuse no body
in the affected closure. Replay the stored result with full bounds.
Release a standalone target only after replay and a complete
certificate check against its current resolved entry. Remove
links to superseded keys in the same transaction.

Include the original observation, product, twist and action rows in
the resolved records. Keep the indices of all classes and maps. Keep
the whole finite comparison, its domains, both endpoints and its proof.
Check an affected comparison in full. An edit to a reverse reading can
change a dependent law even if every forward reading stays the same.

For [link records](docs/STORE.md#link-records), keep the original
byte count and bytes, indices, parser request, proof parameters,
families and both endpoints. Rules 4 retain the S5 grammar, case map,
layouts, error order and structural checks. A normalized pair can
have several source spellings. They give equal codebases and can
give different keys. Keep the full dependency on a changed index.
Check every affected structural law again.

Rules 4 also fix the [snapshot and trace](docs/LOOKUP.md), the
decoding and transition rules, the finite address checks and their
bounds. Keep the canonical input, every index, the resolved operations
and all proof arguments. Recheck every affected address. An old
rule number cannot supply a current judgment.

Rules 5 retain these checks and fix the S7 operations, work charges,
integer profile, encodings and certificate relation. Keep the
resolved layer, table and address arguments of each obligation.
Recheck all its cases when a dependency changes. A name change
does not change the program. A certificate for a different key
cannot justify a target even if the return bytes agree.

Rules 6 keep the standalone profile and fix insertion profile 1,
its kernel operations, conversion and release relation. Store the
resolved arguments of each block judgment and each proof. Bind
each stored route to a current slot and certificate. Revoke a
superseded route with its certificate. Require a full replay and
recheck before a release. Rebuild in a new file on version change.
The `load` change check has a whole-second limit; see
[GGUF.md](docs/GGUF.md).

## 9. Decisions and open items

### Fixed decisions

The four user rulings of 2026-12-17 stand.

1. Use the name `petition-lang`.
2. Use a STARK with FRI only.
3. Prove the machine trace first. Check the weight certificate at
   compile time. Prove the integer forward pass later.
4. The user approved one public seed and Sponsor on GitHub. That seed
   is complete. The approval ended with S0.

### S1 dialog

The user answered all [13 questions](docs/PLAN.md#12-questions-for-s1)
and confirmed all [eight readings](docs/PLAN.md#2-readings-for-s1)
in one dialog on 2026-12-18 UTC.

| Question | User ruling |
|---|---|
| Q1 | Start with the standalone `exact4mix.gguf` fixture. Defer insertion into a base. |
| Q2 | Start with one Llama-style ROM layer. |
| Q3 | Use a dedicated C reader built with TinyCC. |
| Q4 | Certify fixed-point integers with explicit rounding and bounds first. |
| Q5 | Separate Dedekind equality from twisted execution. |
| Q6 | Keep all fetching outside the language. |
| Q7 | Cover collections only. Defer individual items. |
| Q8 | Choose a non-lattice pair for post-quantum analysis. Section 7 records the delegated choice. |
| Q9 | Target 192 bits of post-quantum security. |
| Q10 | Defer the hosting choice. |
| Q11 | Use a payment provider per call. |
| Q12 | Probe SQLite, including rollback and reopening the closed file. |
| Q13 | Limit S6 to SELECT, COUNT and EMIT. |

The confirmed readings have the following effects.

1. Dedekind dimensions serve `Path` and `PathP`. Twisted dimensions
   serve execution.
2. Bounded GitHub links are checked values. Q6 and Q7 set their scope.
3. Lower to the bounded machine. Put additions under `petition.`.
   Check the hash of every original tensor during insertion.
4. Require totality and exact weights on every allowed input in each
   finite domain. Refuse when the compiler cannot establish either.
5. Check the weight certificate at compile time. Prove the trace first
   and integer inference later. Require a proof of quantum soundness.
6. Probe SQLite as the single-file store under TinyCC.
7. Contracts specify definitions. They have no blockchain role.
8. S0 had no endpoint, registry entry, price or payment.

### Remaining work

- O1. S2 refuses the S1 arithmetic traps and unbounded work in the
  [checked profiles](docs/SAFETY.md). Preserve this boundary in the
  store and every later backend. General soundness remains unproved.
- O2. The [finite kernel](docs/KERNEL.md) checks the cubical and
  coordinate rules. [S4](docs/CELLS.md) checks concrete quotients,
  duals and actions. [S5](docs/LINKS.md) derives fixed link layouts
  and checks the grammar and laws. [S6](docs/LOOKUP.md) derives
  the table, state and trace. Give every further carrier its
  own bounds, observations, descent checks and laws before use.
- O3. The gate checks a closed file with two builds on one host.
  Verify transfer between hosts. Keep power-loss tests separate.
- O4. The S6 machine has at most 32 rows and 63 payload bytes
  per row. [S7](docs/WEIGHTS.md) checks the stored standalone
  weights against every allowed trace under integer profile 1.
  [S8](docs/GGUF.md) adds bounded GGUF routing and preservation.
  The evidence covers independent local test bases. A complete
  directory, storage specification and read permission are still
  needed to check the selected real base.
- O5. PTS1 checks a public machine run. PTF1 checks a public
  integer forward pass for one profile 1 block. Keep the
  192-bit target for the broader analysis. PTZ masks the input
  and offers three result disclosures. PTZ3 has a
  [conditional bound](docs/POST-QUANTUM.md#quantum-soundness).
  [PTZ4](docs/LIVE.md) gives statistical soundness and value
  binding for live verification with independent uniform coins.
  Concrete privacy still depends on the specified generator
  assumption. Host randomness, privacy against a deviating
  verifier and concrete security for PTZ3 files remain open.
- O6. The [S11 fixture](docs/SERVICE.md) selects a test provider
  and a provisional price. Q10 defers hosting. The real provider,
  final price and live use counts remain open. Measure use before
  expanding the service.

## 10. Milestones

| Slice | Acceptance evidence |
|---|---|
| S0 | One public seed, the request and the passing JSON kit |
| S1 | Rulings, this specification, host and selected header probes |
| S2 | Kernel rules and unsafe programs refused before execution |
| S3 | Checked transactions, one portable file and reuse tests |
| S4 | Finite observational quotients, duals, twisted intervals and monoids |
| S5 | Indexed GitHub links, normalization and round trips |
| S6 | Abstract machine, reference evaluator and bounded trace |
| S7 | Weights and checked certificate for every allowed input |
| S8 | GGUF output, routing and byte preservation for one or more transformers |
| S9 | Machine STARK with FRI and TinyCC verifier |
| S10 | Agent tools, examples and a measured token comparison |
| S11 | Discovery, funding information, one priced endpoint and use counts |
| S12 | [Integer forward STARK with FRI](docs/FORWARD.md) and [public checks](docs/VALIDATION.md#s12-checks) |
| S13 | [Zero-knowledge execution](docs/ZERO-KNOWLEDGE.md) and [private selection checks](docs/VALIDATION.md#s13-checks) |

S1 completed on 2026-12-18 UTC. The [host probes](probe/CAPABILITY.md)
and [kit gate](docs/VALIDATION.md) passed. The selected standalone
header declares 12 tensors and 22 metadata pairs. S2 adds the finite
kernel and the shared refusal checks. See [status](docs/STATUS.md)
for their scope. S3 adds [checked storage and transactions](docs/STORE.md).

S10 gives each operation one canonical form. Supply `langc fmt`,
`langc check --json` with fix hints and counts for parsed and typed
definitions and discharged laws, and a TinyCC-built `langc mcp`.
Maintain AGENTS.md and a README task table. Give SKILL.md name and
description front matter and three to five graded examples. Compare
the same tasks in petition-lang, Python and Rust. Record the tokenizer,
inputs and token counts.

See the [canonical forms and counts](docs/TOOLS.md), the
[stdio contract](docs/MCP.md), the [graded examples](SKILL.md)
and the [measured inputs](docs/TOKENS.md).

S11 prepares the MCP registry entry, OpenAPI description, llms.txt,
funding manifest and one paid endpoint. Defer hosting selection.
Use a payment provider per call. Include the price in HTTP 402.
USD 0.01 to 0.20 per use is provisional. Measure requests and
completed paid uses before expanding the service.

The [discovery files](discovery/llms.txt) are local drafts.
[S11-local-v1](docs/VALIDATION.md#s11-local-v1) measures only
the test provider. CLI and MCP calls remain free.

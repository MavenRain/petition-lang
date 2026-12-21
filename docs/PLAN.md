# petition-lang plan

Only the [kit sample](../README.md#try-the-sample) runs at S0.
Sections 2 through 12 propose how to meet the requirements.

## 1. Requirements and fixed choices

- R1 USER. Refuse every program that could cause a run-time error.
- R2 USER. Use TinyCC as host compiler. Start with tcc-json.
- R3 USER. Compile to weights of one or several transformers added to a chosen GGUF. Use the three references in section 7.
- R4 USER. Provide GitHub codebase links and their issues, discussions and pulls collections as base types.
- R5 USER. The only type formers are first-class finite observational quotients of cell monads and their duals. The univalent Dedekind cubical kernel keeps Glue, computational paths and local truncation. Twisted intervals are the computational interval. Twisted finite monoids give bidirectional observation.
- R6 USER. Every execution must admit a zero-knowledge proof with post-quantum security and no lattice assumption.
- R7 USER. Store typed, resolved and checked definitions in one portable file. Hashes identify definitions. Names are metadata. Rename in constant time with respect to callers. Text is input.
- R8 USER. Make each update one checked transaction. Reuse typing for unchanged types. Require all affected tests, contracts and proofs to pass. Provide precise diagnostics and queries.
- R9 USER. Give each operation one canonical form. Supply langc fmt, langc check --json with fix hints and counts for parsed and typed definitions and laws discharged, SKILL.md with name and description front matter and 3 to 5 graded examples, TinyCC-built langc mcp, AGENTS.md, a README table and a measured token comparison with Python and Rust.
- R10 USER. Supply an MCP registry entry, OpenAPI description, llms.txt, funding manifest and one paid endpoint. Give the price in the 402 response. USD 0.01 to 0.20 per use is provisional. Measure use before larger work.

USER decisions on 2026-12-17 fix the name petition-lang and a hash-based
STARK with FRI only. Prove the machine trace first with a checked weight
certificate. Prove integer inference later. Publish one signed-off public
seed under MavenRain/petition-lang and enable Sponsor. Approval ends there.

## 2. Readings for S1

Confirm each reading and record any change in SPEC.md.

1. Use Dedekind dimensions for Path and PathP equality and separate twisted dimensions for directed execution. See section 4.
2. Use bounded links as checked values. Fetch outside the language. Defer single items.
3. Lower to the section 3 machine. Add tensors and metadata under the `petition.` prefix and check each original tensor by hash.
4. Require total programs over finite domains and exact weights on every input. Refuse if the compiler cannot establish this. See section 5.
5. Check the weight certificate at compile time. Prove the trace first. Defer the forward pass. Quantum soundness needs a proof.
6. Probe SQLite as the single-file store under TinyCC.
7. Contracts are specifications of definitions. They have no blockchain role.
8. S0 has no endpoint, registry entry, price or payment.

## 3. Base types and operations

Check the literal host github.com, bounded owner and repository names
under GitHub length and character rules, and a fixed collection suffix.
The bounds make the grammar finite. S1 must specify normalization.

| Total operation on r of type Codebase | Result | Suffix |
|---|---|---|
| issuesOf r | Issues r | /issues |
| discussionsOf r | Discussions r | /discussions |
| pullsOf r | Pulls r | /pulls |

Use these domain types in Path and their exact families in PathP.
Never reduce links to Text for a law. Check that parsing the rendered
issues link recovers issuesOf r. Reject a collection for a different r.

Pair r with a finite table of issue records for Issues r. Keep the
snapshot separate from the link. SELECT accepts one address token per
record. COUNT uses the step position. EMIT returns one byte or stop.
Feed each byte back until stop. Compare each address, including an empty
record, with the reference evaluator.

## 4. Type formers

Specify which finite observations identify two cells. Require operations
to respect that equivalence in both directions. Specify the dual and
the twisted monoid action before exposing the quotients in R5.

For equality use names, 0, 1, meet and join. Derive path inversion by
filling. For execution try independent coordinates with these rules.

```text
zero             = (0, 1)
one              = (1, 0)
rev (p,n)        = (n,p)
meet (p,n) (q,m) = (meet p q, join n m)
join (p,n) (q,m) = (join p q, meet n m)
```

Keep the substitution rules separate until S1 settles the reading.

## 5. Safety and trust boundary

The S1 kit could trap on Nat overflow. Require bounds on arithmetic, indices,
steps and output length. Check that the final stop fits. Reject any
possible trap. Check or prove exact results on every permitted input,
including integer operations and quantization. Refuse on uncertainty.

Trust the kernel and certificate checker. Bind the arithmetic model and
weight hash to the check. The deployed loader, inference implementation,
hardware, file damage and resource exhaustion lie outside this guarantee.

## 6. Database and transactions

Store canonical checked bodies and resolved dependency hashes. Keep a
separate name index so a rename updates one binding without visiting
callers. In one transaction compute the affected closure, reuse valid
typing and rerun affected checks. Roll back on any failure. Report the
definition, span and dependency path. Query by name, hash or caller.
Probe SQLite portability and rollback in S1.

## 7. GGUF target

| Reference | SHA-256 |
|---|---|
| weight-space-programming.pdf | 9aa5d5fadfac778b21be4f952f6ed428339bd89529fa59c1f49dfc1ddf6bb4f6 |
| gguf-weight-rom-demo.zip | b2a55f2984f2a3620c2d8ed0ec9858f0ace517dcc5567fe89df38aada22d8292 |
| weight-space-programming-kit.zip | db60066ea7b2d3b34ccefa93433f2a4b8836b87b0146f3a09970f35f988b7b26 |

No reuse license was supplied. Reimplement from the description in C.
Keep the files and their code outside this repository.

The standalone demo uses 32 addresses and at most 63 payload bytes per
record. FP32, FP16 and mixed Q4_0 recovered 32/32. Plain Q8_0 and Q4_0
each recovered 2/32. Mixed precision keeps the gate and down projection
in FP16. These measurements used greedy decoding, `--temp 0`, `-t 1`
on one tested CPU. A preamble changes the clock. Measurements alone
cannot establish exactness.

Page 5 proposes insertion into a pretrained model. Specify how the loader
routes to the new tensors. Reject name collisions. Write a new file.
Reopen it and compare names, shapes, types and byte hashes of all original
tensors. Check each added transformer against its certificate.

## 8. Execution proofs

Bind the program, machine, input commitment and output to a bounded
trace. Check the initial state, each transition and stop. Specify private
columns, masking, field, hash and a soundness budget before making any
security claim. S7 checks the link between machine and weights under
explicit rounding rules. S9 proves the machine run. The general
forward goal needs integer rules for SiLU, RMSNorm and softmax
where used. [S12](FORWARD.md) checks the actual profile 1 block.
It uses hard SiLU, integer RMS normalization and causal hard
attention. This block has no softmax. A softmax profile still
needs its own arithmetic, bounds, proof and version.

[S13](ZERO-KNOWLEDGE.md) adds a zero-knowledge profile for the
bounded execution. Recheck the public machine and integer results
at every address. Prove the selection and the opening of a fresh
input commitment using a masked STARK with FRI. Let the verifier
require an exact result, an independently blinded commitment to
that result or a condition on the result. Give the ideal oracle
bounds separately from the concrete 192-bit quantum goal.
The opt-in [PTZ3 profile](POST-QUANTUM.md) treats adaptive
quantum queries and repeated proofs in a random-oracle model.
Its [limits](POST-QUANTUM.md#limits) apply to all three modes.
[PTZ4](LIVE.md) uses fresh verifier coins and full point commitments
to reach statistical soundness and binding in a live exchange.
The separate [privacy bound](LIVE.md#privacy) assumes a
pseudorandom generator and an honest verifier.

## 9. Agent adoption, discovery and funding

Measure R9 on equivalent tasks. Report the tokenizer, inputs and counts
for each language. For R10 measure requests and completed paid uses
before expanding the service.

The [S11 fixture](SERVICE.md) quotes a provisional USD 0.05.
See the [local counts](VALIDATION.md#s11-local-v1) and the
[discovery drafts](../discovery/llms.txt). Keep hosting, a
real provider, final pricing and live measurement open.

## 10. Slices

| Slice | Planned result |
|---|---|
| S1 | Rulings, SPEC, TinyCC and SQLite probes, read-only GGUF header probe |
| S2 | Kernel and compile-time refusal of unsafe programs |
| S3 | Codebase database and checked transactions |
| S4 | Cell monads, duals, finite observational quotients, twisted intervals and twisted finite monoids |
| S5 | GitHub link types and laws |
| S6 | Abstract machine, reference evaluator and trace format |
| S7 | Weight compiler and exactness certificate |
| S8 | GGUF writer for one or several transformers, reader check and original tensor preservation |
| S9 | Machine trace STARK with FRI and TinyCC verifier |
| S10 | langc fmt, langc check --json, SKILL.md, langc mcp, README table and token comparison |
| S11 | Discovery, funding files, one paid endpoint and use measurement |
| S12 | [Integer forward-pass STARK with FRI](FORWARD.md) for profile 1 |
| S13 | [Zero-knowledge execution](ZERO-KNOWLEDGE.md) for a private address with public, committed or predicate-only output |

## 11. Risks

1. The references show only ROM lookup and a step counter. Compare, arithmetic, branch and writable memory each require research. Keep S6 within SELECT, COUNT and EMIT.
2. Insertion may preserve bytes yet fail to route inference. Test the chosen loader.
3. Quantization may change the winning token. Refuse uncertified formats.
4. Exhaustive checks may exceed practical limits. Require a proof or refuse.
5. Keep integer results scoped to profile 1. PTZ4 covers live
   quantum soundness. Concrete PTZ3 soundness, host randomness
   and the PTZ4 generator assumption remain open.

## 12. Questions for S1

Ask once. Confirm all eight readings in section 2 in the same dialog.

1. Start with a standalone GGUF fixture or insert into a named base first? Supply the chosen file.
2. Use one Llama-style ROM layer, several independent ROMs or another specified architecture?
3. Load with a dedicated C reader, a modified llama.cpp or a specified runtime?
4. Certify fixed-point integers first, mixed Q4_0 with specified rounding or another exact format?
5. Use separate Dedekind equality and twisted execution dimensions or specify one shared interpretation?
6. Keep fetch external or add a separate import tool for pinned snapshots?
7. Keep collections only or add indexed issue, discussion and pull items?
8. Study Goldilocks with SHA-256, a larger field with SHA-384 or another field and hash pair?
9. Target 128 or 192 bits of post-quantum security for analysis?
10. Host the endpoint on a user server, a managed service or defer selection?
11. Use prepaid credits, a payment provider per call or defer the rail?
12. Probe SQLite first or specify another portable store?
13. Start with bounded ROM alone or schedule a separate research slice for more operations?

## 13. Sources

The [design request](../design/DESIGN.md) supplies R1 through R10.
Section 7 identifies the references. See PDF pages 2 to 4 for the
circuit and measurements, page 5 for linking and page 6 for test limits.
The pair proposal follows warrant-lang plan section 2 at e7ca2e3.
See the [kit guide](host/README.md) for the current compiler.

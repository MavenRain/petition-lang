# petition-lang domain design

> Paste the domain design below the line, verbatim. Do not edit it.

This file is the only source of the core types and the core operations of
petition-lang. `SPEC.md` sections 5 and 6 cite its sections. Do not add a core
type or a core operation that this file does not give.

When the design changes, paste the new version. Then record the change as an
open item in `SPEC.md` section 9.

---

I want to write a new programming language with the following characteristics:

The compiler refuses every program that could cause a run-time error.

TinyCC is the host compiler/language.

The compilation target will be the weights of one or several transformers that are added into a chosen target GGUF.  Use ~/Documents/gpt12/weight-space-programming.pdf, ~/Documents/gpt12/gguf-weight-rom-demo.zip, and ~/Documents/gpt12/weight-space-programming-kit.zip as references.

The language should allow for base types that encapsulate URL links to Github codebases, the collection of issues for those codebases (.../issues), the collection of discussions for those codebases (.../discussions), and the collection of PRs for those codebases (.../pulls).

The only type formers are first-class finite observational quotients of cell monads and their duals. The kernel is univalent, Dedekind and cubical. It keeps Glue, computational paths and local truncation. Twisted intervals are the computational interval. Twisted finite monoids give bidirectional observation.

Every execution is zero-knowledge provable with post-quantum security and no lattice assumption.

Typed, resolved and checked definitions are in one portable file. A hash identifies each definition. Names are metadata. A rename costs constant time with respect to callers. Text is input.

An update is one checked transaction. Typing is reused for unchanged types. All affected tests, contracts and proofs must pass. Diagnostics and queries are precise.

From the adoption brief: one canonical form per operation, langc fmt, langc check --json with fix hints and counts (parsed, typed, laws discharged), SKILL.md with name and description front matter and 3 to 5 graded examples, langc mcp built with TinyCC, AGENTS.md, the README table, and a measured token comparison with Python and Rust. Then discovery: an MCP registry entry, an OpenAPI description, llms.txt, a funding manifest, and one paid endpoint with the price in the 402 response. The proposed range of USD 0.01 to 0.20 per use is provisional. Measure use before larger work.

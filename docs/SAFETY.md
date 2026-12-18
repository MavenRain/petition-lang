# Refusal before execution

The [safety condition](../SPEC.md#safety-condition) applies to each
public entry on its full input domain. This page describes the S2
implementation. The [proof profile](KERNEL.md) and the inventory kit
share a file reader and a decision boundary. They have separate rules.
Neither can publish a model or machine certificate.

## One decision

1. Read the whole source within the cap. Resolve earlier declarations.
   Check each type before its body. Check family indices and universes.
   Refuse an unknown name, incomplete case, axiom or recursive definition.
2. In a proof file, check every judgment and prepare its report.
   In a kit file, normalize closed definitions with bounded arithmetic.
   Prepare the entire kit document in memory. Inspect non-entry terms
   and types under binders. Prepare a plan for every scalar entry.
3. Set `Machine.checked` and expose the document only after every
   check succeeds. An error excludes the whole file. A safe call in
   an unsafe file cannot override the decision.
4. `check` prints `ok`. `eval` checks the name, arity and input syntax.
   It reads a checked normal form or runs one scalar plan. `build`
   publishes the checked bytes. No command opens an output destination
   before acceptance. The C functions `eval_command` and `json_document`
   also require the decision.

For example, [entries.lang](../examples/entries.lang) declares unrestricted
addition, multiplication and a fold. The first refusal names `addPrice`
even if the user requests `discount`. Check [scale](../test/safety/scale.lang)
separately for the multiplication diagnostic. For successful calls use
[bounded.lang](../examples/bounded.lang) or [the boundary cases](../test/safety/controls.lang).
The original values and calls that could trap are negative controls.

## Public inputs and indices

A callable kit entry takes at most 16 Nat or Flag arguments and returns
Nat or Flag. Nat ranges from 0 through 18446744073709551615, called M
below. Flag ranges over 0 and 1. Require 1 to 20 ASCII decimal digits.
Check the current prefix against `(M - digit) / 10` before multiply and add.
Check every argument before executing any instruction.

Other guest definitions have only their closed normal form at the CLI.
A kit function on lists, a polymorphic function or an inventory
constructor cannot read arbitrary data from the command line. Internal
calls specialize at the supplied terms. Domain helpers are private.
The kit still has abstract types such as List and Pi. They are outside
the program formers of SPEC section 3.

The type checker requires the correct constructor, number of fields,
case types and family index. Substitution instantiates dependent payloads
at their witnesses. The evaluator checks the constructor and projection
index before reading the field. The kernel checks point membership and
transport against each exact fibre. No input supplies an unchecked
array offset. The kit has no guest division or arbitrary list indexing.

## Arithmetic and iteration

The [normalizer](../src/front/eval.c) refuses overflow immediately,
including inside conversion. There is no trap term. The kit evaluates
operation arguments before reduction. Both `flagIf` values must be
safe. A case body inside a closure runs only if the selected constructor
calls it. Unknown control that can change the result shape or iteration
cost requires a bound. The checker can conservatively refuse it.

The [planner](../src/front/plan.c) uses an acyclic sequence of scalar
instructions. A symbol has a sort, a closed unsigned interval and an
earlier instruction that produces it. A constant has a singleton
interval. Each input covers its entire type. For `x in [a,b]` and
`y in [c,d]`, use the following rules. Write `sub(x,y)` for subtraction
with a floor of zero.

| Operation | Premise | Result interval |
|---|---|---|
| `natAdd x y` | `b <= M - d` | `[a+c,b+d]` |
| `natMul x y` | `d = 0` or `b <= M / d` | `[a*c,b*d]` |
| `natSub x y` | Both inputs Nat | `[sub(a,d),sub(b,c)]` |
| `natEq` and `natLe` | Both inputs Nat | Flag in `[0,1]` |
| `flagIf` | Flag condition and two checked scalar arms of the same sort | The interval from the smaller lower bound to the larger upper bound |

Apply the premise before arithmetic. For addition and multiplication,
monotonicity on unsigned naturals gives the two endpoints. Subtraction
increases in x and decreases in y. A selection returns one of the two
checked arms. By induction over the instructions, every register has
a value in its declared interval. Every operand comes from a parameter,
a literal or an earlier result in the same plan. Each instruction has a
slot before acceptance. Execution visits the sequence once. No guest
call, allocation, reduction or fuel check remains in that loop.

A constant Nat fold or unfold checks the limit before its first step.
A symbolic Nat fold must have a checked upper bound h. Construct all
prefixes through h and check every intermediate. Start with the initial
result. At prefix i select the new accumulator exactly when `i <= count`.
Induction on i gives the prefix at `min(i,count)`. This proves the
result at h and bounds nested work by the constructed instructions and
the normalization budget. An unknown unfold length is refused.

A list fold visits the known spine. A family fold visits the fields of
the selected constructor and recurses on structurally smaller fields.
Map, bind, filter and projections specialize with known shapes. The
checker refuses unsupported open iteration and an unresolved consumer
that can apply a stored closure. The [tests](../test/safety/expect.txt)
include functions inside pairs and equalities. Temporary inputs used to
check types and proofs never become executable instructions.

## Limits

| Checked resource | S2 limit | Failure |
|---|---:|---|
| Source or embedded domain | 1 MiB each | `IO_SIZE` |
| Declarations per source | 4,096 | `DECL_LIMIT` |
| Parser nesting | 1,000 | `PARSE_DEPTH` |
| Application operands in the kit | 64 | `TYPE_ARITY` |
| Kit elaboration and normalization depth | 512 each | `CHECK_DEPTH` or `EVAL_DEPTH` |
| Kit reduction budget per file | 500,000 charged steps | `EVAL_FUEL` |
| Nat fold or unfold maximum | 4,096 | `SAFETY_ITER` |
| Instructions per kit plan, including literals | 32,768 | `SAFETY_STEPS` |
| Type inspection depth | 256 | `SAFETY_BOUND` |
| Printer depth | 200 | `EVAL_PRINT` or `JSON_TYPE` |
| Kit non-entry display buffer | 2,048 bytes | `EVAL_PRINT` |
| Kit type buffer | 4,096 bytes | `JSON_TYPE` |
| JSON value depth | 256 | `JSON_DEPTH` |
| Report or JSON buffer | 262,144 bytes | `K_BOUND` or `JSON_SIZE` |
| CLI arena chunk payloads | 1 GiB total | `OOM` |

The reduction budget charges core evaluation, conversion, list traversal,
Nat steps and type inspection. It does not measure CPU time. Parser and
printer limits, the finite source, arena and output bounds also apply.
The printer reserves space for its diagnostic abbreviation and the
string terminator. A truncated normal form cannot pass. The output
budget includes the final newline and the buffer terminator. Scalar
display needs at most 20 digits and a newline. In S6 a machine payload
will need a distinct final stop symbol. No S2 document certifies that
machine or discharges its stop bound.

The JSON writer emits exact decimal integers. A consumer must preserve
unsigned 64-bit numbers. Conversion to a binary floating-point number
can lose precision. The regression test compares the original bytes.
A parser success alone cannot establish integer equality.

## Diagnostics and limits of the argument

An unsafe source returns exit 1 with empty stdout. The diagnostic gives
a code, definition, line, column and cause where available. A domain
failure can include the guest call and the location in `domain/domain.lang`.
For example, `EVAL_OVERFLOW` identifies the operation and `SAFETY_BOUND`
means a required static bound is missing. An input or usage fault can
return exit 2. Check the actual streams and the prior destination bytes.

The [C tests](../test/s2.c) compare the decision across all commands.
The [interface tests](../test/contract.c) also check refusal before
publication and exercise accepted plans after normalization fuel is
exhausted. These are tests and a construction argument. They do not
prove the C implementation sound.

Trust the syntax and type checker, normalizer, planner, instruction
interpreter, encoding, arena and publication code. The platform must
implement the specified integer operations and supply the checked
resources. External faults include failed writes and loss of resources.
There is no recovery guarantee for an I/O failure during an accepted
write. A source refusal occurs before any such write. No weight
realization is admitted. Later targets must check their own arithmetic,
routing, encoding, totality and exactness on every allowed input.

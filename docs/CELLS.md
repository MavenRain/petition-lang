# Finite cells and their laws

Use these rules with the [cubical kernel](KERNEL.md). Each command checks
the whole file before it can print a result. Try the [example](../examples/cells.lang).

```sh
build/langc check examples/cells.lang
build/langc eval examples/cells.lang answer
build/langc eval examples/cells.lang returned
build/langc eval test/finite/action.lang outgoing
build/langc eval test/finite/action.lang incoming
```

The first two values are `cell (fiber 41 2) 1 0` and
`cell (fiber 40 2) 0 1`. The last two have fibre 40. Their readings
are (0,1) and (1,0). Each pair gives the forward reading first.

## Presentation and equality

Write A, B and C for basic labelled two-point fibres in `U 0`.
Each retains its label and all transport maps. A local truncation
cannot serve as one of these fibres. In the following rules use
`V : View A`, `W : View B` and `X : View C`.

A raw cell at V is a position in the ordered set 0 through 7.
The two observations F and R each have this set as their domain and
`El A` as their result type. A row lists the point indices in order.
For example, take `A = fiber 40 2`.

| Position | F in `El A` | R in `El A` | Class key |
|---|---|---|---|
| 0, 1 | 0 | 0 | 0 |
| 2, 3 | 0 | 1 | 1 |
| 4, 5 | 1 | 0 | 2 |
| 6, 7 | 1 | 1 | 3 |

Form `View A` only at a binary fibre. Introduce a view by
`views A (row ...) (row ...)`. Require eight entries per row and
two occurrences of each pair. There are 8! / (2!)^4 = 2,520 orders.
For one view, i and j are equivalent precisely when
`F(i) = F(j)` and `R(i) = R(j)`. This is equality of the observation
pairs. It is reflexive, symmetric and transitive. In the example 0 and
1 agree. Positions 0 and 2 agree on F. Only R separates them.

Form the distinct types `CellQ V` and `DualQ V`. Store the class as
`2 F(i) + R(i)`. This internal key has no guest elimination to a
number. There is no operation from a class to a raw position.

| Introduction or elimination | Result | Computation |
|---|---|---|
| `classOf V i`, `dualOf V i` | `CellQ V`, `DualQ V` respectively | (F(i), R(i)) |
| `cellPair V x y`, `dualPair V x y` | Same two types respectively | (x,y) for x and y in `El A` |
| `frontOf q`, `rearOf q` | `El A` for either class q | First and second component respectively |
| `turnCell q` | The exact type of q | (y,x) at (x,y) |

Both pair constructors are total because all four pairs occur. Pairing
the two readings recovers q. Compare only at the same type. Conversion
checks the kind, all indices, then every row at every vertex. A view
index includes the fibre and the ordered table. A member index includes
the whole monoid. Comparing class keys alone across indices is invalid.

## Functions on classes

These are finite table judgments. They do not admit arbitrary function
types. Supply a single `(row ...)` after the two indices. Read arguments
from left to right. Each input has exactly one entry.

| Type and constructor | Raw row | Elimination and result |
|---|---|---|
| `Arrow A B`, `arrowOf A B` | 2 points of B | `atArrow h x : El B` for `x : El A` |
| `Step A W`, `steps A W` | 2 positions of W | `useStep f x : CellQ W` for `x : El A` |
| `Probe V B`, `probeOf V B` | 8 points of B | `readWith g q : El B` for either class at V |
| `Lift V W`, `descend V W` | 8 positions of W | `applyLift h q` has the same class kind at W |

Check every literal against the given result carrier. Replace each
position of W by its two readings. For a probe or lift compare the
results for all positions with the same input class. A probe needs
equal points. A lift needs equal output classes. Refuse a difference
with `K_DESCENT` at the later entry. See the [probe](../test/finite/probe.lang)
and [lift](../test/finite/lift.lang) refusals. Keep exactly one result
per class. Application reads this table. It gives the specified result
for every input position. Coverage makes the factored table unique.

The row for a step uses point order in A. Equality of steps checks both
output classes pointwise. The other functions also compare all their
normalized entries. Equal tables give equal applications. Use the
exact table type to check a path between tables.

## Unit, bind and map

Let S have two directions, forward and reverse. Write q(s) for the
reading of q in s. The two readings of a class at V give a function
from S to A. Use the reader monad `T A = A^S`. For `x : El A`,
`q : CellQ V`, `f : Step A W`, `g : Step B X` and `h : Arrow A B`,
use these computations.

| Term | Type | Value |
|---|---|---|
| `cellUnit V x` | `CellQ V` | x in both directions |
| `unitStep V` | `Step A V` | x maps to `cellUnit V x` |
| `bindCell q f` | `CellQ W` | s maps to f(q(s))(s) |
| `thenStep f g` | `Step A X` | x maps to `bindCell (useStep f x) g` |
| `pureStep W h` | `Step A W` | x maps to `cellUnit W (atArrow h x)` |
| `mapCell q W h` | `CellQ W` | `bindCell q (pureStep W h)` |
| `afterArrow k h` for `k : Arrow B C` | `Arrow A C` | x maps to k(h(x)) |

Write eta for the unit and f* for binding a class with f. Then
`f* eta = f`, `eta* = id` and `g* f* = (g* f)*`. Composition here
acts from right to left. Read an equation at each s. The two sides
of associativity both give g(f(q(s))(s))(s). A different representative
of q leaves q(s) unchanged. A pointwise equivalent continuation leaves
both results of f at that point unchanged. This proves descent for
both arguments at once. The map formula gives h(q(s)). Check identity
and composition for every ordinary arrow. See the [guest laws](../test/finite/monad.lang).

## Reversed arrows and the dual

The product comonad has `D A = A x S`. Read a `DualQ V` pair (a,b)
as (a,s). The direction is forward when a = b. It is reverse otherwise.
Thus the pair encodes (a,s) by (a,a) or by (a,the other point).
This bijection uses the two-point bound. Both fibre permutations
preserve equality and inequality, so transport preserves s.

Reverse the arrows in the extension rules. From A to T A the unit
becomes a counit from D A to A. A continuation A to T B extends to
T A to T B. In the dual, an observer D A to B coextends to D A to D B.
This is the extension law in the opposite category, with A and B
exchanged. For `d : DualQ V`, `u : Probe V B`, `v : Probe W C` and
the arrows above, compute as follows.

| Term | Type | Value at (a,s) |
|---|---|---|
| `counit d` | `El A` | a |
| `baseProbe V` | `Probe V A` | a |
| `extendCell d W u` | `DualQ W` | (u(a,s),s) in the dual encoding |
| `thenProbe u v` | `Probe V C` | v(u(a,s),s) |
| `mapDual d W h` | `DualQ W` | (h(a),s) by coextension of h after the counit |

Write eps for the counit and u+ for coextension. Check
`eps u+ = u`, `eps+ = id` and `v+ u+ = (v u+)+`. Both sides of
the last equation give (v(u(a,s),s),s). Equivalent positions have
the same a and s. Equal observers give equal first components.
The stored direction determines the second reading on both sides.
Check both readings, including the two off-diagonal classes.

The adjunction also gives inverse tables. `asProbe V f : Probe V B`
reads f(a)(s). `asStep W u : Step A W` supplies the two values of
u(a,s) at each a. These tables pair `unitStep` with `baseProbe` and
`thenStep` with `thenProbe`. The [dual laws](../test/finite/dual.lang)
check both inverses, composition, congruence and the two map laws.
Both structures use the restriction to binary indices. The guest
cannot iterate T or D at an arbitrary type.
The [bounded link construction](LINKS.md#finite-construction)
uses this binary presentation one bit at a time. Its fixed layouts
do not change the permitted indices of `View`.

## Monoids and actions

Use a constant basic fibre `G : U 0` of size n from 1 through 6.
Form `Monoid G`. To introduce M, write
`monoidOf G e (rows ...) (row ...)`. Supply n rows of n products
and a row of n twist images. A product in row i and column j means
i times j, in that order. Check all indices including e. Require
both unit equations, associativity on all triples, star(e) = e,
star(star(i)) = i and star(i j) = star(j) star(i). Only then form
members of this M. In `Member M`, `member M i` introduces i,
`unitOf M` returns e, `times a b` reads the product and `twist a`
reads star. The result of each operation has type `Member M`.

The [six-element example](../test/finite/action.lang) acts on keys
0, 1 and 2. It fixes key 3. Use the identity, (01), (12), (02),
(012) and (021) in that order. Apply the column permutation first.

| i | 0 | 1 | 2 | 3 | 4 | 5 | star(i) |
|---|---|---|---|---|---|---|---|
| 0 | 0 | 1 | 2 | 3 | 4 | 5 | 0 |
| 1 | 1 | 0 | 4 | 5 | 2 | 3 | 3 |
| 2 | 2 | 5 | 0 | 4 | 3 | 1 | 2 |
| 3 | 3 | 4 | 5 | 0 | 1 | 2 | 1 |
| 4 | 4 | 3 | 1 | 2 | 5 | 0 | 4 |
| 5 | 5 | 2 | 3 | 1 | 0 | 4 | 5 |

Here J exchanges the readings. On keys it swaps 1 and 2. The left
action L_i is the permutation. The right action R_i is its inverse.
The twist is J composed with the inverse and then J. Multiplying
1 by 2 gives 4. Multiplying 2 by 1 gives 5. At key 0, L_4 gives
(0,1) and R_4 gives (1,0).

For `Action M V`, introduce H by `actionOf M V (rows ...) (rows ...)`.
Supply independent left and right tables, each with n rows of eight
output positions. Apply the lift check to every row. For every class q
and all i and j check both components of these equations.

```text
L_e(q) = q                         R_e(q) = q
L_(i j)(q) = L_i(L_j(q))          R_(i j)(q) = R_j(R_i(q))
J(L_i(q)) = R_star(i)(J(q))       J(R_i(q)) = L_star(i)(J(q))
```

For `m : Member M`, the terms `advance H m q` and `retreat H m q`
return L_m(q) and R_m(q) at the exact type of q. The same tables
act on the dual since both encodings have all four keys. The
[projection example](../test/finite/projection.lang) uses minimum
with unit 1. Its actions can lose information. The rules require
no group inverse.

## Paths, transport and substitution

Use the ordinary `Path`, `PathP`, `line`, `refl` and `at` rules
for a finite term. A varying type requires its exact family, including
the view or monoid. Check both endpoints and the full line. The
[examples](../test/finite/varying.lang) include a square of classes,
a varying step, probe, lift and an application in a fixed target.

Use `reindex p r s t` for a universe path p, equality dimensions
r and s, and a view or class t over `at p r`. Check the source.
Apply the bijection in p from r to s to both readings of each position.
This gives the view at `at p s`. For a class apply the same bijection
to its two readings and retain the class kind at the moved view.
No other presentation becomes equal by this operation.

At each vertex compare with transport from vertex zero. A view keeps
the raw positions fixed. A class transports both readings. For each
map h require `h_v(P x) = Q(h_0(x))` for every x, with the transport
P of its domain and Q of its target. This includes both tables of an
action for each member. Monoids and members must be constant.
Bijections compose through the common numbering, so these tests imply
the square between any two vertices. Substitution restricts the
indices and selects the immutable data of each indicated vertex.
Lift it under a path binder. The pointwise checks survive restriction.

Execution uses the independent [coordinate rules](KERNEL.md#execution-judgment).
No execution coordinate is a substitution for a path variable.

## Complete finite comparisons

Use `Path (On A (On B R)) (fun a b => u) (fun c d => v) := refl`
as a declaration type and proof. Here A and B stand for the exact
input types below. The declaration abbreviates a family of closed
path checks. Bind the same input on each side. Substitute it for
the corresponding name only in that body. The inputs and result
types must be fixed before enumeration. For a varying family use
an ordinary `PathP` instead.

| Input | Number of choices |
|---|---:|
| `El G` for a nonempty basic fibre | 1 through 8 |
| `Member M` | n |
| `CellQ V` or `DualQ V` | 4 |
| `Arrow A B` | 4 |
| `Step A W` or `Probe V B` | 16 |
| `Lift V W` | 256 |

Enumerate all normalized tables. Use radix 2 for point results and
radix 4 for class results. The entry at index 0 changes first.
Across arguments the outermost binder changes first. Compute the
domain product with a checked division bound before comparing results.
There must be at most four inputs and 4,096 assignments. Reject an
empty, unknown or larger domain. No sampling or early success is valid.

A result is an exact `El` or finite judgment. To compare related
results at the same inputs, use `Together R S` and `together u v`
on each side. Nest this syntax as needed. A comparison with only
`Together` has one assignment. At every leaf check both terms at
the indicated type and require conversion. Stop at the first error.
`K_LAW` gives the zero-based assignment on disagreement. On success
the report gives the type structure and case count. The comparison
has no program elimination. Use an ordinary path for `at`. Neither
`On` nor `Together` forms a program type.

## Bounds and trust

The [file limits](SAFETY.md#limits) and [kernel limits](KERNEL.md#limits-and-result)
apply together. Check the source, the complete syntax, all declarations
and the report before release. A row requires a bounded literal at
each position. A missing entry, an open index or a result outside
its carrier is an error. A check can refuse a legal table if the
whole file exceeds a bound.

- Keep at most five equality dimensions and 32 vertices. Under a
  path, count its coordinate too. Substitution restricts one index
  per new vertex. Compare all transported entries. There are at most
  four execution inputs and 256 assignments per observation.
- Limit kernel depth to 96 and each application to 12 operands.
  At each vertex a view has 8 key bytes. A class or member has 1,
  an arrow or step 2, a probe or lift 4, a monoid at most 43 and
  an action at most 48. The raw action has at most 96 positions.
- Each new literal view checks the common four-class algebra. Check
  16 steps, 16 probes, 4 ordinary arrows and all 1,024 triples for
  associativity on each side. Check map composition on 64 triples
  for each map. For descent take all 16 ordered equivalent input
  pairs, all 64 raw continuations and all 4 equivalent replacements
  per continuation. This gives 4,096 bind comparisons. Check 256
  coextensions. Different views only change the decoding of positions.
- For n elements check n cubed product triples. Check both action
  compositions on 4 n squared triples each. Check both exchanges
  on 4 n pairs each. Repeat action checks at each vertex.
- Use the same 1,000,000 units per kernel pass. Charge for syntax,
  allocations, global lookup, vertices, conversion, row entries,
  enumeration and law comparisons. The units bound loops with
  fixed inner costs. They are independent of elapsed time. Keep
  4,096 bytes per displayed normal form including its terminator
  and 262,144 bytes for the report buffer. A refusal publishes no
  partial result.

Trust the [kernel implementation](../src/kernel/), the shared reader,
scope and resource checks, the C host, and the code for tables,
conversion and output. For persistence also trust the [store](STORE.md)
and SQLite. A report omits the proof syntax. It cannot replace a
checked record. The [validation](VALIDATION.md) gives independent
finite tests and measured costs. These checks establish no general
soundness theorem or security result.

# Finite kernel judgments

These are the cubical rules of [SPEC section 3](../SPEC.md#3-type-formers-and-kernel).
The [finite rules](CELLS.md) extend this profile in S4.
The [link rules](LINKS.md) give the bounded layouts and laws in S5.
The [lookup rules](LOOKUP.md) add the indexed table and trace in S6.
The [layer rules](WEIGHTS.md#guest-judgments) add `Rom t` in S7.
Use [computation.lang](../test/kernel/computation.lang) as a complete input.

```sh
build/langc check test/kernel/computation.lang
build/langc eval test/kernel/computation.lang image
build/langc build test/kernel/computation.lang
```

The result of `image` is `point (fiber 18 2) 1`. Its source is point 0
of fibre 17. The bijection swaps the two points. The label and size
are part of the type.

## Profile and trust

A file whose first declaration has head `U`, `El`, `Equiv`, `Path`,
`PathP`, `TwistLaw`, a finite type, a link type or a lookup type
uses this profile. For `Prod` inspect the first field. An initial
law parameter at `Codebase` or `Address t` also selects this
profile. The checker routes `On` and
`Together` here to check their use. Use one profile per file.
The inventory profile has its own [safety check](SAFETY.md) and `Eq`.
It supplies no evidence for the judgments below.

The kernel checks diagrams of finite sets and bijections. Use them
as indices and proof data. A guest can compute with the two finite
quotient types in [cells.lang](../examples/cells.lang). Their rules
require both observation tables and check each elimination. No term
can read a value in the inventory profile.

Trust the shared [reader and parser](../src/front/front.c), declaration
and scope checks, the [kernel](../src/kernel/), arena, diagnostics and
output code. The host C implementation must respect the checked sizes
and unsigned arithmetic. The finite interpretation below explains the
checks. It is not a machine-checked metatheorem for the C code. There is
no axiom rule, unchecked cast, assumed equivalence or guest escape to C.

## Contexts

Write `G | D | X | phi |- t : T` for a judgment. Here `G` is the ordered
list of checked names and local witnesses. `D` lists fresh equality
names. `X` lists execution names. The face `phi` restricts the equality
cube. Start with empty lists and the full face.

- Check each declaration type first. Check its body next. Extend `G`
  only on success. A definition can use earlier definitions. Reject
  duplicate and reserved names, axioms, recursion, forward references
  and guest families. A name bound by a term ends with its body.
- An equality binder extends `D`. A truncation eliminator extends `G`
  by one witness at its source type. Neither extends `X`. Weakening
  repeats a checked cell along each fresh dimension.
- A judgment on a face uses restriction. In this fragment each partial
  term must have a total presentation on its cube. Check the required
  type and agreement on the indicated face. A face cannot hide an
  unbound variable or an invalid operation. Refuse partial data for
  which this check does not suffice.
- The judgment for execution laws has its own binders. There is no
  substitution between `X` and `D`. A path cannot use `rev`.
- A [structural link law](LINKS.md#structural-checks) extends `G`
  only for a proof. Its annotation and proof have separate scopes.
  Check the exact path premise before using discreteness. Check
  both types and values under substitution. The result can be a
  proof obligation in the store. It has no application rule.
- An [address law](LOOKUP.md#guest-judgments) also extends `G` for
  a proof only. Require a checked table before binding an address.
  Enumerate the exact token map in row order. In each case form
  the path with the annotation binder. Check the body with the
  proof binder. Lift the address under the path coordinate to
  check the index of every result field. A position of the lookup
  machine is data at that address. It cannot extend `D` or `X`.

## Universes and terms

`U 0 : U 1`. There is no cumulativity. `U 1` is the top classifier.
Its only code here is `U 0`. There is no type for `U 1` in this profile.
Path formation stops below the top classifier. The following rules
use external judgments for elements, equivalences and paths.

| Premises | Judgment or check |
|---|---|
| `0 <= k <= 65535` and `0 <= n <= 8` | `fiber k n : U 0` |
| `A : U 0` | `El A` is the type of points in A |
| A is a basic code, `0 <= x < size(A)` | `point A x : El A` if the points form a section |
| `A, B : U 0` | `Equiv A B` is the type of bijections from A to B |
| A and B have size n | `iso A B y0 ...` gives exactly n images in B, each used once |
| `A : U 0` | `Trunc A : U 0`, with the local rules below |

A code in `d` dimensions gives one finite set `A[v]` at each of the
`2^d` vertices. It gives one bijection `F[v]` from a common numbering
to that set. A basic constant uses identity maps. All sizes in one
family agree. A map on n points fixes the unused positions in the
eight-slot representation. For transport put

```text
T_A(u,v) = F[v] after inverse(F[u])
T_A(u,u) = identity
T_A(v,w) after T_A(u,v) = T_A(u,w)
```

The last two rules follow by cancellation of the inverse bijections.
A section `x` has `x[v] : El A[v]` and
`x[v] = T_A(0,v)(x[0])`. A section of `Equiv A B` must satisfy

```text
T_B(0,v) after e[0] = e[v] after T_A(0,v)
```

Check every vertex. This suffices for every pair by the composition
rule. A permutation check also proves that the inverse is total.
A zero-size set admits its empty bijection. It has no point.

## Dimensions, faces and conversion

An equality dimension is `0`, `1`, a name in `D`, `meet r s` or
`join r s`. Evaluate the polynomial on all Boolean assignments to the
names. Meet takes bitwise intersection. Join takes union. This represents
the free bounded distributive lattice. To see completeness, distribute
a polynomial into joins of meets of variables. A meet is true on all
supersets of its variables. Remove terms absorbed by smaller meets.
The minimal true assignments recover exactly the remaining meets.

A substitution assigns one such polynomial in the new context to each
old name. At each new vertex, evaluate these polynomials to get its old
vertex. Pull back codes, frames, points and maps by this one function.
For a path binder lift the substitution and leave the fresh coordinate
unchanged. The identity leaves each vertex fixed. Successive lookups
apply the composite substitution. See [cube.c](../src/kernel/cube.c).

A face is `all`, `voidF`, `is0 r`, `is1 r`, `andF phi psi` or
`orF phi psi`. For the subcube spanned by vertices u and v, `is0 r`
holds when r is zero at their join. The test for `is1 r` uses one at
their meet. These tests use monotonicity. Intersect or unite the sets
of subcubes for `andF` or `orF`. In particular, `orF (is0 i) (is1 i)`
in one dimension contains both endpoints and omits the open edge.

Conversion checks the sort, all indices and the normalized data.
For codes, compare labels, sizes, local truncations and all maps out of
vertex zero. A common change of numbering has no effect. On a face,
compare each covered vertex and the transport for every covered
subcube. For points and equivalences compare the point indices or
permutations in their exact types. For paths compare the extended
cells, including their families. Distinct permutations can have the
same endpoint codes. The [negative law](../test/kernel/distinct.lang)
must fail.

## Paths and substitution

- If `A` is a supported type and `x,y : A`, form `Path A x y`.
  Use the weakening of A along the fresh name as its family.
- Check `PathP (fun i => A) x y` with `A` formed in `D,i`. Require
  `x : A[0/i]` and `y : A[1/i]`. A label change requires the exact
  family even if the two sizes agree.
- For either type, `line (fun i => t)` checks `t : A` on that cube.
  Require conversion of both endpoint restrictions to x and y.
  `refl` uses the weakened left endpoint and has the same obligations.
- If p has that path type, `at p r : A[r/i]`. Substitute r in the
  checked body. Thus `at (line (fun i => t)) r` computes to `t[r/i]`.
  At 0 and 1 it computes to the checked endpoints. Congruence follows
  by applying a checked operation to the varying term under `line`.
  See [the truncation and square laws](../test/kernel/substitution.lang).
- For `p : Path (U 0) A B`, `x : El (at p r)` gives
  `coe p r s x : El (at p s)`. Apply the map of the line between the
  vertices selected by r and s at each outer vertex. Check the result
  as a section. Equal coordinates give the identity.

## Filling

`fill (fun j => T) cap sides r` fills in j and takes the section at r.
Use `U 0` or `El A` for T. Check `cap : T[0/j]`. A system is `empty` or
`side phi (fun j => t) rest`. The face has only the outer dimensions.
Check the type of each tube, its restriction at zero against the cap
and its agreement with every other tube on their common face.

For a point, transport the cap along j. There is only one such section
in these discrete fibres. Compare the given bottom and top points and
the vertical maps. For `U 0` a tube prescribes the top code and vertical
bijection at each covered vertex. At other vertices use the cap code
and identity. The top frame is the vertical map after the cap frame.
This gives every horizontal edge by composition. Agreement of the cap
and vertical maps implies agreement of the entire restricted tube.
A conflict in any prescribed map is a refusal. Substitution selects
the same data at the selected vertices. See [system.c](../src/kernel/system.c).

For a path p from A to B in the universe, use a constant cap A. Put
p on the left side and the constant A on the right. Take the top.
This gives a path from B to A with inverse transport. The definition
`reverseP` in [the example](../test/kernel/computation.lang) uses only
this rule. No complement was added to the equality lattice.

## Glue and univalence

Check `Glue B patches : U 0` for `B : U 0`. Each
`patch phi A e rest` gives a code A and `e : Equiv A B` on phi.
End the list with `empty`. Check the source, target and transport of
each patch. On intersections require the same code and the same
bijection. A and B may differ away from a prescribed face.

Write G for the glued code. At a covered vertex take A and set
`g[v] = e[v]`. Else take B and set `g[v]` to identity. The frame of G
is `inverse(g[v]) after F_B[v]`. The square for e gives the prescribed
transport of A on the face. A full patch reduces to A. An empty system
reduces to B.

- For the explicit Glue presentation G and `b : El B`, `glue G b`
  uses `inverse(g[v])` at each vertex. Strict bijections determine
  a unique compatible point on each patch.
- For `x : El G`, `unglue G x : El B` uses `g[v]`. Each composite
  computes to the original point. Restriction gives the corresponding
  patch operation.
- For `e : Equiv A B`, `ua e : Path (U 0) A B` uses the line
  `Glue B (patch (is0 i) A e empty)`. Transport from 0 to 1 applies e.
  `pathEquiv p` extracts that transport from any universe path p.
  Thus `pathEquiv (ua e)` computes to e. Conversely `ua (pathEquiv p)`
  has the endpoints and all vertical maps of p. The horizontal maps
  are determined by the endpoints. Composition fixes the other maps,
  so conversion recovers p.

This is univalence for the stated finite universe. It makes no claim
about a universe of arbitrary higher types. The [C checks](../test/contract.c)
enumerate all permutations through size five. They also use an
eight-point permutation and compare the transported points with the
original tables.

## Local truncation and erasure

`Trunc A` has zero points if A is empty and one otherwise. Transport
is unique. From `x : El A` form `squash x : El (Trunc A)`. A raw
`point` cannot create the witness of a truncation. Check a path between
two squashes by conversion in this exact local type. Other types keep
their own paths.

For `q : El (Trunc A)`, check `recTrunc A B (fun x => b) q` only if B
has at most one point in each fibre. For `erase A B (fun x => b) q`,
permit a general finite target but require full independence from x.
Check that the type of q converts to `El (Trunc A)`. The short forms
`recTrunc B (fun x => b) q` and `erase B (fun x => b) q` specify a
constant source. They use the first code without its outer truncation
and identity maps. Supply A explicitly for a varying family. Truncation
alone cannot recover the original maps on the witnesses.

Enumerate the witnesses i at vertex 0. For each i extend the context
with the section `x[v] = T_A(0,v)(i)`. Bijections make this exhaustive
at every vertex. Check b as a section of `El B` in each such context.
Compare the entire results. If the enumeration or conversion fails,
refuse. Otherwise return the common value. On `squash x` this gives
the value at x. These rules cannot extract a representative from a
nontrivial squash. The [laws](../test/kernel/substitution.lang) use
a varying family with a swap. A path in the universe retains its
transport.

## Execution judgment

A `TwistLaw left right` uses `refl` only after exact comparison.
Each bound execution variable takes an independent pair `(p,n)`.
Use `origin = (0,1)`, `target = (1,0)` and `rev (p,n) = (n,p)`.
For `tmeet` take meet in the first coordinate and join in the second.
For `tjoin` interchange those operations. `tsub (fun x => t) u`
substitutes both coordinates of u for x. `observe` pairs related
observations in a single law. Compare all four assignments per
variable and both coordinates. This is the same polynomial test as
above applied to independent names. The [laws](../test/kernel/execution.lang)
check endpoints, involution, both De Morgan laws and substitution.
The [complement test](../test/kernel/complement.lang) must fail.
Substitution extends the environment on its own side of the law.
It can act on an entire pair of observations. The [finite tests](../test/finite/interval.lang)
include nested substitution and all 256 assignments to four inputs.
The [action rules](CELLS.md#monoids-and-actions) use a separate
involution on a table and a swap on classes. They add no equality
dimension operations.

## One layer at a fixed table

For a checked table t, `romOf t` constructs and checks the entire
integer block. Retain the occupied body and the trace of each
address. Equality converts the full table index and compares
both coefficient observations. `romTrace m a` requires `m : Rom t`
and `a : Address t`. Its result is `Trace a`. Use the S6 projections
for the exact output, terminal state and steps. The
[address law](../test/weights/laws.lang) compares the weight
calculation with a separate row scan.

The family along p is `fun i => Rom (at p i)`. Use `moveLookup`
along the table path. Preserve the discrete body and traces under
substitution. Check the source index even if the tokens at the
two tables agree. See the [dependent square](../test/weights/transport.lang).
The inspection label includes the profile and snapshot digest.
Only the external check can issue a [certificate](WEIGHTS.md)
for the resolved program. A layer cannot enter a derived product.

## Limits and result

Use up to five equality dimensions including bound path coordinates,
four execution variables per observation, eight local truncations per
fibre, 12 operands per form and syntax depth 96. A file has a budget
of 1,000,000 kernel work units. Each syntax visit, application read
and allocation costs at least one. Cells, conversion and face tables
also charge for their vertices or pairs. [Finite checks](CELLS.md#bounds-and-trust),
[link checks](LINKS.md#limits-and-trust) and [lookup checks](LOOKUP.md#bounds-and-refusals)
use the same budget.
The [source and arena limits](SAFETY.md)
apply. A missing bound is a refusal.

`eval` prints a precomputed closed normal form. A point includes
its exact code. A universe path shows its bijection. `build` emits
a `petition-kernel` version 1 judgment report. It lists each name,
type and normal form. The display limit is 4,096 bytes per normal
form including the terminator. The report is for inspection. It
cannot serve as a stored derivation, content hash input, executable,
or weight certificate. The [store](STORE.md) keeps the resolved
terms and dependencies separately.

The display uses normalized indices. For a link law it uses fixed
parameter names and displays the checked family at its normal index.
For example, under the premise `p : Path Codebase r s`, `at p i`
has the same normal index as r. The report keeps the `PathP` head.
Read the resolved term for the original family and coordinates.

For a table the display uses its snapshot label. An address adds
the row and token. A lookup value has its complete index in the
kernel even when the report abbreviates it. For an address law
the report uses the binder `addr`. It shows the result family and
number of checked cases. The stored type keeps both endpoints.
Use `trace` for the exact wire bytes. `eval` displays them in hex.

# Codebases and collections

Use these rules in the [kernel](KERNEL.md). Check [the grammar](../SPEC.md#5-core-types-and-link-normalization)
locally. There is no fetch. A link gives no evidence about existence,
access or service state. The [lookup profile](LOOKUP.md) requires
separate bounded data, a content identity and a matching issues
index. A link alone supplies none of the records. Item links, weights
and deployment stay outside these rules.

## Finite construction

Take the [binary presentation](CELLS.md#presentation-and-equality)
with class key `2 F + R`. Each key has two positions. A direction
is one of forward and reverse. Write B for a point and S for the two
directions. Identify their orders for the following private encoding.

1. Start with one bit. At width n the dual extends a word x by
   a direction s. Keep the first n-1 bits. Present the last bit b
   and s by the dual class (b,b xor s). The two observations recover
   b and s. Equal positions give equal words. This gives every word
   at width n+1 by induction. It uses the two-point dual only.
2. At width n a reader gives two n-bit words. Pair corresponding
   bits in the binary reader. Front and rear recover the two rows.
   Conversely, pairing these readings recovers every class. The
   layout can also use 2n consecutive bits from step 1. Reordering
   the bits gives the two inverse maps.
3. For the reader use x in both rows for the unit. Bind reads
   `f(x[s])[s]`. For the dual take the first n bits as counit.
   Coextension sends (x,s) to (u(x,s),s). Each continuation or
   observer here is a checked operation on words. It need not act
   independently on the bits of its argument. Read both sides at s.
   The two unit equations reduce to the same row. Both associations
   give `g(f(x[s])[s])[s]`. The two counit equations recover u
   and (x,s). Both associations give (v(u(x,s),s),s). Map applies
   the function at the selected row or at x and preserves s.
   Thus identity and composition hold. Evaluation at s in each
   direction gives the inverse step and probe correspondence.
   Only the input class and the indicated outputs occur in these
   equations. A change of position at any bit has no effect.

Use these steps for bounded words only. Do not add an iteration
rule at guest types. Eight bits give one byte. A bounded field uses
one length byte and the stated number of positions. Ignore padding.
Check the length before reading a position. The following layouts
give upper bounds. The implementation can share immutable fields
and omit padding.

For example, to add a byte, use the dual step eight times. Place
the new directions in order after the old word. The inverse uses
the prefix as the old word and recovers the eight directions.
Use the same argument for a fixed number of bytes. Thus a product
needs only consecutive ranges with known cuts. A bounded sequence
has a length and a fixed range. Its equivalence forgets unused
positions. A finite alternative has a tag and enough space for
the widest payload. Its equivalence forgets all inactive fields.
No claim about equality of the ignored bits is needed.

| Type | Bytes | Forward observation | Reverse observation |
|---|---:|---|---|
| `Owner`, `RepoName` | 40, 101 | Length | Occupied bytes in reverse order |
| `Codebase` | 141 | Normalized owner | Normalized repository |
| `Issues r`, `Discussions r`, `Pulls r` | 142 | Codebase r | Exact collection tag |
| `CollectionTag` | 1 | Low bit | High bit |
| `Spelling r` | 160 | Codebase r | Original codebase bytes in reverse order |
| `LinkBytes` | 172 | Length | Occupied bytes in reverse order |
| `Parsed A` | 1 plus width of A | Discriminant and forward reading on success | Error code or reverse reading on success |
| `Prod A B` | Sum of widths | Both forward readings in order | Both reverse readings in order |

For each row use the following total presentation of its quotient.
Decode a bounded word. For a codebase, check the two fields and fold
ASCII case. A collection needs the specified tag and index. A spelling
needs the indicated normalized value. For a parsing result the first
byte selects success or one error. On error forget the payload.
For a product split at the checked width and decode both fields.
Empty padding, duplicate positions and aliases give no extra data.
Map an invalid private encoding to a fixed inhabitant. Use the digit
0 for each name, the specified index and tag for a collection,
the first tag for a tag, the canonical spelling of r at `Spelling r`,
the rendered zero codebase for link bytes and the length error for
a result. Take these choices component by component for products.
This makes the observation maps total on the words. No guest term
can use this private default. A bad external spelling always gives
an error or a refusal.

Identify words exactly when both observations agree at the same type.
The two readings recover all occupied fields, including the tag or
the error arm. For `Spelling r` they keep case. For a codebase they
forget case. A field encoder uses its length and zero padding. Use
the declared order, tag and index. Decode after encode is identity
by the field bounds, the tag check and idempotence of folding.
Induction over products gives this result at every permitted layout.
Thus each value is a class. Every operation below uses only these
recovered fields. No operation chooses a raw position. The private
description gives finite observations even where a full table of
words cannot fit.

## Formation and computation

Form `Codebase` without an index. At `r : Codebase` form the three
collection types and `Spelling r`. Each collection at r has one
inhabitant. A spelling at r keeps a valid codebase input for r.
Form `Parsed A` only at these four link types. The error alternative
also keeps A. Form `Prod A B` only on these derived link data,
including their observations and results. Use at most eight leaves.
No kit value, proof, comparison, arbitrary list or function can be
a field. `Owner`, `RepoName`, `CollectionTag` and `LinkBytes` are
the closed observation types in the table.

| Term | Check and result |
|---|---|
| `codebase "input"` | Require the grammar. Return the normalized pair. |
| `ownerOf r`, `repoNameOf r` | Read the exact Owner or RepoName. |
| `issuesOf r`, `discussionsOf r`, `pullsOf r` | Return the tag at r. |
| `baseOf c`, `tagOf c` | Read the index or CollectionTag of c. |
| `spelling r "input"` | Require a codebase input for r. Keep its bytes. |
| `spell a x` | For a spelling at the base of x, append the exact suffix of x. |
| `canonical a x` | Fold only the two names in that spelling. Append the suffix. |
| `render x` | Write the fixed prefix, normalized names, separator and exact suffix. |
| `parseCodebase u` | Return `Parsed Codebase`. |
| `parseIssues r u`, `parseDiscussions r u`, `parsePulls r u` | Check kind and index. Return Parsed at the exact collection. |
| `ok x`, `err A reason` | Introduce the success or error at that link type. |
| `orLink result fallback` | Require the same A in both arms. Return the success or the fallback. |
| `pair x y`, `first z`, `second z` | Pair the two checked values or select the indicated field. |

Here x in a spelling or rendering operation is a link. The suffix
of a codebase is empty. The other suffixes are `/issues`,
`/discussions` and `/pulls`. Use the parser on a quoted byte slice
or on `LinkBytes` from the operations above. A literal has no escape
processing. Quotes delimit the slice. A backslash is an input byte.
Check NUL and non-ASCII bytes by length. Never read a slice as a
C string. The source cap is separate from the link cap.

Check the overall byte bound first. Use 159 for a codebase and 171
for a collection. Check the prefix, both components, the suffix,
the requested kind and the requested normalized base. The only
errors are `tooLong`, `badPrefix`, `badOwner`, `badRepo`, `badSuffix`,
`wrongKind` and `wrongRepo`. A valid suffix of another collection
gives `wrongKind`. A fork with the requested suffix gives `wrongRepo`.
An error is a checked value. A bad literal used to assert membership,
an invalid operation or a failed equality rejects the program.

The parser tests the actual bytes. After acceptance, name folding
gives the two observations of the codebase. Equal observations give
equal canonical bytes and equal results at each requested kind.
The suffix selects the reverse collection observation. The index
test selects the forward one. An error depends only on the input
bytes and the exact request. In `orLink`, the discriminant selects
the same arm for equivalent results. Products use both readings
component by component. These checks prove descent for each operation.

## Equality, transport and substitution

Use the ordinary [Dedekind rules](KERNEL.md#paths-and-substitution).
Compare both readings at each exact type. All link data are discrete.
A section is constant in its occupied fields. A path of codebases
therefore identifies the complete normalized pair. Two distinct
repositories cannot be endpoints of such a path. The spelling type
retains more data. A path of spellings must also preserve the bytes.

For `p : Path Codebase r s`, take `at p i` as the changing index.
With equality coordinates u and v, `moveLink p u v x` checks the
index of x at u and gives the same tag at v. Apply this rule to each
leaf of a product of collections at the same source. Refuse a
different source, a missing path or an execution coordinate.
Transport along identity fixes both fields. Composition follows
because each step keeps the tag and reads its new index from p.
Substitution pulls back all indices, types and path bodies by the
vertex function. The immutable fields are unchanged. This commutes
with every operation above, including selection of the parse arm.
The ordinary line rule checks the family and both endpoints. Use
`at` to eliminate the resulting path.

## Structural checks

The following declaration prefixes introduce proof parameters only.
Use corresponding bare binders after `fun` in the proof.

```text
(r : Codebase) ->
(r : Codebase) -> (a : Spelling r) ->
(r s : Codebase) -> (p : Path Codebase r s) ->
```

Require an outer Path or PathP of link data after the prefix.
Check the declared binder types and scope. The first context has
one arbitrary normalized pair. In the second, keep an independent
case choice for each letter of that pair. In the third, first check
the annotation of p at the two bound names. Then use one arbitrary
pair for both. This is exhaustive. Discreteness forces equality of
the fields and the section of p at every vertex. Conversely each
pair has its constant path. A proof must check with these parameters.
It cannot become a function or supply an input to a program.

Use the following induction for symbolic reduction. Check the
finite premises on the host inside the kernel work budget.

1. Check the binary encoding and the two inverse readings. For
   bounded layouts prove the width formula by adding the next
   field only if there is enough space. Keep the discriminant at
   the front. Check the lengths and tags before each read.
2. Use a finite state for the owner and one for the repository.
   The owner remembers the initial state, an alphanumeric end,
   a hyphen or failure. The repository distinguishes the empty word,
   the two whole dot segments and the longest suffix that is a
   prefix of `.git`. Keep failure absorbing. Check all 256 bytes
   at each state against the character and suffix rules. Check
   the folded byte, idempotence, exclusion of slash, final states
   and the same transition on the folded byte. Count the preimages
   of each folded byte. An uppercase byte has none. A lowercase
   letter has two. Every other byte has one.
3. Initially both scans are empty. On each byte use step 2.
   Induction gives the same accepting state and the same normalized
   sequence for the original word and the folded word. Each accepted
   byte is fixed or a letter with exactly the two ASCII spellings.
   Thus the arbitrary spelling covers all accepted inputs for r.
4. For each of the 39 and 100 possible nonempty lengths and each
   of four tags, check the layout of the rendered frame, the cuts
   made by the parser and the bounds. No valid byte can add a cut.
   The two copied fields may therefore be arbitrary accepted words
   of those lengths. The prefix and suffix are fixed, outside the
   fold. Check the suffix map in both directions. These 15,600
   layouts and the transition induction cover the full grammar.
5. A symbolic rendering retains its base, tag and spelling choice.
   Parsing removes that choice only after the preceding checks.
   A normalized spelling has the same occupied bytes as rendering.
   Compare symbolic fields by their origin and exact type. Never
   identify a free parameter with a constant. Refuse an undecided
   branch. Check ordinary operations, products, lines and endpoints
   on these forms. Substitution of any permitted pair and spelling
   commutes with each reduction by steps 1 to 4.

The law checker need not enumerate strings. It cannot discharge a
claim by testing a list of accepted examples. The S4 comparisons
`On` and `Together` still have their original syntax and limits.

In [url.c](../src/kernel/url.c) let a and b be the two lengths.
`layout` gives an owner at offset 19 of size a, a separating slash
at 19+a, a repository at 20+a of size b and a suffix at 20+a+b.
`check_layout` checks these equations and the total for each tag.
Both writer loops visit exactly the indices of their own range.
The only byte operation inside a copy is `image`. Check both modes
of this operation on all bytes in step 2. The reader scans to
the first slash and the next slash or end. By slash exclusion
it must find the same cuts. It uses the same `ranges` function as
the writer. The two loops in the reader fold the occupied bytes.
Thus each position j goes to its declared offset plus j and returns
to j with its required case. As an extra check, label each of the
139 positions with a different pair of base-26 digits. Run both
rows through the concrete writer and reader for each layout.

The [proof context](../src/kernel/linklaw.c) and
[operations](../src/kernel/links.c) use these results. An arbitrary
frame carries the exact suffix and one of two origins, the canonical
pair or its original spelling. The case mode cannot change the index.
The same tag gives success at that index. Another valid collection
tag gives `wrongKind`. A missing collection suffix gives `badSuffix`.
Refuse a comparison between an arbitrary base and a fixed one when
the answer can vary. Applying the codebase parser to an arbitrary
collection frame can give either `tooLong` or `badSuffix`. Refuse
that reduction too. These refusals limit proof search. The parser
on a concrete input always decides.

## Limits and trust

Keep the [source, arena and report bounds](SAFETY.md#limits).
Use at most eight leaves, 1,376 logical bytes and three parameters.
Check every declaration within the file limit of 1,000,000 units.
Charge the table checks, length cases, syntax visits, construction,
comparison, substitution and display before publication. Keep at
most 32 vertices including path coordinates. Reject a missing bound.
The CLI reads closed normal forms. No unchecked call or parser runs
after acceptance.

At the first structural law of a pass reserve 128,656 work units.
Use 256 times 15 for the byte checks, preimage counts, four owner
states and nine repository states. Use 16 for all suffix pairs.
Use eight units per layout for the two rows of construction,
rendering, cut checks and parse checks. A row has at most 171
bytes. This bound includes both name fields and the longest suffix.
The work units measure bounded operations. They do not count CPU
instructions. The binary basis check runs once on first use. Each
product constructor adds checked widths. Substitution visits the
bounded type tree, including its indices, and shares immutable data.

Trust the shared front end, the C code for the finite reductions
and structural checks, the host arithmetic and the checks on work,
storage and publication. Persistence also trusts SQLite and the
[record checks](STORE.md). The derivation and tests concern this
finite profile. They give no general soundness or security theorem.

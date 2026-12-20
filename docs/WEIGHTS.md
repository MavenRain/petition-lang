# One standalone integer ROM block

Use [the S6 machine](LOOKUP.md) and [SPEC section 7](../SPEC.md#s7-standalone-profile).
A named, checked `IssueTable c N B` selects the program SELECT,
COUNT, EMIT over that table. The issues collection c carries its
repository. Keep PIT1/1/1, PTR version 1 and their bounds. No other
entry kind or operation has a route. The only route has number 1
and selects block 1 and its 13 tensors. Use this block alone.

This profile takes the pre-normalization, causal attention, two
residual additions, gated feed-forward map and output projection
of a Llama-style block. It defines its own integer operations. It
uses absolute positions, hard attention and hard SiLU. It has no
rotary operation, floating-point operation, learned bias, dropout,
temperature, sampling, further block or implicit token. It does
not assume the arithmetic or format of a GGUF loader. The
[S1 header observations](../probe/CAPABILITY.md#selected-standalone-fixture)
supply no coefficients or proof. Generate all weights from scratch.

## Input and identity

Use the checked [version 2 record](STORE.md#identity-version-2)
under rules 6. The program key is SHA-256 of the resolved entry
record. It includes the profile, type, body and keys of references.
Follow those references transitively. Compare the stored records
on reuse. A name is only a lookup key. Two equal entries have the
same content identity. A certificate link also needs the selected
slot. Validate the complete context, including all obligations,
before using an entry. Neither a printed normal form nor the PIT
label alone identifies the program.

Let P = B+1, D = 64 and H = NP. Address j has the distinct 16-bit
token u[j] and length L[j]. Check exactly one address token at
input. Only the N tokens from 257 to 65535 are in this domain.
Row order matters. Use positions 0 through B. At position p there
are p+1 context slots, first the address and then p feedback bytes.
There are P slots for context and a separate budget of P predictions.
Winner 256 is stop. Never insert it in the context. No preamble,
second address, unknown token or step after halt is valid.

## Coefficients

All tensors have rank two. Give the output row first, then the
input column. Embeddings use a token or position row instead.
A gain vector has one row. Matrix products visit columns in
ascending order. All indices start at zero except tensor IDs.
Each ID denotes exactly the tensor below in block 1. Use these
names under `petition.` for subsequent routing work.

Every stored scalar has format 1, signed two's complement, width
8 and zero fractional bits. Its real value is the integer times
1. Convert only after a range check. For x below 0 store 256+x.
Read a byte b as b below 128 and as b-256 otherwise, in a signed
32-bit integer. No clipping or lossy quantization is permitted.
Pack in row-major order, visiting only the specified mask. Every
omitted coefficient is exactly zero. A zero within the mask takes
one byte. Reject every other packing. Write s(v,i) for +1 if bit
i of v is set and -1 otherwise. Use the low bit first.

| Channels | Meaning |
|---|---|
| 0 to 31 | A, address |
| 32 to 37 | X, six position bits |
| 38 | C, common unit |
| 39 to 46 | F, eight feedback bits |
| 47 to 55 | Y, nine result bits |
| 56 to 63 | Zero |

For a hidden index h = jP+q, q is a position in 0 through B. For
the down matrix let v be the byte at q before L[j] and 256 at
L[j]. Only generation uses this value. The reader checks signs and
the zero tail. It must derive each occupied symbol by the complete
calculation below.

| ID and name | Shape | Stored positions and admissible values | Bytes |
|---|---|---|---:|
| 1 token | (256+N) x D | Row b below 256 has C = 1 and F[i] = s(b,i). Row 256+j has A[j] = 1 and C = 1. | 2304+2N |
| 2 position | P x D | Row p has X[i] = s(p,i). | 6P |
| 3 attn_norm | 1 x D | All gains 1. | 64 |
| 4 attn_q | D x D | Row 0 column C is 8. | 1 |
| 5 attn_k | D x D | Row 0, each A column is 1. | 32 |
| 6 attn_v | D x D | Each A diagonal is 1. | 32 |
| 7 attn_output | D x D | Each A diagonal is 1. | 32 |
| 8 ffn_norm | 1 x D | All gains 1. | 64 |
| 9 ffn_gate | H x D | Row h has X[i] = 3s(q,i) and C = -15. | 7H |
| 10 ffn_up | H x D | Row h column A[j] is 1. | H |
| 11 ffn_down | D x H | Row Y[i] column h is s(v,i) through L[j], zero after it. | 9H |
| 12 output_norm | 1 x D | All gains 1. | 64 |
| 13 output | 257 x D | Row z has column Y[i] = s(z,i). | 2313 |

## Integer calculation

Use signed 32-bit integers at scale 1 throughout, including products,
sums and logits. Form every product before adding it. Start each
sum at zero. Skip structural zero terms only. There is no other
rescale. Round a signed quotient by a positive divisor to nearest,
with ties to even. Divide the magnitude first. Increase the quotient
if twice the remainder exceeds the divisor or equals it at an odd
quotient. Then restore the sign. All divisions below use this rule
except the explicit ceiling in RMS.

For RMS with gains g and input x, sum the 64 squares. Require a
positive sum S. Use the least positive integer r with
`64*r*r >= S`. Return the rounded
quotient of x[i] times g[i] by r. There is no epsilon. The bounds
below give 1 through 3 for r.

1. At slot p add the selected token row and position row. Apply
   attn_norm. Compute Q, K and V with the three projections.
   Retain K and V for slots 0 through p only. For each such slot
   compute the dot product of the current Q and that K, divided
   by 8. Select the unique largest score. Hard attention assigns
   that one slot weight 1 and all other slots weight 0. There is
   no exponential or softmax. Project its V with attn_output and
   add to the original slot vector.
2. Apply ffn_norm. Compute both projections at **every** hidden
   unit. For gate a use the rounded quotient
   `a * min(6,max(0,a+3)) / 6`. Multiply by the up result at the
   same h. Project the whole vector with ffn_down. Add the second
   residual to the result of step 1.
3. Apply output_norm. Compute all 257 logits with output. Require
   one strictly largest value and the specified top two scores.
   Use its row number for the prediction. A tie at the top is a
   refusal. The runner-up need not be unique. On a byte extend
   the context by this winner and advance. On stop halt once.

## Bounds

First check the fixed profile and all codes. The bounds thus hold
even if the nine signs in an occupied column encode a wrong value.
Do not index a slot or narrow a result on the assumption that the
certificate is true.

- The two embedding masks are disjoint. Each coordinate is in
  [-1,1]. S is 8 for an address and 15 for a byte. Thus r is 1.
  Q has only lane 0, with value 8. K in that lane is the sum of
  32 address coordinates, of which at most one is 1. Other lanes
  are zero. Only the first slot has key 1. Dot products are 8
  and 0. Division is exact. The first slot wins even at p = 0.
  V and the output projection preserve its unit address vector.
  No selector can inject a second address.
- After addition A[j] is 2 at p = 0 and 1 later. Other address
  coordinates are zero. S is 11 or 16 respectively. The second
  norm also has r = 1. The six gate terms have magnitude 3.
  Every partial sum has magnitude at most 18 before adding -15.
  With d unequal bits the gate is 3-6d in [-33,3]. The clamp
  input lies in [-30,6]. The product is 18 or zero. Division
  is exact and hard SiLU gives 3 only for q = p. Six bits suffice
  because p and q are below 64.
- Each up value is 0, 1 or 2. Exactly one hidden product is
  nonzero. It is 6 at the initial slot and 3 later. Each down
  partial sum has magnitude at most 6. Y was zero before the
  addition. For a live position through L, S is 11+9*36 = 335
  or 16+9*9 = 97. The final r is 3 or 2. Both 6/3 and 3/2 round
  to 2, also in magnitude for negative signs. The spare zero
  columns could only give a zero Y and no unique winner.
- Logit terms are +2 or -2. Each partial sum has magnitude at
  most 18. A valid nine-bit code matches one row with score 18.
  Every other row differs in at least one sign and scores at
  most 14. Each byte has a byte neighbor one bit away. Stop
  differs from zero only at bit 8. Thus the runner-up is 14.
  A code outside 0 through 256 cannot score 18. Verify the
  maxima by enumeration. Neither the machine byte nor a claimed
  answer determines which logit to use.

Require eight-bit bytes, signed and unsigned int of at least
32 bits, and at least 32 bits for sizes. Use the exact-width
integer types for the profile. The largest squared-sum threshold
is 576. All signed intermediate
values, magnitudes and doubled remainders fit before any cast.
Check the winner range before conversion to a byte or 16-bit
symbol. Use unsigned arithmetic for sizes with at least 32 bits.
The last hidden index is at most 2047. The largest dense shape
has 131072 entries. The longest packed tensor has 18432 bytes.
The largest packed gate index is 14335 and the largest output
index is 2312. Use only the checked dimensions in products. Compare
each offset to the running cut and each length to the remaining
space before advancing. Require the exact end.

One pass has at most 32 address selections, 2048 slots, 66560
causal scores, 4194304 hidden units visited and 526336 logits.
Each slot needs three norms of width 64. Each hidden visit needs
seven gate terms, one up term and nine down terms. Each logit
uses nine terms. The writer needs one bounded sweep over the
coefficients. The reader checks the directory and an entire sweep
of codes before computing. A proof checks the full domain once.
Production and replay repeat the check as follows. A pass also
revalidates the PIT frame with the [S6 preparation](LOOKUP.md).
It makes one further direct scan and one PTR check per address.
It needs at most 1,024 token comparisons for the block and 496
pair comparisons for one map uniqueness check.

| Operation after checking the source | Complete passes |
|---|---:|
| Introduce one guest layer | 1 |
| Check two supplied files or read either store output | 1 |
| Certify two supplied files in the store, including readback | 2 |
| Compile a file or issue its certificate | 3 |
| Generate and certify in the store, including readback | 4 |

Generation computes the cases, verifies the new certificate,
then verifies the packed pair for publication. Reading a store
row adds a pass. The table excludes earlier guest obligations.
Each kernel pass charges at least 4,161 units per introduction.
There can be at most 240 such introductions in 1,000,000 units.

Use a 64-slot cache of 33 signed words per slot and a hidden
vector of at most 2,048 signed words. Never materialize a dense
matrix in the compiler or reader. The complete pair needs at
most 65,294 bytes. For generation the command can also reserve
one weight buffer and one certificate buffer in the arena. These
hold at most another 65,294 payload bytes. Readback needs at most
one more pair. Scratch arrays for coefficients, traces and
decisions have fixed capacities. The 1 GiB arena limit excludes
the C stack, allocator overhead, SQLite and host I/O buffers.
These checks do not expose a prediction service.

## Wire format

Use raw bytes with no alignment, terminator or extra data. Use
unsigned big-endian integers outside the packed coefficients.
All fields have one byte unless their width is given below.
Derive sizes from the checked table first. Never allocate from
an unverified field. Reject unsupported versions, count changes,
wrong arithmetic or an absent or ambiguous route.

| Offset | Required contents |
|---:|---|
| 0 | Four bytes `50 54 57 01` for weights (PTW) or `50 54 43 01` for the certificate (PTC) |
| 4 | Record 2, rules 6, machine 1, decoding 1 |
| 8 | Arithmetic profile 1, one route, route ID 1, one block |
| 12 | N, B, one input, P context slots |
| 16 | P predictions, 13 tensors, stop 256 (two bytes) |
| 20 | Resolved program key (32 bytes) |
| 52 | SHA-256 of the entire PIT frame (32 bytes) |
| 84 | H (two bytes), D (two bytes) |
| 88 | Total file size (four bytes) |
| 92 | PTW directory start or PTC case count (four bytes) |

For PTW put the N tokens in order at offset 96, two bytes each.
Require equality to every token in the checked table. At 96+2N
put 13 records of 20 bytes each in ID order. Offsets in each
record start at zero.

| Offset | Required contents |
|---:|---|
| 0 | ID, format 1, width 8, zero fractional bits |
| 4 | Rows (two bytes), columns (two bytes) |
| 8 | Absolute payload offset (four bytes) |
| 12 | Packed length (four bytes) |
| 16 | Mask ID equal to ID, row order 1, signed flag 1, block 1 |

The first payload begins at 356+2N. Concatenate the packed tensors
in ID order. Require all 13 distinct IDs exactly once. No gap,
overlap, alternate alias, padding or trailing bytes are legal.
The exact size is 5262+4N+6P+17H, from 5289 to 40590 bytes.

For PTC put the SHA-256 of the entire encoded PTW at offset 96.
At offset 128 concatenate 12-byte cases, first by address ordinal
and then by position through the unique stop. Use exactly
R = sum of (L[j]+1) cases. The size is 128+12R, from 140 to
24704 bytes. Each row has these fields in order.

| Offset | Required contents |
|---:|---|
| 0 | Ordinal j and position p |
| 2 | Address token (two bytes) |
| 4 | Current input (two bytes) |
| 6 | Winning symbol (two bytes) |
| 8 | Halt after prediction, winning score, second score, context used |

No PTW or PTC is itself a proof. Derive the route uniquely from
the requested entry and the fully checked headers. Check the
directory before decoding any coefficients. Validate every mask
and stored entry, including input codes that do not occur as
feedback. The sign check on ffn_down alone does not check any
output. For each occupied position compare the computed result
with the separately evaluated S6 row. Compare every case field
of an external PTC against the resulting observation. Check the
hash but never treat it as a substitute for this calculation.

## Total check and feedback

Start fresh at each declared token. Resolve its row by the stored
map. The first context is exactly that token. After p matching
byte winners, the context contains the token and exactly the first
p bytes by induction. Its size gives position p. All K and V
values come from the encoded projections at the slots of that
prefix. Compute the winner using only these slots and the stored
weights. At p less than L require the next reference byte. Feeding
back that winner establishes the next induction premise. At p = L
require 256 and halt. A mismatch, missing winner, early stop or
attempt to continue after B refuses the check. Every live step
either halts or decreases L-p. Thus there are L+1 predictions
and L feedback steps. Empty rows stop immediately. At B = 63 a
full row stops at slot 63 on prediction 64.

Construct PTR rows from the winners, actual inputs, positions and
halts. Derive the length and payload from those rows. Require
zero output padding and ff row padding. Compare the entire result
with `lookup_reference`, which scans the PIT frame independently,
and run `lookup_check`. Do this for all N addresses. Never use a
supplied trace. This proves the finite comparison under the stated
integer rules, conditional on the implementation and checked input.

## Guest judgments

Use the [binary dual and reader](LINKS.md#finite-construction).
Start with a point b in the binary fibre. To extend a word by
one direction s, keep its prefix. Use the dual readings b and
b xor s of its last bit and s. These recover b and s. Conversely
each pair has a representative. The reader pairs two equal-width
words bit by bit. Its two projections recover the words. Apply
these constructions to fixed widths only. The kernel checks the
binary basis once before it uses the indexed judgments.

Seven extensions give a byte. Use five bits for a row index,
six for a position, nine for a byte or stop, 11 for a hidden
index and 16 for a token. Counts include the upper endpoint,
so a hidden count needs 12 bits. The external format uses the
specified whole bytes. Concatenate at fixed cuts. Pair two
ranges by padding the shorter one privately and reading only
its occupied bits. For each t, N and P fix H and all 13 masks.
The body has 2N map bytes, 260 directory bytes and the sum
of the packed tensor lengths. This gives at most 323,952 bits.
For R cases repeat the 12-byte construction at the lengths
fixed by the index. The 128-byte header and 2,048 cases give
at most 197,632 bits. The PTR
values use the [S6 construction](LOOKUP.md#finite-presentations).
No unbounded list, matrix or function former follows.

At a checked t form `Rom t`. Its program is the unique block above
for t. Observe forward the exact map, dimensions and rows of the
token, position, norm, attention, gate and up tensors. Observe in
reverse the output and down coefficients in reverse order. Include
the profile and t in both observations. The forward reading
includes the entire directory. The readings recover all the cuts
and coefficients. Equality requires both readings at convertible
indices. Compare all occupied body bytes after index conversion.
Reversing the same set of positions on both sides preserves
equality. This finite family has one canonical body at
each t. The signs through stop are forced by the nine logit bits
and the comparison with t. Every other code is fixed. In the
private word presentation send an invalid word to this canonical
body. The external reader always refuses invalid inputs. Encoding
and reading the canonical body are inverse by the fixed cuts
and signed conversion. Different representatives of any bit give
the same coefficients and thus the same products, scores and
feedback by induction. This proves descent.

Introduce `romOf t : Rom t` by generating the packed body and
checking it by the integer reader over all addresses. Retain the
checked observations. At `m : Rom t` and `a : Address t` eliminate
by `romTrace m a : Trace a`. Compute the PTR built from the weight
decisions for that address. Use the existing projections and
`stepAt` at a checked position of a. No guest file or literal
can supply the certificate, and this judgment cannot authorize
a target. The resolved program key belongs to the external
envelope. The guest compares normalized data. Distinct resolved
definitions can denote the same table and have different keys.

Keep `Rom` outside products. Apply ordinary Path rules. For a path
of tables p use `PathP (fun i => Rom (at p i))`. Check the source
of `moveLookup p u v m` at u. Use the same immutable observations
at v. Full table conversion preserves each byte and dimension,
so identity and composition hold. The address, position, octet,
stop, state, output and trace retain the S6 transport rules. Pull
back types and indices at each vertex, lifting under a path binder.
The selected coefficients and the integer calculations commute
with substitution because their discrete inputs agree. Keep
Dedekind and twisted coordinates separate. The address law checks
one outer Path per input with the exact related product. It cannot
supply data. Neither can `On` or `Together`.

Keep the [kernel caps](KERNEL.md#limits-and-result), including
depth 96, 12 operands, 32 vertices, 1000000 units, a 4096-byte
display and a 262144-byte report. Reserve 4096+64H+H*ceil(H/64)
units before each layer introduction. These units cover fixed
setup, coefficient blocks, address scans and up to H slots. Each
slot has fixed bounds for the scores, norms and logits, plus
groups of at most 64 hidden units. The maximum is 200704 units.
A trace projection costs its occupied size in addition to syntax,
type, construction and substitution. Compare indices in full.
Retain at most 40494 body bytes and 32 traces. Charge the body
length for comparison of distinct allocations. Share one
immutable observation under substitutions. Keep the
source, profile, node and 1 GiB arena limits. Use fixed temporary
storage for the two files, 64 attention slots and 32 traces. A
refused pass makes no judgment or output available.

## Commands and store

Run in the repository with fresh paths for W, C and DB.

```text
build/langc weights examples/lookup.lang snapshot -o W
build/langc certificate examples/lookup.lang snapshot W -o C
build/langc check-weights examples/lookup.lang snapshot W C
build/langc --db DB add examples/lookup.lang test emptyLaw contract lookupLaw snapshot
build/langc --db DB certify snapshot W C
build/langc --db DB target snapshot
build/langc --db DB certificate snapshot
```

Use stdout if a file command omits `-o OUT`. Use a fresh output
path. The writer uses exclusive creation, including when the path
aliases an input. The first command
produces PTW only after a full check with a generated PTC. The
second checks the supplied PTW before issuing a PTC. The third
checks the supplied pair independently and prints `ok`. Use the
same source and store resolution. A refusal leaves stdout empty
and opens no destination. Bound each read by the checked size
plus one byte to detect excess. Keep files separate. Use the
[store limits](STORE.md#bounds-and-trust) for record resolution,
including 63-byte names, 4,096 definitions per profile, 262,144
term nodes and a 16 MiB record. Refuse an unsupported source
before reading any artifact. A protocol error gives status 1.
File command usage and host I/O errors give status 2. A failed
host write can leave partial output, including on stdout.

Omit both files from `certify` to generate and check a pair in the
transaction. Store exactly PTW then PTC, at most 65294 bytes.
Read the row back and check the result before commit. Both store
outputs are raw bytes. Require the selected slot, current key,
complete source replay and a new check of both parts. Invalidate
the link on a changed key. A failed obligation or certificate
write rolls the edit back. An opaque token has no force.

Trust the parser, finite kernel, bounds, S6 scan, C reader and
integer operations, storage and hash implementation, SQLite,
compiler and host I/O. The evidence covers these bounded local
checks. It gives no authentication, general soundness, security,
model execution or deployment result. The [GGUF checks](GGUF.md)
and [machine proof](STARK.md) both recheck the target pair.
The [integer forward proof](FORWARD.md) opens the layer values
and checks their field equations for one input through stop.

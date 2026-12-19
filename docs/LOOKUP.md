# Bounded issue lookup

This is the local machine in [SPEC section 7](../SPEC.md#s6-reference-machine).
It has three operations. It has no network or service operation.
Use the [link checker](LINKS.md) for the index. Supply separate
local data. A link does not imply that a repository exists, that
issues are enabled or that anyone can read them.

## Input and identity

Check `r : Codebase` and `c : Issues r`. Require a concrete index.
Use N from 1 through 32 and B from 0 through 63, inclusive.
Interpret one quoted slice as the following canonical ASCII bytes.
No space, escape, terminator or newline is part of the input.

```text
PIT1/1/1|URL|NNBB(TTTTLLDATA){N}
```

The first 1 is the format. The next two are the machine version and
decoding rule number. URL is the exact normalized rendering of c,
including `/issues`. The two bars are literal. Parentheses and braces
specify repetition. Each field after the last bar uses lower case
hexadecimal, high digit first. NN and BB repeat N and B. Require
agreement with the type. In order, each row has a four-digit input
token, two digits for its length L and exactly L pairs of digits.
Require distinct tokens from 257 through 65535 and L at most B.
Every byte from 0 through 255 is data. Code 256 denotes stop.
There are no aliases, omitted rows, implicit tokens or extra bytes.

For example, these rows have tokens 257, 513 and 65535. The payloads
are empty, two bytes and four bytes. The third row attains B.

```text
PIT1/1/1|https://github.com/acme/shop/issues|030401010002010200ffffff04007f80ff
```

Snapshot identity is the complete slice. Its label is the 32 raw
bytes of SHA-256 of that slice. Use lower case hex to display the
label. The type and conversion check the index and full bytes.
A label cannot justify replacing one table by another. The store
also keys the resolved program, including its type and dependency
keys. The two keys serve different purposes.

Use the 9-byte prefix, at most 166 URL bytes, one bar, four size
digits and N rows of 6 to 6+2B bytes. The maximum is 4,404 bytes.
Before reading the header, check the type bounds, expected URL size
and total range. Match the exact prefix, index and header. For
each row check six available bytes, token, uniqueness, length and
remaining space before advancing. Check every digit and the final
offset. Only then decode payloads into bounded storage. The field
scan reads counts and tokens to check the layout. It cannot use a
count as an unchecked offset. Reject NUL, uppercase hex and a
noncanonical spelling of the index.

## State and operations

An address at t identifies the ordinal j and its token u. The row
is w of length L. Ordinals and positions start at zero. The live
state at p has consumed u and then the first p bytes of w. Its
current input is u if p is zero, otherwise w[p-1]. It has no
other free history. The halted state has p = L and the same last
input. Stop is never fed back.

1. SELECT requires exactly one token u. Search the checked map.
   Refuse a preamble, a second token or no match. Return the live
   state at 0. No other operation selects a row.
2. COUNT on a live state returns its exact position p.
3. EMIT uses COUNT. At p less than L emit w[p], feed that exact
   byte back and return the live state at p+1. At p = L emit stop
   and return the halted state. Refuse any other position. Neither
   COUNT nor EMIT accepts a halted state.

Require one input slot. Reserve B+1 predictions, including stop.
Independently reserve B+1 context slots for u and at most B feedback
bytes. In particular a final prediction needs the last byte in the
context but adds no input. Check the whole plan even for a short
row. Do not substitute one limit for another.

Initially the output prefix is empty. Suppose p bytes have been
emitted and are w[0..p). If p is less than L the only next byte is
w[p]. It extends the prefix once and decreases L-p by one. If p = L
there is no byte read. The sole possible prediction is stop. It
sets halt and has no successor. Induction gives exactly L bytes,
L feedback steps and a stop on prediction L+1. For L = 0 this is
prediction 1. For L = 63 it is prediction 64.

The reference evaluator reads the selected row from the canonical
input. It scans row lengths from the first row. It does not use
the machine's decoded payload, instruction loop or transition
function. For each i from 0 through L it constructs the expected
row from i, u, w[i-1] when i is positive, and w[i] when i is less
than L. It gives w as output. Compare the entire trace and check
its transitions at every address before accepting t. Reject a
missing case. A successful sample is insufficient.

## Trace format 1

Use the following bytes. A two-byte number is unsigned, big-endian.
All other numeric fields use one byte. The trace length is exactly
46+B+7(B+1), from 53 to 557 bytes. Use the checked B for all cuts.
No length supplied by a trace author can extend a range.

| Offset | Size | Required value |
|---:|---:|---|
| 0 | 4 | Hex 50 54 52 01 |
| 4 | 4 | Machine 1, decoding 1, N, B |
| 8 | 32 | Snapshot label |
| 40 | 2 | Address token u |
| 42 | 3 | Ordinal j, initial position 0, initial halt 0 |
| 45 | 1 | Output length L, excluding stop |
| 46 | B | L output bytes followed by zero bytes |
| 46+B | 7(B+1) | B+1 prediction rows, in order |

A prediction row has ordinal j, position, two bytes for the current
input, two for the emitted symbol and halt after the emission. At
row i through L require position i, the input specified above, the
exact next byte or stop, and halt exactly on stop. After that row
require seven ff bytes per slot. No valid ordinal is ff. These
slots are padding, never transitions. Check the expected token,
table, initial fields and byte count before the rows. Check each
input against SELECT or the previous emission. Match the payload
with both the emitted bytes and the selected record. Check the
length, unique final stop and both padding regions. A repeated,
missing, early or late stop is invalid. Never execute a claimed
instruction from a trace.

Use `build/langc trace FILE TABLE TOKEN [-o OUT]` for raw trace bytes.
Use `build/langc check-trace FILE TABLE TOKEN TRACE` to check a raw file.
Use one decimal token with no sign or leading zero. Both commands
require the whole source to pass first. Check the inputs before
opening an output. Use the trace with its checked table. A digest
in a file alone cannot authenticate the input or the execution.

## Finite presentations

Use the [word construction](LINKS.md#finite-construction). For
each successive bit use the two-point dual. The readings b and
b xor s determine both b and s. Pair the corresponding bits of
two words in the binary reader. Its two projections recover the
words. Conversely these operations encode each required bit and
word. Induction gives any fixed width below. Unit, bind, counit,
coextension and their equations still act on these recovered
fields. Check the S4 binary basis before use. No new argument
type is supplied to a binary view, probe, action or monoid.

Use fixed cuts to concatenate fields. A bounded sequence has its
length and a range of slots. Observe only occupied slots. An
alternative has a discriminant and space for the larger payload.
Observe only the active arm. A table uses N consecutive pairs of
token and bounded sequence. The length determines the next cut
in the external form. Internally one can instead reserve B slots
per row. Use the same cuts for both directions. The following
observations include the exact type on both sides. Reverse a
sequence by visiting occupied slots in descending order.

In detail, use eight dual extensions for each additional byte.
For a length and k slots take 8(k+1) bits. Recover the length
from the first byte. Recover exactly that many occupied bytes in
reverse from the other end of the occupied range. For a table,
repeat the token and sequence construction N times. For each
pair, the forward reading fixes the cuts used by the reverse
reading. For an alternative recover the discriminant before the
active field. Apply the construction recursively to that field.
In a product split at the width of its first type. Apply both
observations to each part. These are fixed compositions of the
S4 quotients. They do not require a new fibre of size 256 or a
function space of arbitrary tables.

| Type at its index | Maximum logical bytes | Forward | Reverse |
|---|---:|---|---|
| `IssueTable c N B` | 4,404 | Version fields, c, N, B, tokens and lengths in order | Rows in reverse order, each with reversed data |
| `Address t` | 3 | Row ordinal | Input token |
| `Position a` | 1 | p | L-p |
| `Octet a` | 1 | High four bits | Low four bits |
| `Stop a` | 1 | Terminal tag | Unique unit |
| `Symbol a` | 2 | Arm and forward field | Reverse field of that arm |
| `State a` | 4 | Position and halt | Current input and reversed consumed prefix determined by the index and position |
| `Output a` | 64 | Length and terminal arm | Payload in reverse |
| `Trace a` | 557 | Initialization and forward rows through halt | Output and reverse rows through halt |
| `Prod X Y` | Sum of widths | Both forward readings | Both reverse readings |

Identify presentations exactly when the indices and both readings
agree. These observations recover every occupied field. The
prescribed padding is unique on the wire. Other representatives
can differ in ignored bits in the private presentation only. To
make the observations total send invalid private words to a fixed
inhabitant. Use the given c, N and B, empty rows with tokens 257+j,
the first address, zero position, zero byte, stop, initial state,
L zero bytes with stop and the direct reference trace, as applicable.
For a product take both defaults. External inputs never take these
defaults. A failed check refuses the input.

Encode each valid value with its fields and zero unused private bits.
Decoding this encoding recovers it by induction on the field cuts,
since all lengths fit, token search is unique and the discriminant
has one active arm. For the trace use the state induction above
and the required wire padding. This gives every class. Equal table
readings yield the same token search, L and w at every ordinal.
Equal state readings select the same position and hence the same
EMIT arm, next input and halt. The induction gives equal runs.
The reference scan reads the same cuts and fields. It therefore
agrees on equivalent tables. The trace checks compare only those
observations. Field selection reads the same occupied position or
arm on equivalent inputs. Pairing and projection preserve both
readings component by component. This proves descent, including
the check for success of each partial introduction. No operation
can return a raw representative.

## Guest judgments

Form the types in the preceding table at c, `t : IssueTable c N B`
and `a : Address t`. N, B, token, byte and position literals are
checked at their sites. Require every argument at the exact index.
The type of a later value retains the complete address, hence the
table, its two bounds and the repository. The following equations
give the introductions and eliminations. An invalid premise is a
static refusal. These are checks and projections of finite values.
Only SELECT, COUNT and EMIT are machine instructions.

| Term | Type and computation |
|---|---|
| `tableOf c N B "slice"` | `IssueTable c N B` after the complete checks above |
| `address t u` | `Address t` at the unique matching token |
| `position a p` | `Position a` for 0 through L |
| `octet a n`, `stopAt a` | `Octet a` for 0 through 255, or `Stop a` |
| `dataSymbol b`, `stopSymbol z` | `Symbol a` from the corresponding byte or stop at a |
| `byteOf y`, `stopOf y` | Recover the occupied `Octet a` or `Stop a` from that arm of `Symbol a` |
| `SELECT a`, `halted a` | `State a` at the initial or terminal state |
| `COUNT s` | `Position a` of live s |
| `EMIT s` | `Prod (Symbol a) (State a)` with the predicted symbol and next state |
| `payload a "hex"` | `Output a` of exactly L bytes in lower case hex and a final stop |
| `outputAt o p` | `Symbol a` at that position of o, including stop at L |
| `runTrace a`, `recordTrace a` | `Trace a` by machine steps or the direct scan respectively |
| `readTrace a "hex"` | `Trace a` from exact lower case hex bytes after verification |
| `outputOf h`, `finalOf h` | `Output a` and `State a` from the checked trace h |
| `stepAt h p` | The same product as EMIT at the row for p in h |
| `pair x y`, `first z`, `second z` | Introduce a derived product or recover the indicated field |

For the dependent proof context use `(a : Address t) -> Path X l r`
and `fun b => proof`. Bind a in X, l and r. Bind b in the proof.
In row order check the path and proof at each of the N addresses.
X must be an observation at that address or a product of such
observations. No program function or elimination follows. The
ordinary outer Path can combine the output, terminal state and
trace. Keep `On` and `Together` as S4 comparisons only.

## Paths and transport

Use the [Dedekind rules](KERNEL.md#paths-and-substitution). Check
the exact family at every vertex. All these judgments are discrete.
For an index path p, `moveLookup p u v x` checks x at the index
`at p u` and returns its fields at `at p v`. Use a path of issue
collections for a table, of tables for an address and of addresses
for all remaining leaves. Move products field by field. Keep both
table bounds. The source must convert before any change of index.
Discreteness of the index implies identical occupied fields. This
holds first for the S5 codebase and collection. It then follows
for tables by full byte equality and for addresses by the map.
Thus each check on lengths, positions, feedback and halt is still
valid. Identity fixes each field. Composition preserves each field
twice and reads the last index. Substitution pulls back the exact
indices along the vertex function and shares the immutable data.
Lift under a path binder. Since positions, branches and cuts are
unchanged, each computation commutes with this substitution.
Use PathP for the changing family. Check both endpoints and use
`at` for elimination. Execution coordinates cannot replace u or v.
The rules for Glue, finite univalence, filling and local truncation
do not change.

## Bounds and refusals

Retain the [source and allocation limits](SAFETY.md#limits).
Keep depth 96, 12 operands, five equality dimensions and at most
32 vertices. The only larger field than the S5 product limit is
the table itself. It is a separate index. Do not put it in a
product. At most eight leaves and 1,376 bytes suffice for products.
For example, a trace, output and terminal state need at most 625
bytes. Indices use immutable references. The address proof context
has one binder and at most 32 cases. It has no nesting rule.

Use the 1,000,000-unit kernel budget. Charge before processing
bounded input, initializing a table, checking its rows, checking
addresses, comparing, substituting or displaying the values.
For S input bytes define Q = 4N + 40(B+1) + 512. Charge
4S + 512 + NQ for table validation. This is at most 120,528.
Charge Q for one trace introduction, at most 3,200. An imported
trace also pays twice its hex length, at most 2,228 more. Charge
4L+1 for an output literal and L+1 to copy an output from a
trace. A token search pays N. COUNT and EMIT each pay one step.
The address proof pays N plus the cost of forming and checking
each case. Repeated operations pay again. Charge for occupied
bytes in comparison and two units per byte of hex display. A
shared immutable value needs no byte comparison with itself.
Syntax, cells, substitution and allocation still incur their
kernel charges. Exhaustion stops the check. These units limit
work. They do not count processor instructions.

Each table requires at most 496 comparisons of token pairs, 2,016
decoded bytes, 32 address searches of at most 32 rows each and
2,048 prediction slots in each full pass. The direct reader can
scan at most 32 row headers per address. Its digit-pair reader
has at most 4+N+2L calls, each with 16 fixed digit tests per
character. One step needs only the previous byte for feedback.
The largest frame uses 69 SHA-256 blocks including padding.
No user arithmetic or unbounded loop
enters this profile. A failure in any declaration excludes the
whole source from execution and publication. The normal form and
report limits stay at 4,096 and 262,144 bytes. Keep external trace
I/O separate and bounded by 557 bytes plus one byte to test EOF.

Calculate the byte range from checked sizes before advancing a
cut. The largest row uses 6+2(63) = 132 input bytes. The last
trace row starts at most at offset 550 and ends at 556 inclusive.
Use p-1 only if p is positive. Increment only if p is less than
L. Thus the next position fits one byte. Four hex digits or two
binary bytes fit an unsigned 16-bit token. Accumulate at most
five decimal digits in the host unsigned type before the range
check. Check lengths before doubling or narrowing. All these
calculations fit the 32-bit unsigned range on the checked host.

Use fixed scratch arrays for 32 row cuts, a table and bounded
traces. The input cannot select an allocation size by a count
inside its frame. The guest arena receives a table or trace only
after validation. Sharing under substitution keeps the same
immutable payload and checks the new indices. A product always
uses the widths in the table above. Three traces exceed 1,376
logical bytes even for small B. Two fit. A path displaying two
traces at both ends can still exceed the normal form limit.

Use `K_TABLE` for the frame or counts, `K_TABLE_INDEX` for the
collection, `K_TOKEN` for the map or an unknown address and
`K_RECORD` for a malformed row. Use `K_INPUT`, `K_CONTEXT` and
`K_PREDICT` for the independent plan limits. Use `K_POSITION` for
an invalid position and `K_HALT` for a step after halt. A trace
can fail with `K_TRACE_SIZE`, `K_TRACE_INIT`, `K_TRACE_INDEX`,
`K_POSITION`, `K_FEEDBACK`, `K_EMIT`, `K_STOP`, `K_OUTPUT` or
`K_PADDING`. Keep the kernel errors for an invalid type, family,
endpoint, form, literal, transport or work limit. Check a literal
at its source site. A command input error names the table and its
declaration site. A refusal returns no result.

Trust the shared parser, finite kernel and bounds, the C checker,
reference scan, machine, encoding, hash implementation, host
arithmetic and publication code. Persistence also trusts the
[store](STORE.md) and SQLite. This reasoning and the finite checks
give no general soundness or security result. The separate
[S7 checker](WEIGHTS.md) compares integer decisions with this
scan and the entire trace. The [S9 proof](STARK.md) uses the
seven-byte rows and extends padding to 64 slots. It binds the
resolved key, table, machine, target, input and output. No model
or service runs.

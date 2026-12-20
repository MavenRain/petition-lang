# GGUF insertion profile 1

## Scope and requests

Use a selected local base as read-only data. Use the dedicated
C reader below. This is a compile-time relation. It gives no
semantics to the original weights. A general GGUF loader need
not select or execute these additions. The [S1 header](../probe/CAPABILITY.md)
does not describe the tensor inventory. It cannot establish
support for that file.

Use one of these forms from the repository. Repeat the final
group for each selection. Supply the whole group every time.

```
build/langc gguf SOURCE BASE -o NEW ID NAME PTW PTC
build/langc check-gguf SOURCE BASE FILE ID NAME PTW PTC
build/langc --db DB bind-gguf BASE ID NAME
build/langc --db DB gguf BASE -o NEW ID NAME
build/langc --db DB check-gguf BASE FILE ID NAME
```

Use one through four groups in strictly increasing ID order.
An ID is the decimal expansion of 1 through 255. Forbid a sign,
leading zero and whitespace. Resolve each name to one checked
`IssueTable`. Use its positive slot and exact resolved PTN2 key
under rules 6. For source, number declarations after the embedded
prefix starting at 1. For a store, use the durable slot. The
maximum is 4096 for a source and 8192 for a store. Keep the slot
independent of the key. Renaming a binding leaves both unchanged.
Reordering a source can change its slots. Require distinct slots
even when the same key, table or collection occurs twice.

Resolve and check the entire source or store. Require current
[PTW and PTC](WEIGHTS.md) for each selection. The store uses
its per-slot certificate links. An explicit bind operation
registers a route there. File operations never choose an entry
from a certificate, the file or a default. For each requested
slot the loader must find exactly its ID and the complete block
specified below. Require equality of the entire ordered request
with the file. A subset, alias or unused addition fails.

A request with an invalid count, ID or slot gives `G_ROUTE` at
byte 0. The reader then checks the file in parse order. The
first field that does not agree with the request gives the
location. A changed route count gives the tensor count at byte 8.
A changed ID gives its u32 word in `petition.routes`. The reader
reads that list before a binding. In PTG1 the reader compares
the ID byte and the u16 slot after it as one field at offset 5
([gguf_reader.c](../src/gguf_reader.c)). Thus a changed ID or
slot in PTG1 gives offset 5 of PTG1.

## Input grammar

Use exactly these GGUF version 3 encodings. All fields with
more than one byte use little-endian order. Use unsigned integers
unless stated otherwise. A string has a u64 byte length and those
bytes, with no terminator. A name has 1 to 63 ASCII bytes. Start
with a lower-case letter. Use lower-case letters, digits, underscore
and dot only. Forbid adjacent dots and a final dot. Compare all
bytes. Reserve `petition` and the prefix `petition.` in both name
spaces. A base cannot use either. Require unique metadata keys
and unique tensor names. A tensor cannot have the name of a key.

1. Read the four bytes `GGUF`, u32 version 3, u64 tensor count
   and u64 metadata count. A base has 1 to 64 of each.
2. Read each key string, u32 value type and value. Type 0 is
   u8, 4 is u32, 7 is a byte equal to 0 or 1 and 8 is a string
   of 1 to 4096 bytes from space through ASCII 126. Type 9 has
   a u32 element type from 0, 4, 7, 8 and a u64 count of 1 to
   4096. Each element uses the selected encoding. No nesting.
3. Require `general.architecture` of type 8. Its value uses the
   name grammar. Permit `general.name` and `general.description`
   of type 8. Permit `general.alignment` of type 4. It selects
   32, 64, 128 or 256 bytes. Use 32 if absent. Permit `fixture.`
   keys with a nonempty suffix and the types above. These values
   are opaque. Reject other base keys or types.
4. Read each tensor name string, u32 rank, one u64 dimension
   per axis, u32 storage type and u64 offset relative to the
   data start. Use ranks 1 through 4 and dimensions 1 through
   65536. Use only the following blocks. Require that the first,
   contiguous dimension is a multiple of the block width.

| Type | ID | Elements per block | Bytes per block |
|---|---:|---:|---:|
| F32 | 0 | 1 | 4 |
| F16 | 1 | 1 | 2 |
| Q4_0 | 2 | 32 | 18 |
| Q8_0 | 8 | 32 | 34 |
| I8 | 24 | 1 | 1 |

Divide the first dimension by the block width. Multiply by the
byte width and all other dimensions. This gives the exact byte
length. Treat the base payload as arbitrary bytes. Never decode
it as text or convert its numbers.

Round the end of the directory up to the alignment. This gives
the absolute data start. The first tensor starts at relative zero.
In directory order require the next tensor at the previous end
rounded up to the alignment. Round the last end up too. Require
zero in each padding byte and exact EOF there. This rules out
overlap, gaps, reordered storage, spare bytes and alternate origins.
There is one parsing of every accepted interval.

## Extensions

Keep the original metadata in order. Append these fields in
order. All arrays use type 9 and ordinary GGUF length fields.
The additions have exactly the lengths below. SHA-256 means
the 32 digest bytes in their standard order.

| Key | Value |
|---|---|
| `petition.version` | u32 1 |
| `petition.base` | u8 array, SHA-256 of the complete input file |
| `petition.routes` | u32 array, requested IDs in order |

For each ID r in order append the next two keys. Substitute the
canonical decimal spelling for r.

| Key | Value |
|---|---|
| `petition.r.binding` | u8 array, PTG1 then the PTW prefix |
| `petition.r.certificate` | u8 array, complete PTC version 1 |

PTG1 has exactly 520 bytes. Use the following offsets.

| Offset | Field |
|---:|---|
| 0 | Four bytes `PTG1` |
| 4 | u8 conversion 1, u8 ID, u16 slot |
| 8 | SHA-256 of the complete base |
| 40 | SHA-256 of the complete PTW |
| 72 | SHA-256 of the complete PTC |
| 104 | SHA-256 of each dense tensor payload in order, without padding |

The prefix is the first 96+2N+260 bytes of PTW version 1.
It includes the program key, the exact snapshot commitment,
the map, block and all 13 descriptors. Retain the inner
block number 1 for each independent route. Its packed offsets
index the reconstructed PTW. Never use them as GGUF offsets.
Retain PIT1/1/1, PTR version 1 and the [profile 1 arithmetic](WEIGHTS.md#integer-calculation).
Use the original single input limit and separate context
and prediction limits. Stop is 256.

Keep the original tensor records in order. Then for each r
append 13 records in [ID order](WEIGHTS.md#coefficients).
Use `petition.r.` followed by the exact name at that ID.
Thus `petition.7.attn_q` denotes ID 4 in route 7. Each record
has type I8 and rank two. For a matrix with R rows and C
columns the two GGUF dimensions are C then R. This includes
the gains. Give column c of row j byte offset j*C+c from the
start of this tensor. Use signed two's complement at scale
one with zero fractional bits. Insert each packed byte at
its mask position, including a zero inside the mask. Write
zero at every other position. Retain rounding, order, terms
and all bounds in the profile. There is no other operation,
layout, quantization or fallback.

## Preservation and selection

For an original B and request of k groups, require the following
relation on a reopened file F.

1. Parse both files from the first byte. Check the complete
   grammar, all counts, padding and exact EOF. Keep the magic
   and version. Increase the tensor count by 13k and the metadata
   count by 3+2k. The old metadata and tensor directories remain
   byte-identical prefixes of their respective sections. Only
   the counts, absolute directory and payload locations, header
   padding and the listed additions can differ.
2. For each original tensor require equal name, rank, dimensions,
   type, relative offset, byte length and SHA-256 of the exact
   payload. Independently compare the old data section byte for
   byte, including all alignment bytes. Check the original file
   again before publication. Require the same regular file and
   every original byte.
3. Resolve by the externally selected ID and slot. Check the exact
   key set, route list, names, types, offsets and shapes. Check
   uniqueness and completeness before using a coefficient. Derive
   cuts from the checked table. For each dense position read its
   byte. Reject a nonzero outside the mask. Gather the other bytes
   in row order. Require the exact packed size at every cut.
   Prepend the supplied prefix. This inverse recovers all dense
   bytes because ignored positions can only be zero.
4. Read the reconstructed PTW and the embedded PTC with the
   [independent checker](WEIGHTS.md). Require all profile checks
   against the current program. Compare all PTW and PTC bytes with
   the external pair. Check each PTG1 field and digest against
   the base, slot, ID, reconstructed files and actual payloads.
   The reader does not invoke the writer to predict a directory.
   A stored metadata assertion cannot discharge a check.
5. For each address the first decision uses its sole token. The
   computed byte winner supplies the next input. Equality with
   the independent scan at this step gives the same prefix and
   position for the next step. Require all 257 logits and the
   unique maximum at every step through the unique stop. Require
   the whole case sequence, states, outputs, final position and
   PTR bytes. Check zero in the output tail and seven ff bytes
   per unused step. A stop cannot supply feedback. This covers
   the empty row and the last possible prediction.

The resulting relation is exact for this reader and these inputs.
Do not infer a check of any real base from a constructed fixture.
The [inserted PTF1 statement](FORWARD.md#public-statement)
checks this entire relation and the integer forward pass of
one selected block. It binds both images, the route and slot.

## Indexed block

For `t : IssueTable c N B` and a literal r in 1 through 255
form `GgufBlock t r`. Keep c, t and r on both observations.
Use D=64, P=B+1 and H=NP. Keep the exact map and profile.
Read forward the full directory, route, keys, dimensions,
scale, masks and dense rows for IDs 1 through 10 and 12.
Read ID 13 and ID 11 backwards, including their structural
zeros. These are the output and down coefficients in reverse
storage order. Neither observation replaces the other.

Use the [binary quotient and dual readings](WEIGHTS.md#guest-judgments)
at fixed cuts. Seven extensions of the bit give an octet. The
two projections of a paired word recover its inputs. Use one
nonzero octet as index. Each t fixes all lengths. The dense
positions have
`64*(256+N+P+3+256+3H+257)` octets, at most 448768.
Use at most 3590144 bits for them, plus the fixed map and
directory of 2N+260 octets. All names and cuts follow from
these indices. The two readings recover every byte. Give
each invalid private word the canonical image at t and r.
Refuse an invalid external representation. The prescribed
mask expansion and gathering are inverse on the images.
The [layer argument](WEIGHTS.md) gives the unique accepted
packed body. Thus the presentation is onto, and equal classes
give the same rows, decisions and traces. Changing any bit
representative preserves both readings and the computation.
This supplies descent without a new general former.

- At `m : Rom t` introduce `storeBlock m r : GgufBlock t r`.
  Expand the checked body. Gather it again and check the
  coefficients, decisions and all traces. Retain the recovered
  immutable body and its checked traces.
- Eliminate `b : GgufBlock t r` by `loadBlock b : Rom t`.
  Return the recovered layer. Loading a stored m computes m.
  Storing the loaded layer at the same r computes b. File
  resolution, base identity and certification remain external.
- Require convertible tables and equal route indices. Equality
  requires both observations. Compare complete recovered bodies
  because the dense inverse is exact. Keep blocks out of
  products. Use the existing exact address family, projections
  and compound paths after loading.
- For a table path p use
  `PathP (fun i => GgufBlock (at p i) r)`. Check the source
  of `moveLookup p u v b` at u. Keep r and the checked body
  at v. Table conversion gives identical dimensions, cuts and
  computations. The identity and composite act identically on
  both readings. Pull the arguments and indices back at each
  vertex. Lift under a binder. Expansion and gathering commute
  with substitution because each mask position is fixed by the
  substituted discrete table. Keep equality coordinates separate
  from execution. Neither `On` nor `Together` can supply data.

Keep the kernel caps in [WEIGHTS](WEIGHTS.md). Charge an
introduction the layer reservation plus twice the number of
64-byte dense groups before any conversion. This is at most
214728 units. Charge full body size on a comparison of distinct
bodies. Use shared immutable data under transport. Keep the
ordinary costs for syntax, substitution, index conversion,
trace projection and display. Neither operation can authorize
a file.

## Bounds and release

A base uses at most 8 MiB. Its aligned data start is at most
1 MiB. An output uses at most 10 MiB with data start at most
1152 KiB, 75 keys and 116 tensors. Require these bounds before
allocation or traversal. For the additions allow at most 940
binding bytes and 24704 certificate bytes per group. The largest
addition uses at most 4*448768 payload bytes, 52 gaps of at
most 255 bytes, four pairs of metadata values, the fixed keys,
lengths and the added directory. The 128 KiB directory increase
allows for all of them except the payload and its gaps.
Bound each scan by the appropriate end. Check remaining space
before a read, addition, alignment or conversion to a native
size. Check every product by division before multiplication.
Compare u64 offsets to the exact computed offsets before use.
Duplicate checks use at most 116*115/2 pairs of tensor names,
75*74/2 pairs of keys and 116*75 pairs across the two sets.
No recursive array or unbounded directory structure is permitted.

Use one through four complete [layer checks](WEIGHTS.md#bounds)
per pass. Each route covers at most 2048 predictions, with at
most 2048 hidden units and 64 causal positions at a step.
Use the S6 and S7 limits for input, trace, proof and integer
work. Keep at most four pairs and four bindings per request.
Use fixed directory and tensor scratch bounds. Retain the
1 GiB arena cap. Bound command paths at 1024 bytes each and
entry names at 63 bytes. The writer sends no bytes to stdout.

The C caller supplies valid objects, lengths and separate size
and error results. Before writing either a file image or a vector
of bindings, reject a destination range that intersects the base,
the request, a table, a pair or a supplied binding. Adjacent
ranges are disjoint. Use the flat byte addresses of this host.
An encoded buffer gives no authority to publish a file.
`load` in [gguf_file.c](../src/gguf_file.c) compares size, mtime
and ctime in whole seconds, so only the later full byte compare in
`unchanged` finds a same-size change in the same second.
The writer creates its output with `mkstemp`, so the published
file has mode 0600 (owner read and write only) or less. A
permissive umask cannot add bits; a strict umask can remove some.

Use schema 2 and PTG1 for database routes. Each slot can have
one link. Each ID can name one slot. Bind the current key, ID
and all 520 PTG1 bytes. Register only checked pairs and an
accepted base. Check writes by reading them back inside the
transaction. Other links cannot supply missing members. All
requested links must be present and current on release. A
release may use a subset of independent links. Require exactly
the requested groups in its file. Revoke a changed slot's
route with its certificate. Roll back the entire edit on
failure. Check the store again in the release transaction.
Keep the file private until a successful commit.

Open regular inputs read-only. Refuse a final symbolic link.
Create a private, exclusive temporary file next to the output.
Close and reopen it. Parse and validate its actual bytes before
publication. Verify the input again. Publish atomically without
replacement. Refuse existing destinations and aliases. Remove
private files on error. This assumes reliable local file system
operations, stable directories and no concurrent administrative
replacement. The checked store view is its transaction snapshot.
There is no claim about power loss, inference or deployment.

Refuse malformed syntax before use. Report the checked entry
site when available and the offending field or region start
as a zero-based file byte. Use `G_` codes for the layout,
selection, preservation or file operation, `W_` for the exact
layer failure, the existing source codes for failed checks
and `STORE_ROUTE` for a missing or stale route link. Return
a nonzero status, empty stdout and no new destination on any
refusal. Keep any existing destination intact.

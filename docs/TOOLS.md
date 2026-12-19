# Source tools

Build the local compiler with `make build TCC=tcc`. Run from
the repository root. The compiler selects one profile for the
whole guest. See the [finite kernel](KERNEL.md) and
[kit safety check](SAFETY.md).

| Task | Command | Output on success |
|---|---|---|
| Check source | `build/langc check FILE` | `ok` and LF |
| Inspect a check | `build/langc check --json FILE` | One JSON line |
| Get canonical source | `build/langc fmt FILE` | Checked source bytes |
| Compare a file with its canonical form | `build/langc fmt --check FILE` | No output |
| Run local editor tools | `build/langc mcp` | [JSON-RPC replies](MCP.md) on stdout |

## Canonical text

Formatting reads one source. It never rewrites the file.
Check the whole file before formatting. Keep declaration order,
binder names, annotations, operation names and all indices.
Surface forms with the same parsed term have the same rendering.
An explicit annotation and an inferred one are different syntax.
Formatting does not evaluate a term to replace its source.

| Construct | Canonical form |
|---|---|
| Definition | `def name : TypeTerm := body` followed by LF |
| Variable or operation | Its exact identifier, including case and primes |
| Natural or universe | Short decimal without padding, as in `0` or `Type 1` |
| Quoted bytes | One double quote, the original byte slice, one double quote |
| Application | `f x (g y)` with a single space per argument |
| Function | `fun x (y : A) => body` with one binder per name |
| Ordinary arrow | `A -> B -> C` |
| Named arrow | `(x : A) -> B` |
| Dependent pair type | `(x : A) * B` for both input spellings |
| Equality | `Eq A x y` in the kit, `Path A x y` in the kernel |
| Varying family | `PathP (fun i => F) x y` with the original family |

Application associates to the left. Arrows and pair types extend
to the right. Parenthesize a function, arrow or pair type in
application position or on the left of an ordinary arrow.
Parenthesize an application used as an argument. Join consecutive
lambdas and expand grouped names. For example, this input

```text
def  f' : (a b:Nat)-> Nat:=fun (a b:Nat)=> (natSub a) (b)
def price' :Nat:= f' 0009 02
```

has this output.

```text
def f' : (a : Nat) -> (b : Nat) -> Nat := fun (a : Nat) (b : Nat) => natSub a b
def price' : Nat := f' 9 2
```

Only a gap between tokens can contain a comment. Keep comments
in order on separate lines. A comment inside a definition or
after it goes after that definition. Strip trailing spaces, tabs
and CR from a comment. Keep all bytes inside quotes, even LF,
NUL or `--`. Do not rewrite the spelling of a link.

The source and result each have a 1,048,576-byte limit. A guest
can have at most 4,096 declarations. The formatter parses the
result again. It compares the guest syntax trees without source
positions or sharing. It checks the result in a new arena and
compares the definition count, law count and build bytes. The
build report alone cannot identify a definition. See
[store identities](STORE.md).

On an input refusal, keep the same diagnostic as `check`. Write
no source. A larger rendering gives `FMT_SIZE`. A failed second
check gives `FMT_RECHECK`. A valid file that differs from its
rendering gives `FMT_DIFF` only with `--check`. These cases exit 1.
Usage and file errors exit 2.

## Check report

`build/langc check --json test/tools/indexed.lang` gives this line.

```json
{"schema":"petition-check-v1","ok":true,"profile":"kernel","counts":{"parsed":5,"typed":5,"laws_discharged":3},"diagnostics":[]}
```

`build/langc check --json test/tools/refuse.lang` gives this line.

```json
{"schema":"petition-check-v1","ok":false,"profile":"kernel","counts":{"parsed":5,"typed":3,"laws_discharged":1},"diagnostics":[{"code":"K_ENDPOINT","def":"wrong","line":4,"col":37,"message":"the line at 1 differs from its right endpoint","hint":"Check the two endpoints of the line at 0 and 1."}]}
```

The schema is `petition-check-v1`. Require `ok` to be true before
using the result. A refused file can still have nonzero counts.

| Field | Meaning |
|---|---|
| `profile` | `kernel` or `kit` after a complete parse. Null before selection. An empty source selects the kit. |
| `counts.parsed` | Complete guest `def` declarations. Exclude family declarations, axioms and the embedded domain. A failure before parsing gives zero. A parser error retains the completed prefix. |
| `counts.typed` | Guest definitions with checked types and bodies. A parser error gives zero. A later safety error can leave this equal to `parsed`. |
| `counts.laws_discharged` | Completed guest proof judgments. Count each outer judgment once. |
| `diagnostics` | Empty on success. On refusal give the first diagnostic only. |

Profile selection can give `LEX_CHAR` after a complete parse.
For example, [quoted kit input](../test/parse/string.lang) has
one parsed definition, no typed definition and no law.

In the kernel, count `Path` and `PathP`, including a line or
univalence witness, a path over finite cases, a quantified link
or address law and a checked `TwistLaw`. A product of observations
inside one path gives one law. The number of cases, coordinates
or rows does not multiply the count.

In the kit, follow checked function result types to `Eq`. Count
aliases and quantified equalities only after the definition
passes its safety inspection. An equality inside an argument,
a data field or a type definition adds no law. The kit runs its
safety pass after type checking. A type error can prevent this
pass entirely. The kernel completes each judgment in order.

| File | Parsed | Typed | Laws | Decision |
|---|---:|---:|---:|---|
| [Kit](../test/tools/kit.lang) | 4 | 4 | 2 | Accept |
| [Kit laws](../examples/laws.lang) | 17 | 17 | 14 | Accept |
| [Finite paths](../test/kernel/computation.lang) | 34 | 34 | 22 | Accept |
| [Quantified links](../test/links/laws.lang) | 8 | 8 | 8 | Accept |
| [Lookup](../examples/lookup.lang) | 13 | 13 | 4 | Accept |
| [Unsafe entries](../examples/entries.lang) | 6 | 6 | 0 | EVAL_OVERFLOW |
| [Wrong index](../test/kernel/index.lang) | 6 | 5 | 1 | K_TYPE |

### Diagnostics

Use `code` to select a response. `def` holds the diagnostic name
or null. The text sink keeps up to 63 bytes of the name and
511 bytes of the message. Line and byte column start at 1.
Zero means no location. A domain failure can add `domain.line`
and `domain.col`. The `message` describes the fault. The `hint`
suggests an edit. Check that edit again. Keep the original claim.

| Code | Action |
|---|---|
| `LEX_QUOTE`, `PARSE_EXPECT` | Close the slice or supply the indicated token. |
| `REFUSE_NAME`, `NAME_UNKNOWN` | Choose a fresh name or place the dependency first. |
| `K_TYPE`, `K_ENDPOINT` | Compare indices and endpoints. Check the family along the coordinate. |
| `TYPE_REFL` | Check both normal forms of the equality. |
| `EVAL_OVERFLOW`, `SAFETY_BOUND` | Bound all inputs and intermediate results. |
| `IO`, `IO_SIZE` | Check the path, read access and size. |

Success exits 0. A guest refusal exits 1. A read error exits 2
with zero counts. In both error cases stderr keeps the normal
text diagnostic. A usage error exits 2 without a report.
Run `make check-tools` for the [CLI checks](../test/tools.c).
See also [the skill](../SKILL.md) and [token counts](TOKENS.md).

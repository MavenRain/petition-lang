---
name: petition-lang
description: Write, format and check petition-lang guests with the local TinyCC compiler. Use for bounded kit entries, indexed kernel laws and local lookup traces.
---

# Work with petition-lang

Run commands from the repository root. Use `make build` and
this checkout's `build/langc`. Select the profile with the first
declaration. Keep kit entries and kernel proofs in separate files.

1. Write `def NAME : TYPE := TERM`. Define each dependency first.
   Keep the exact indices in laws. For related observations use
   one `Path` over their product. Use `PathP` for a varying family.
2. Run `build/langc check --json FILE`. On refusal, read the code,
   position and hint. Check the stated types and endpoints before
   you edit the proof. A typed prefix does not accept the file.
3. Run `build/langc fmt FILE`. It writes checked source to stdout.
   Compare the bytes before saving. Use `build/langc fmt --check FILE`
   to verify the saved file. Keep quoted bytes intact.
4. Use `build/langc eval FILE NAME` with any scalar arguments.
   Check the returned value. Use `build/langc build FILE` for
   the JSON display. The display omits dependencies.

For an editor, use the local [stdio tools](docs/MCP.md).
See [formatting and diagnostics](docs/TOOLS.md) for the limits.

## Grade 1. Bound a subtraction

[discount.lang](examples/skill/discount.lang) uses the kit.

```text
def discount : Nat -> Nat -> Nat := fun price amount => natSub price amount
```

Run `build/langc eval examples/skill/discount.lang discount 70 12`.
Expect `58`. Exchange the two inputs. Expect `0`.
The safety check covers the full input range.

## Grade 2. Filter a stock list

[red_stock.lang](examples/skill/red_stock.lang) uses the embedded
`Item` constructor. Give the color, unit price and count in that
order. Put the three items in a list and apply `redTotal`.

```text
build/langc eval examples/skill/red_stock.lang red_stock
```

Expect `40` from ten red units at 3 and two red units at 5.
The blue units contribute zero.

## Grade 3. Render a collection

[issue_link.lang](examples/skill/issue_link.lang) uses the kernel.

```text
def project : Codebase := codebase "https://github.com/Acme/Shop"
def issue_link : LinkBytes := render (issuesOf project)
```

Run `build/langc eval examples/skill/issue_link.lang issue_link`.
Expect `https://github.com/acme/shop/issues`. Use the bytes
locally. They give no evidence of access or existence.

## Grade 4. Move a pair along a path

In [indexed.lang](test/tools/indexed.lang), `sameHub` identifies
two spellings. At coordinate `i` the pair has type
`Prod (Issues (at sameHub i)) (Pulls (at sameHub i))`.
Keep that family in `moveBoth`. Quantify `readBoth` over codebases.

```text
build/langc check --json test/tools/indexed.lang
build/langc check --json test/tools/refuse.lang
```

Expect five typed definitions and three laws in the first report.
The second file must fail with `K_ENDPOINT`. Compare the fibre
labels at the two endpoints. Equal sizes do not make them the
same fibre. Keep the refusal as a control.

## Grade 5. Check a bounded lookup

Use [lookup.lang](examples/lookup.lang). The table fixes the
address index. The law for all addresses compares the output,
state and trace together.

```text
build/langc check --json examples/lookup.lang
build/langc eval examples/lookup.lang binaryOutput
```

Expect 13 typed definitions, four laws and `output 00ff stop`.
See [the trace format](docs/LOOKUP.md). Use public data for a
[PTS1 proof](docs/STARK.md). It discloses the input token.
Use the [PTF1 commands](docs/FORWARD.md#commands) for the
integer calculation. PTF1 also discloses the intermediate values.

For a private selection try [private.lang](examples/private.lang)
and the [proof commands](docs/ZERO-KNOWLEDGE.md#commands). Keep
the input opening private. Agree on the input commitment and
mode independently. Use `--public` for exact output, `--committed`
for a hidden output with a separate opening or `--predicate` for
a condition alone. The table and target remain public.
For [PTZ3](docs/POST-QUANTUM.md#running-ptz3) put `--ptz3`
before the disclosure flag on both commands. Its quantum
bound assumes ideal oracles.

For [live verification](docs/LIVE.md#running-the-protocol) use
`langc zk4`. Have the verifier issue and retain the offer.
Agree on the complete claim before connecting the peers. Treat
only a successful live verifier exit as acceptance. Use fresh
openings, a new duplex stream and the [privacy conditions](docs/LIVE.md#privacy).

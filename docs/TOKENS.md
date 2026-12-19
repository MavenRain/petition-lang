# Tokens for three local tasks

Use the complete source of one definition or group per task.
The table gives measured counts. Each cell gives tokens and
then source bytes in parentheses.

| Task | petition-lang | Python | Rust |
|---|---:|---:|---:|
| Subtract with a floor of zero | 18 (76) | 16 (63) | 25 (81) |
| Total the red items | 43 (117) | 55 (159) | 82 (235) |
| Render the issues link | 32 (122) | 27 (102) | 34 (125) |
| Sum of three separate encodings | 93 (315) | 98 (324) | 141 (441) |

These are source counts for the given inputs. They exclude the
runner, calls, checks, prompts and replies. The languages supply
different operations. The kit includes `redTotal`. The kernel
checks a `Codebase`. The Python and Rust link functions assume
the same valid ASCII input. They do not implement validation.
The totals give no general ranking or service use figure.

## Method

Use tiktoken 0.13.0, `o200k_base`, ordinary text. Use the
199,998 mergeable ranks with SHA-256
`446a9538cb6c348e3516120d7c08b09f57c36495e2acfffe59a5bf8b0cfb1a2d`
for the rank file. Read each input as UTF-8. Include the final LF.
Do not include a file name, a Markdown fence, a special token or
a blank line between tasks. Count the IDs in each separate result.
Decode each list and compare the bytes with the input.

The run used the local rank file and the native CoreBPE encoder.
The three controls checked `!7` followed by LF (0, 22, 198),
`hello world` (24912, 2375) and the two tokens for `1234`.
All nine byte comparisons passed. The outputs below passed with
the local petition compiler, Python 3.14.7 and Rust 1.96.0-nightly
(cf7da0b72, edition 2021). The Python and Rust blocks below give
the complete comparison inputs. Use the linked files verbatim
for petition-lang.

## Subtraction

Use [discount.lang](../examples/skill/discount.lang).
Restrict inputs to unsigned 64-bit integers. The calls on
`(70, 12)`, `(12, 70)` and
`(18446744073709551615, 18446744073709551614)` gave
58, 0 and 1.

```python
def discount(price, amount):
    return max(price - amount, 0)
```

```rust
fn discount(price: u64, amount: u64) -> u64 {
    price.saturating_sub(amount)
}
```

## Stock

Use [red_stock.lang](../examples/skill/red_stock.lang).
Each row holds color, unit price and unit count. The two red
rows contribute 30 and 10. All three results were 40.

```python
def red_stock():
    items = [("red", 3, 10), ("blue", 1, 40), ("red", 5, 2)]
    return sum(price * count for color, price, count in items if color == "red")
```

```rust
fn red_stock() -> u64 {
    let items = [("red", 3, 10), ("blue", 1, 40), ("red", 5, 2)];
    items
        .into_iter()
        .filter(|(color, _, _)| *color == "red")
        .map(|(_, price, count)| price * count)
        .sum()
}
```

## Collection

Use [issue_link.lang](../examples/skill/issue_link.lang).
All three returned `https://github.com/acme/shop/issues`.
The strings are local data. These tasks require no service.

```python
def issue_link():
    project = "https://github.com/Acme/Shop"
    return project.lower() + "/issues"
```

```rust
fn issue_link() -> String {
    let project = "https://github.com/Acme/Shop";
    project.to_ascii_lowercase() + "/issues"
}
```

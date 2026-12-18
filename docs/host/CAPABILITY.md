# TinyCC JSON host capability

This file holds host facts only. Put the facts of your domain in the
`probe/CAPABILITY.md` of your language. Paths are relative to the host
kit, or to the root of a generated language.

## Toolchain

- TinyCC 0.9.28rc (AArch64 Darwin) builds `build/langc` with
  `-std=c99 -Wall -Werror` (`Makefile`).
- `cc -Wall -Wextra -Wswitch-enum -Werror -fsyntax-only` checks the same
  sources (`make check-clang`). Each switch on an enum names every case
  and has no default arm.
- The selected host builds `gen/embed.c`. The resulting `build/embed`
  turns `domain/domain.lang` into `build/domain.c`. The domain is private.

## Values

- `Nat` is an unsigned 64-bit integer. Literals larger than
  18446744073709551615 are refused by the lexer (`test/parse/nat-range.lang`).
- Check `natAdd` and `natMul` for overflow before acceptance.
  `EVAL_OVERFLOW` refuses the file. `natSub` has a floor of zero.
- There is no text type. The lexer refuses `"` (`test/parse/string.lang`).
- Values carry no types. The JSON writer gets each type from the
  definition type and from the family declarations.

## Limits

See the [checked limits](../SAFETY.md#limits). The parser test still
has 1,100 parentheses. Kit reduction has one budget per file.
The [proof kernel](../KERNEL.md) has its own work bound.

## Output

- Prepare the full document before acceptance. A refused build leaves
  stdout empty and any existing destination intact.
- The writer walks list spines in a loop, so a long list does not use C
  stack per element. Other nesting counts against the JSON depth of 256.

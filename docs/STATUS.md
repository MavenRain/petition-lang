# petition-lang status

S0 supplies the TinyCC JSON kit, [request](../design/DESIGN.md)
and [plan](PLAN.md). Only the inventory kit runs.

## What works

The C front end in src/front/ parses, checks and evaluates the kit
examples. src/json.c writes their instances. See [validation](VALIDATION.md).

## Limits

Nat overflow can trap at run time. S0 fails R1. S2 must reject unsafe
programs before execution. The kernel, GitHub links, checked database,
GGUF compiler and proofs remain open. S1 starts with rulings and probes.

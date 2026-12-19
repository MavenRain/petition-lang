# Local price and use test

Use the free [file commands](TOOLS.md) and [MCP tools](MCP.md) for
normal work. S11 tests one priced check. Nothing listens on a socket.
The test provider is a fixed table in the program. It cannot collect
money. Never send credentials.

## Run the test

From the repository root run `make -B check-service TCC=tcc CC=clang`.
This builds the compiler and runs the [C client](../test/service_cli.h).
Run `build/tools-test --measure` for the ordered sample and its counts.
Run `build/tools-test --requests` to write the same HTTP request bytes
to stdout. Connect that output to the stdin of
`build/langc http --test-provider` to inspect all the replies.
Do not add a line break between requests.

The command reads one stream. It flushes each HTTP response on stdout.
Close stdin at a request boundary. Read one JSON usage line on stderr.
A handled HTTP error still permits process exit 0. Check each status,
payment decision and result. Usage, allocation or local I/O errors
give exit 2. Do not count an incomplete run.

## One request

Send this request to the local command. End each header line and the
blank line with CRLF. Send the 29 body bytes without a final newline.

```http
POST /v1/check HTTP/1.1
Host: localhost
Content-Type: application/json
Idempotency-Key: demo
Content-Length: 29

{"source":"def x : Nat := 7"}
```

Expect `HTTP/1.1 402 Payment Required`. The JSON body gives the
provisional price per accepted check. Use the integer cents value.

```json
{"payment":{"provider":"local-test","simulated":true,"decision":"required","currency":"USD","price":"0.05","cents":5,"id":null},"error":"payment_required"}
```

Send the same frame with an extra header `X-Test-Payment: sim-01`
before the blank line. Keep the same body length. Expect 200.

```json
{"payment":{"provider":"local-test","simulated":true,"decision":"captured","currency":"USD","price":"0.05","cents":5,"id":"sim-01"},"result":{"schema":"petition-check-v1","ok":true,"profile":"kit","counts":{"parsed":1,"typed":1,"laws_discharged":0},"diagnostics":[]}}
```

Repeat this second request in the same stream. Expect 409.
At EOF the three requests give this stderr line.

```json
{"schema":"petition-usage-v1","provider":"local-test","simulated":true,"attempts":3,"requests":3,"completed_paid_uses":1}
```

## Local contract

Only `POST /v1/check HTTP/1.1` selects the operation. Use the five
header names in the example and retry. Omit only the test payment
to get a price. Header names, the host and media type ignore ASCII
case. Supply visible ASCII or spaces. Use no tabs, repeated fields,
other headers, conversion of the body or chunked transfer. Limit the
request line and headers through the empty line to 4,096 bytes.
Supply one decimal Content-Length with no sign or leading zeros.
The body limit is 2,097,152 bytes.

Pass one UTF-8 JSON object with only a `source` string. The decoded
limit is 1,048,576 bytes. The [JSON reader](MCP.md#limits-and-diagnostics)
also limits nesting, values and members. No source path, price or
payment claim in the body can select a file or authorize a call.
Each check has fresh guest state. Use the [check report](TOOLS.md#check-report)
in `result`. An error before the check has `error` instead.

Keys and test IDs have 1 to 64 ASCII letters, digits, hyphens or
underscores. Use a new key for each intended completion. Only
`sim-01`, `sim-02` and `sim-03` offer five US cents with approval.
`sim-deny` has no approval. `sim-low` offers four US cents. `sim-eur`
offers five euro cents. An unknown test ID is declined with a null
ID. The response always quotes the price of the operation.

| HTTP | Decision | Effect |
|---|---|---|
| 200 | captured | The source checks. Consume one key and ID after a complete write and flush. |
| 402 | required or declined | Supply a valid test ID at the quoted price. No check runs. |
| 409 | repeated | An approved ID or its request key has already completed a check. No check runs. |
| 422 | released | The guest fails. Read the diagnostic. Reuse the key and ID for a corrected source. |
| 400, 404, 405, 411, 413, 415, 431 | skipped | Fix the request. No payment decision or guest check runs. |

For an invalid request line or header, a missing or invalid length,
a body length over the limit or a short body, expect
`Connection: close`. The reader stops there. With a complete frame
it can continue after a bad path, method, key, media type or JSON
body. Count the final LF in each response body in Content-Length.
The [OpenAPI draft](../discovery/openapi.json) lists the fields.

## Counting rule

An attempt starts at the first byte of a new frame. A request counts
once when the complete start line selects the operation. Include
subsequent framing errors, challenges and retries. A completed paid
use requires an exact approved offer, an unused ID and key, an
accepted check and a flushed 200. All such uses here are simulated.
A flush does not prove that a client read the response.

The process holds up to three completed uses. Restarting clears all
keys, test IDs and counts. This fixture has no durable deduplication,
parallel workers, real provider, authentication or settlement.
Do not use this stream reader as a network server.

## Local drafts

- [Registry entry](../discovery/server.json). The name is a candidate.
  Confirm the owner, release, registry type, package ID and version.
  Replace the angle brackets before any separate registry validation.
  The local command and tool schemas come from the stdio server.
- [llms.txt](../discovery/llms.txt). Resolve the links from that file.
- [Funding manifest](../discovery/funding.json). The local draft
  uses the sponsor account named in AGENTS.md. Confirm the recipient.
  Sponsorship does not buy calls. No funding settings changed.
- [OpenAPI](../discovery/openapi.json). No host is selected. The
  provisional range is USD 0.01 to 0.20 per use. Choose a host,
  real provider and final price separately. Measure live requests
  and completed paid uses before expanding. No draft is published.

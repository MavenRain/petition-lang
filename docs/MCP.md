# Local MCP server

Build with `make -B build TCC=tcc`. Run `build/langc mcp`
with stdin and stdout connected to a local client. Supply
no other arguments. The server opens no socket. It has two
tools. It has no tool for a file path, database, command,
network request or model. Each call checks a new source in
memory. No guest definition carries over to the next call.

## Session

Send one UTF-8 JSON-RPC 2.0 object per line. End each line with
LF. The server also accepts a CR before LF. It flushes each
reply. Close stdin to end the session. A clean end exits 0.
An input, output or session allocation failure exits 2.
Do not use a length header or a batch.

1. Send `initialize` with a string protocol version, a
   capabilities object and a client name and version. The
   server offers `2025-06-18`. Continue only if the client
   accepts that version.
2. Send `notifications/initialized`. Valid notifications
   have no reply. The server processes requests in order.
   It does not interrupt an active check.
3. Send `tools/list` for one page. Send `tools/call` with a
   name and an arguments object. `ping` works in every phase.

| Tool | Only argument | `result.content[0].text` |
|---|---|---|
| `check` | `source` string | The [check report](TOOLS.md#check-report), including its final LF |
| `fmt` | `source` string | Canonical source, or a check report on refusal |

Decode the outer JSON first. For `check`, decode the text as
JSON too. A rejected guest gives `result.isError` true. The
report contains the diagnostic and fix hint. On a successful
`fmt` call use the text as source. Compare it with the input to
test for a change. Use the file CLI for raw non-UTF-8 bytes.

## Example exchange

These are the request lines in order. Wait for the initialize
reply before sending the notification.

```jsonl
{"jsonrpc":"2.0","id":1,"method":"initialize","params":{"protocolVersion":"2025-06-18","capabilities":{},"clientInfo":{"name":"local","version":"1"}}}
{"jsonrpc":"2.0","method":"notifications/initialized"}
{"jsonrpc":"2.0","id":2,"method":"tools/list"}
{"jsonrpc":"2.0","id":3,"method":"tools/call","params":{"name":"check","arguments":{"source":"def answer10:Nat:=007"}}}
{"jsonrpc":"2.0","id":"fmt","method":"tools/call","params":{"name":"fmt","arguments":{"source":"def answer10:Nat:=007"}}}
{"jsonrpc":"2.0","id":5,"method":"tools/call","params":{"name":"check","arguments":{"source":"def wrong : Nat := flagYes"}}}
{"jsonrpc":"2.0","id":6,"method":"tools/call","params":{"name":"fmt","arguments":{"path":"sample.lang"}}}
{"jsonrpc":"2.0","id":7,"method":"ping"}
```

The replies have the same IDs. The notification has no ID.
Reply 2 lists `check` and `fmt`. These are replies 3 and `fmt`.

```jsonl
{"jsonrpc":"2.0","id":3,"result":{"isError":false,"content":[{"type":"text","text":"{\"schema\":\"petition-check-v1\",\"ok\":true,\"profile\":\"kit\",\"counts\":{\"parsed\":1,\"typed\":1,\"laws_discharged\":0},\"diagnostics\":[]}\u000a"}]}}
{"jsonrpc":"2.0","id":"fmt","result":{"isError":false,"content":[{"type":"text","text":"def answer10 : Nat := 7\u000a"}]}}
```

Request 5 reaches the checker. Its result has `isError` true.
The inner text gives this report.

```json
{"schema":"petition-check-v1","ok":false,"profile":"kit","counts":{"parsed":1,"typed":0,"laws_discharged":0},"diagnostics":[{"code":"TYPE_MISMATCH","def":"wrong","line":1,"col":20,"message":"expected a term of type Nat, found a term of type Flag","hint":"Compare the declared type and its indices with the inferred type."}]}
```

Request 6 supplies a path. The server rejects the arguments.
The next request still works.

```jsonl
{"jsonrpc":"2.0","id":6,"error":{"code":-32602,"message":"Supply only source, a string of at most 1048576 UTF-8 bytes."}}
{"jsonrpc":"2.0","id":7,"result":{}}
```

## Limits and diagnostics

- Count at most 2,097,152 bytes before LF, including any CR.
  The decoded source limit is 1,048,576 bytes. Escapes count
  toward the line limit before decoding. A literal NUL must
  use a JSON escape.
- Count the root at depth 1. Allow at most 32 levels, 4,096
  JSON values per request and 256 members per object.
  Reject duplicate decoded keys and invalid Unicode.
- Use a string ID of at most 256 decoded bytes or an integer
  ID of at most 20 characters including its sign. Omit the ID
  for a notification. Do not use a null ID in a request.
- A reply has a 6,307,840-byte buffer. The guest checker keeps
  its source, work, depth, output and arena limits. See
  [safety](SAFETY.md) and the [kernel](KERNEL.md).

| JSON-RPC code | Cause |
|---|---|
| -32700 | Invalid JSON, invalid encoding, a reader limit, an oversized line or a partial final line |
| -32600 | Bad request envelope or ID, or repeated initialization |
| -32601 | Unknown request method in a ready session |
| -32602 | Invalid parameters, unknown tool, extra tool argument or source over the limit |
| -32002 | A tool request before the handshake finishes |

A framing error has a null ID. A bad request envelope with a
valid ID gives an error with that ID. A bad or missing ID gives
a null ID. The reader discards the rest of
an oversized line through LF. Run `make check-tools` for the
[local exchange tests](../test/mcp_cli.h).

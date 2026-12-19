/* A local, sequential MCP session. Only guest text crosses the boundary. */
#include <stdlib.h>
#include "tools/wire.h"

#define RESPONSE_BYTES (6u * SOURCE_MAX_BYTES + 16384u)

typedef enum { START, INITIALIZING, READY } Phase;

typedef struct {
  Phase phase;
  Json nodes[REQUEST_NODES];
  char frame[REQUEST_BYTES];
  char reply[RESPONSE_BYTES];
} Session;

static const char initialized[] =
  "{\"protocolVersion\":\"2025-06-18\",\"capabilities\":{\"tools\":{}},"
  "\"serverInfo\":{\"name\":\"petition-lang\",\"version\":\"1\"}}";

#define SOURCE_SCHEMA "{\"type\":\"object\",\"properties\":{\"source\":{\"type\":\"string\"," \
    "\"description\":\"A petition-lang guest of at most 1048576 UTF-8 bytes.\"}}," \
    "\"required\":[\"source\"],\"additionalProperties\":false}"
static const char catalog[] =
  "{\"tools\":[{\"name\":\"check\","
  "\"description\":\"Check source. Return the petition-check-v1 report as text.\","
  "\"inputSchema\":" SOURCE_SCHEMA "},"
  "{\"name\":\"fmt\","
  "\"description\":\"Return canonical source or a petition-check-v1 refusal.\","
  "\"inputSchema\":" SOURCE_SCHEMA "}]}";

static void envelope(Buffer *b, const Json *id) {
  append_text(b,"{\"jsonrpc\":\"2.0\",\"id\":");
  if (!id) append_text(b,"null");
  else if (id->kind == INTEGER) append_bytes(b,id->text.data,id->text.size);
  else json_quote(b,id->text.data,id->text.size);
}

static void error(Buffer *b, const Json *id, int code, const char *message) {
  envelope(b,id);
  append_text(b,",\"error\":{\"code\":-");
  append_number(b,(unsigned)-code);
  append_text(b,",\"message\":");
  json_text(b,message);
  append_text(b,"}}\n");
}

static void result(Buffer *b, const Json *id, const char *object) {
  envelope(b,id);
  append_text(b,",\"result\":");
  append_text(b,object);
  append_text(b,"}\n");
}

static void tool(Buffer *b, const Json *id, const Json *params) {
  const Json *name = member(params,"name");
  const Json *args = member(params,"arguments");
  const Json *source = member(args,"source");
  int format = string_is(name,"fmt");
  int status;
  Diag diag;
  Arena arena;
  GuestReply reply;
  if (!format && !string_is(name,"check")) {
    error(b,id,-32602,"Choose check or fmt.");
    return;
  }
  if (!source || source->kind != STRING || args->first != source || source->next ||
      source->text.size > SOURCE_MAX_BYTES) {
    error(b,id,-32602,"Supply only source, a string of at most 1048576 UTF-8 bytes.");
    return;
  }
  arena_init(&arena,GUEST_ARENA_LIMIT);
  diag_init(&diag);
  status = guest_reply(&arena,"<mcp>",source->text.data,source->text.size,format,&diag,&reply);
  envelope(b,id);
  append_text(b,",\"result\":{\"isError\":");
  append_text(b,status ? "true" : "false");
  append_text(b,",\"content\":[{\"type\":\"text\",\"text\":");
  json_quote(b,reply.data,reply.size);
  append_text(b,"}]}}\n");
  arena_release(&arena);
}

static int initialize_params(const Json *params) {
  const Json *version = member(params,"protocolVersion");
  const Json *capabilities = member(params,"capabilities");
  const Json *client = member(params,"clientInfo");
  const Json *name = member(client,"name");
  const Json *build = member(client,"version");
  return version && version->kind == STRING && name && name->kind == STRING &&
         build && build->kind == STRING && capabilities && capabilities->kind == OBJECT;
}

static int valid_id(const Json *id) {
  return !id || (id->kind == STRING && id->text.size <= 256) ||
         (id->kind == INTEGER && id->text.size <= 20);
}

static void request(Session *s, Buffer *b, const Json *root) {
  const Json *id = member(root,"id");
  const Json *method = member(root,"method");
  const Json *params = member(root,"params");
  if (!root) {
    error(b,NULL,-32700,"Expected one complete bounded UTF-8 JSON line.");
    return;
  }
  if (!string_is(member(root,"jsonrpc"),"2.0") || !method ||
      method->kind != STRING || !valid_id(id) ||
      member(root,"result") || member(root,"error")) {
    error(b,valid_id(id) ? id : NULL,-32600,"Invalid JSON-RPC request.");
    return;
  }
  if (!id) {
    if (string_is(method,"notifications/initialized") && s->phase == INITIALIZING &&
        (!params || params->kind == OBJECT)) s->phase = READY;
    return;
  }
  if (params && params->kind != OBJECT) {
    error(b,id,-32602,"Use an object for params.");
  } else if (string_is(method,"ping")) {
    result(b,id,"{}");
  } else if (string_is(method,"initialize")) {
    if (s->phase != START) error(b,id,-32600,"The session has already started.");
    else if (!initialize_params(params))
      error(b,id,-32602,"Supply protocolVersion, capabilities and clientInfo.");
    else {
      result(b,id,initialized);
      s->phase = INITIALIZING;
    }
  } else if (s->phase != READY) {
    error(b,id,-32002,"Send initialize and notifications/initialized first.");
  } else if (string_is(method,"tools/list")) {
    if (member(params,"cursor")) error(b,id,-32602,"The catalog has one page.");
    else result(b,id,catalog);
  } else if (string_is(method,"tools/call")) {
    tool(b,id,params);
  } else {
    error(b,id,-32601,"Unknown method.");
  }
}

/* Drain an oversized line through the LF. It cannot become two calls.
   A final nonempty fragment has no LF and gets a framing error. */
static int serve(Session *s, FILE *input, FILE *output) {
  for (;;) {
    size_t n = 0;
    int c, over = 0;
    Json *root = NULL;
    Buffer b = {s->reply,0,sizeof s->reply,0};
    while ((c = getc(input)) != EOF && c != '\n') {
      if (n < sizeof s->frame) s->frame[n++] = (char)c;
      else over = 1;
    }
    if (ferror(input)) return 2;
    if (c == EOF && !n) return 0;
    if (c == '\n' && !over) root = request_json(s->frame,n,s->nodes);
    request(s,&b,root);
    if (b.failed) return 2;
    if (b.used && (fwrite(b.data,1,b.used,output) != b.used || fflush(output))) return 2;
    if (c == EOF) return 0;
  }
}

int mcp_stdio(FILE *input, FILE *output) {
  Session *s = malloc(sizeof *s);
  int rc;
  if (!s) return 2;
  s->phase = START;
  rc = serve(s,input,output);
  free(s);
  return rc;
}

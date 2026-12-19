/* Each line goes to the compiled server on stdin. No socket or client. */
#define RPC "{\"jsonrpc\":\"2.0\","
#define INIT RPC "\"id\":0,\"method\":\"initialize\",\"params\":{" \
             "\"clientInfo\":{\"name\":\"local\",\"version\":\"1\"}," \
             "\"capabilities\":{},\"protocolVersion\":\"2025-06-18\"}}\n"
#define READY RPC "\"method\":\"notifications/initialized\"}\n"
#define PING RPC "\"id\":87,\"method\":\"ping\"}\n"
#define TOOL(id, name, args) RPC "\"id\":" id ",\"method\":\"tools/call\"," \
             "\"params\":{\"name\":\"" name "\",\"arguments\":" args "}}\n"
#define CHECK(id, src) TOOL(id,"check","{\"source\":\"" src "\"}")
#define FMT(id, src) TOOL(id,"fmt","{\"source\":\"" src "\"}")
#define QUERY "def answer10:Nat:=007"
#define ANSWER "def answer10 : Nat := 7\n"
#define BAD "def wrong : Nat := flagYes"
#define FRAME (2u*MIB)
static char wire[6*MIB], *next_reply;

static void exchange(const char *data, size_t n) {
  char *args[] = {CLI,"mcp",NULL};
  run(0,args,data,n);
  REQUIRE(!errors[0] && used == strlen(output));
  next_reply = output;
}

static char *reply(const char *condition) {
  char *line = next_reply;
  char *end = strchr(line,'\n');
  REQUIRE(end && end != line);
  *end = 0;
  next_reply = end+1;
  sql(line,"json_extract(?1,'$.jsonrpc') = '2.0' AND "
           "((json_type(?1,'$.result') IS NULL) != (json_type(?1,'$.error') IS NULL))");
  sql(line,condition);
  frames++;
  return line;
}

static void init_reply(void) {
  reply("json_extract(?1,'$.id') = 0 AND "
        "json_extract(?1,'$.result.protocolVersion') = '2025-06-18' AND "
        "json_type(?1,'$.result.capabilities.tools') = 'object' AND "
        "length(json_extract(?1,'$.result.serverInfo.name')) > 0");
}

static void err_reply(const char *id, int code) {
  char cond[256];
  snprintf(cond,sizeof cond,
           "json_extract(?1,'$.id') IS %s AND json_extract(?1,'$.error.code') = %d "
           "AND length(json_extract(?1,'$.error.message')) > 0",id,code);
  reply(cond);
}

static void text_reply(const char *id, int bad, const char *expected) {
  char cond[256];
  sqlite3_stmt *s = NULL;
  const char *doc;
  int n;
  snprintf(cond,sizeof cond,
           "json_extract(?1,'$.id') IS %s AND json_type(?1,'$.result.isError') = '%s' "
           "AND json_extract(?1,'$.result.content[0].type') = 'text'",
           id,bad ? "true" : "false");
  doc = reply(cond);
  REQUIRE(sqlite3_prepare_v2(reader,"SELECT json_extract(?1,'$.result.content[0].text')",
                             -1,&s,NULL) == SQLITE_OK);
  REQUIRE(sqlite3_bind_text(s,1,doc,-1,SQLITE_STATIC) == SQLITE_OK);
  REQUIRE(sqlite3_step(s) == SQLITE_ROW && sqlite3_column_type(s,0) == SQLITE_TEXT);
  n = sqlite3_column_bytes(s,0);
  REQUIRE(n >= 0 && (size_t)n == strlen(expected));
  REQUIRE(!memcmp(sqlite3_column_text(s,0),expected,(size_t)n));
  REQUIRE(sqlite3_finalize(s) == SQLITE_OK);
}

static void conversation(void) {
  static const char requests[] =
    PING
    RPC "\"id\":1,\"method\":\"tools/list\"}\n"
    INIT READY
    RPC "\"method\":\"notifications/cancelled\",\"params\":{\"requestId\":44}}\n"
    RPC "\"id\":\"catalog\",\"method\":\"tools/list\",\"params\":{}}\r\n"
    CHECK("2",QUERY)
    FMT("\"q\\\"\\u0031\"",QUERY)
    CHECK("4",BAD)
    FMT("5",BAD)
    FMT("6","-- \\ud83d\\udc4b\\n" QUERY)
    PING;
  task = "MCP CLI agreement";
  write_file(input,QUERY,strlen(QUERY));
  RUN(0,"check","--json",input);
  REQUIRE(used < sizeof saved);
  strcpy(saved,output);
  write_file(input,BAD,strlen(BAD));
  RUN(1,"check","--json",input);
  REQUIRE(used < sizeof source);
  strcpy(source,output);
  exchange(requests,sizeof requests-1);
  reply("json_extract(?1,'$.id') = 87 AND json_type(?1,'$.result') = 'object'");
  err_reply("1",-32002);
  init_reply();
  reply("json_extract(?1,'$.id') = 'catalog' AND json_array_length(?1,'$.result.tools') = 2 "
        "AND json_extract(?1,'$.result.tools[0].name') = 'check' "
        "AND json_extract(?1,'$.result.tools[1].name') = 'fmt' "
        "AND json_extract(?1,'$.result.tools[0].inputSchema.required[0]') = 'source' "
        "AND json_type(?1,'$.result.tools[1].inputSchema.additionalProperties') = 'false'");
  text_reply("2",0,saved);
  text_reply("'q\"1'",0,ANSWER);
  text_reply("4",1,source);
  text_reply("5",1,source);
  text_reply("6",0,"-- \xf0\x9f\x91\x8b\n" ANSWER);
  reply("json_extract(?1,'$.id') = 87 AND json_type(?1,'$.result') = 'object'");
  REQUIRE(!*next_reply);
}

static void malformed(void) {
  static const char requests[] =
    "{broken\n[]\nnull\n{ \"text\": \"\x80\" }\n"
    "{\"x\":1e}\n{\"x\":\"\\ud800\"}\n{\"a\":0,\"\\u0061\":1}\n"
    RPC "\"id\":true,\"method\":\"ping\"}\n"
    "{\"jsonrpc\":\"1.0\",\"id\":11,\"method\":\"ping\"}\n"
    RPC "\"id\":\"r\",\"result\":{}}\n"
    RPC "\"id\":2,\"method\":\"ping\"} trailing\n"
    INIT READY
    RPC "\"id\":3,\"method\":\"bogus\"}\n"
    RPC "\"method\":\"bogus\"}\n"
    TOOL("4","eval","{}")
    TOOL("5","fmt","{\"path\":\"examples/lookup.lang\"}")
    TOOL("6","check","{\"source\":1}")
    TOOL("7","check","{\"source\":\"\",\"extra\":true}")
    TOOL("8","check","{\"source\\u0000bad\":\"\"}")
    CHECK("9","def a : Nat := 1\\u0000")
    PING
    RPC "\"id\":10,\"method\":\"ping\"}";
  unsigned i;
  task = "MCP malformed frames";
  exchange(requests,sizeof requests-1);
  err_reply("NULL",-32700);
  err_reply("NULL",-32600);
  err_reply("NULL",-32600);
  for (i = 0; i < 4; i++) err_reply("NULL",-32700);
  err_reply("NULL",-32600);
  err_reply("11",-32600);
  err_reply("'r'",-32600);
  err_reply("NULL",-32700);
  init_reply();
  err_reply("3",-32601);
  err_reply("4",-32602);
  err_reply("5",-32602);
  err_reply("6",-32602);
  err_reply("7",-32602);
  err_reply("8",-32602);
  reply("json_extract(?1,'$.id') = 9 AND json_extract(?1,'$.result.isError') = 1 AND "
        "json_extract(json_extract(?1,'$.result.content[0].text'),'$.diagnostics[0].code') = 'LEX_CHAR'");
  reply("json_extract(?1,'$.id') = 87");
  err_reply("NULL",-32700);
  REQUIRE(!*next_reply);
}

static void limits(void) {
  static const char prefix[] = INIT READY;
  static const char start[] = RPC "\"method\":\"tools/call\",\"id\":11,"
      "\"params\":{\"name\":\"fmt\",\"arguments\":{\"source\":\"";
  static const char end[] = "\"}}}\n";
  size_t n, i;
  task = "MCP bounds and recovery";
  strcpy(wire,prefix);
  n = strlen(wire);
  for (i = 0; i < 2; i++) {
    memcpy(wire+n,start,sizeof start-1);
    n += sizeof start-1;
    memset(wire+n,' ',MIB+i);
    memcpy(wire+n,QUERY,strlen(QUERY));
    n += MIB+i;
    memcpy(wire+n,end,sizeof end-1);
    n += sizeof end-1;
  }
  exchange(wire,n);
  init_reply();
  text_reply("11",0,ANSWER);
  err_reply("11",-32602);
  REQUIRE(!*next_reply);
  n = 0;
  for (i = 0; i < 2; i++) {
    memset(wire+n,' ',FRAME+i);
    memcpy(wire+n,PING,sizeof PING-2);
    n += FRAME+i;
    wire[n++] = '\n';
  }
  memset(wire+n,'[',80);
  memset(wire+n+80,']',80);
  n += 160;
  wire[n++] = '\n';
  memcpy(wire+n,PING,sizeof PING-1);
  exchange(wire,n+sizeof PING-1);
  reply("json_extract(?1,'$.id') = 87");
  err_reply("NULL",-32700);
  err_reply("NULL",-32700);
  reply("json_extract(?1,'$.id') = 87");
  REQUIRE(!*next_reply);
}

static void parity(void) {
  static const char syntax[] = "def unclosed : Nat := (5";
  static const char law[] = "def idx : U 0 := fiber 8 2\ndef path0 : Path (U 0) idx idx := refl";
  static const char requests[] = INIT READY
    CHECK("12","def idx : U 0 := fiber 8 2\\ndef path0 : Path (U 0) idx idx := refl")
    CHECK("13","def unclosed : Nat := (5")
    FMT("14","def unclosed : Nat := (5")
    FMT("15","def idx : U 0 := fiber 8 2\\ndef path0 : Path (U 0) idx idx := refl");
  task = "kernel and syntax agreement";
  write_file(input,law,sizeof law-1);
  json_check(input,0,KERNEL,2,2,1,NULL);
  REQUIRE(used < sizeof saved);
  strcpy(saved,output);
  write_file(input,syntax,sizeof syntax-1);
  json_check(input,1,NONE,0,0,0,"PARSE_EXPECT");
  REQUIRE(used < sizeof source);
  strcpy(source,output);
  exchange(requests,sizeof requests-1);
  init_reply();
  text_reply("12",0,saved);
  text_reply("13",1,source);
  text_reply("14",1,source);
  text_reply("15",0,"def idx : U 0 := fiber 8 2\ndef path0 : Path (U 0) idx idx := refl\n");
  REQUIRE(!*next_reply);
}

static void protocol(void) {
  parity();
  conversation();
  malformed();
  limits();
}

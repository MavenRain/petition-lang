/* Compare local drafts with real replies. Use the independent SQLite parser. */
#define META "$._meta.\"io.modelcontextprotocol.registry/publisher-provided\""
#define OP "$.paths.\"/v1/check\".post"
#define MEDIA ".content.\"application/json\""
#define COMP "$.components.schemas"
static char challenge[16384], accepted[16384];

static void same_value(const char *doc, const char *path, const char *line,
                       const char *location) {
  sqlite3_stmt *stmt = NULL;
  const char *query = "SELECT json_extract(?1,?2) = json_extract(?3,?4)";
  REQUIRE(sqlite3_prepare_v2(reader,query,-1,&stmt,NULL) == SQLITE_OK);
  REQUIRE(sqlite3_bind_text(stmt,1,doc,-1,SQLITE_STATIC) == SQLITE_OK);
  REQUIRE(sqlite3_bind_text(stmt,2,path,-1,SQLITE_STATIC) == SQLITE_OK);
  REQUIRE(sqlite3_bind_text(stmt,3,line,-1,SQLITE_STATIC) == SQLITE_OK);
  REQUIRE(sqlite3_bind_text(stmt,4,location,-1,SQLITE_STATIC) == SQLITE_OK);
  REQUIRE(sqlite3_step(stmt) == SQLITE_ROW);
  if (sqlite3_column_int(stmt,0) != 1) require_at(0,path,__LINE__);
  REQUIRE(sqlite3_finalize(stmt) == SQLITE_OK);
}

static void draft(const char *name) {
  size_t n;
  task = name;
  n = read_all(fopen(name,"rb"),saved,sizeof saved);
  REQUIRE(n && strlen(saved) == n && saved[n-1] == '\n');
}

static void registry(void) {
  static const char calls11[] = INIT READY
    RPC "\"id\":1,\"method\":\"tools/list\"}\n" CHECK("2",QUERY) FMT("3",QUERY);
  const char *line;
  draft("discovery/server.json");
  sql(saved,
    "json_extract(?1,'$.name') = 'io.github.MavenRain/petition-lang' AND "
    "json_extract(?1,'$.version') = '0.0.0-draft.1' AND json_type(?1,'$.remotes') IS NULL AND "
    "json_array_length(?1,'$.packages') = 1 AND "
    "json_extract(?1,'$.packages[0].transport.type') = 'stdio' AND "
    "json_extract(?1,'$.packages[0].packageArguments[0].value') = 'mcp' AND "
    "json_extract(?1,'$.packages[0].identifier') = '<package-id>' AND "
    "json_extract(?1,'" META ".status') = 'draft' AND "
    "json_type(?1,'" META ".registered') = 'false' AND "
    "json_type(?1,'" META ".ownerConfirmed') = 'false' AND "
    "json_extract(?1,'" META ".local.command') = '" CLI "' AND "
    "json_extract(?1,'" META ".local.args') = '[\"mcp\"]' AND "
    "json_type(?1,'" META ".local.free') = 'true'");
  exchange(calls11,sizeof calls11-1);
  line = reply("json_extract(?1,'$.id') = 0");
  same_value(saved,META ".local.protocolVersion",line,"$.result.protocolVersion");
  same_value(saved,META ".local.serverInfo",line,"$.result.serverInfo");
  line = reply("json_array_length(?1,'$.result.tools') = 2");
  same_value(saved,META ".local.tools",line,"$.result.tools");
  text_reply("2",0,"{\"schema\":\"petition-check-v1\",\"ok\":true,\"profile\":\"kit\","
                 "\"counts\":{\"parsed\":1,\"typed\":1,\"laws_discharged\":0},"
                 "\"diagnostics\":[]}\n");
  text_reply("3",0,ANSWER);
  REQUIRE(!*next_reply);
}

static void discovery(void) {
  static const char *const links[] = {
    "[MCP](../docs/MCP.md)", "[Tools](../docs/TOOLS.md)",
    "[Local HTTP](../docs/SERVICE.md)", "[Registry draft](server.json)",
    "[OpenAPI](openapi.json)", "[Funding draft](funding.json)"
  };
  size_t i;
  registry();
  draft("discovery/funding.json");
  sql(saved,
    "json_extract(?1,'$.status') = 'draft' AND json_type(?1,'$.published') = 'false' AND "
    "json_extract(?1,'$.sponsorship.account') = 'MavenRain' AND "
    "json_type(?1,'$.sponsorship.ownerConfirmed') = 'false' AND "
    "json_type(?1,'$.sponsorship.paysForCalls') = 'false' AND "
    "json_extract(?1,'$.perCall.method') = 'POST' AND "
    "json_extract(?1,'$.perCall.path') = '/v1/check' AND "
    "json_type(?1,'$.perCall.host') = 'null' AND "
    "json_type(?1,'$.perCall.provider') = 'null' AND "
    "json_type(?1,'$.perCall.finalPrice') = 'null' AND "
    "json_extract(?1,'$.perCall.range.minCents') = 1 AND "
    "json_extract(?1,'$.perCall.range.maxCents') = 20 AND "
    "json_extract(?1,'$.perCall.range.currency') = 'USD'");
  same_value(saved,"$.perCall.fixture",challenge,"$.payment");
  sql(saved,"json_type(?1,'$.perCall.range.provisional') = 'true'");
  draft("discovery/openapi.json");
  sql(saved,
    "json_extract(?1,'$.openapi') = '3.1.0' AND json_type(?1,'$.servers') IS NULL AND "
    "(SELECT count(*) FROM json_each(?1,'$.paths')) = 1 AND "
    "(SELECT count(*) FROM json_each(?1,'$.paths.\"/v1/check\"')) = 1 AND "
    "json_extract(?1,'" OP ".operationId') = 'checkSource' AND "
    "json_extract(?1,'" OP ".parameters[0].name') = 'Idempotency-Key' AND "
    "json_type(?1,'" OP ".parameters[0].required') = 'true' AND "
    "json_extract(?1,'" OP ".parameters[1].name') = 'X-Test-Payment' AND "
    "json_type(?1,'" OP ".parameters[1].required') = 'false' AND "
    "json_extract(?1,'" OP ".requestBody" MEDIA ".schema.$ref') = '#/components/schemas/Source' AND "
    "json_type(?1,'" COMP ".Source.additionalProperties') = 'false' AND "
    "json_extract(?1,'" COMP ".Source.required') = '[\"source\"]' AND "
    "json_extract(?1,'" COMP ".Source.properties.source.type') = 'string' AND "
    "json_extract(?1,'" COMP ".Source.properties.source.x-maxBytes') = 1048576");
  same_value(saved,OP ".responses.402" MEDIA ".example",challenge,"$");
  same_value(saved,OP ".responses.200" MEDIA ".example",accepted,"$");
  same_value(saved,COMP ".Payment.properties.cents.const",challenge,"$.payment.cents");
  same_value(saved,COMP ".Payment.properties.price.const",challenge,"$.payment.price");
  same_value(saved,COMP ".Payment.properties.currency.const",challenge,"$.payment.currency");
  same_value(saved,OP ".x-provisional-price.currency",challenge,"$.payment.currency");
  same_value(saved,OP ".x-provisional-price.price",challenge,"$.payment.price");
  same_value(saved,OP ".x-provisional-price.cents",challenge,"$.payment.cents");
  sql(saved,
    "json_type(?1,'$.x-local-only') = 'true' AND "
    "json_extract(?1,'" OP ".responses.402" MEDIA ".schema.$ref') = '#/components/schemas/Challenge' AND "
    "json_extract(?1,'" OP ".responses.200" MEDIA ".schema.$ref') = '#/components/schemas/Accepted' AND "
    "json_extract(?1,'" OP ".responses.422" MEDIA ".schema.$ref') = '#/components/schemas/Refused' AND "
    "json_extract(?1,'" OP ".responses.409" MEDIA ".schema.$ref') = '#/components/schemas/Repeated'");
  sql(saved,
    "json_extract(?1,'" COMP ".Report.properties.schema.const') = 'petition-check-v1' AND "
    "(SELECT count(*) FROM json_each(?1,'" OP ".responses') "
    "WHERE key IN ('200','400','402','404','405','409','411','413','415','422','431')) = 11 AND "
    "NOT EXISTS (SELECT 1 FROM json_tree(?1) AS t WHERE t.key='$ref' AND "
    "(t.value NOT LIKE '#/components/schemas/%' OR NOT EXISTS "
    "(SELECT 1 FROM json_each(?1,'$.components.schemas') AS s "
    "WHERE '#/components/schemas/' || s.key = t.value)))");
  draft("discovery/llms.txt");
  REQUIRE(!strncmp(saved,"# petition-lang\n",16));
  REQUIRE(strstr(saved,"POST /v1/check") && strstr(saved,"USD 0.05") &&
          strstr(saved,"402") && strstr(saved,"build/langc mcp") &&
          strstr(saved,"check") && strstr(saved,"fmt") && strstr(saved,"local"));
  for (i = 0; i < LENGTH(links); i++) {
    char path[256];
    const char *p = strchr(links[i],'(') + 1;
    size_t n = strlen(p) - 1;
    REQUIRE(strstr(saved,links[i]));
    REQUIRE(n < 200);
    snprintf(path,sizeof path,"discovery/%.*s",(int)n,p);
    REQUIRE(access(path,R_OK) == 0);
  }
}

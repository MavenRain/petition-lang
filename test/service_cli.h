/* Exercise the built program with HTTP bytes. Do not link the handler. */
#include "discovery.h"

typedef enum { DISCOUNT, INDEXED, REFUSED, PATH_FIELD } Guest;
typedef struct {
  const char *key, *payment;
  Guest guest;
  unsigned status;
  const char *decision, *error;
} Use;

static const char *const guests[] = {
  "examples/skill/discount.lang", "test/tools/indexed.lang", "test/tools/refuse.lang"
};

/* S11-local-v1. Preserve the order and use a single provider session. */
static const Use workload[] = {
  {"a",NULL,DISCOUNT,402,"required","payment_required"},
  {"a","sim-deny",DISCOUNT,402,"declined","payment_declined"},
  {"a","sim-low",DISCOUNT,402,"declined","payment_declined"},
  {"a","sim-eur",DISCOUNT,402,"declined","payment_declined"},
  {"a","sim-unknown",DISCOUNT,402,"declined","payment_declined"},
  {"a","sim-01",PATH_FIELD,400,"skipped","bad_arguments"},
  {"a","sim-01",DISCOUNT,200,"captured",NULL},
  {"a","sim-01",DISCOUNT,409,"repeated","already_used"},
  {"a","sim-02",INDEXED,409,"repeated","already_used"},
  {"b","sim-01",INDEXED,409,"repeated","already_used"},
  {"b","sim-02",REFUSED,422,"released",NULL},
  {"b","sim-02",INDEXED,200,"captured",NULL},
  {"c","sim-03",DISCOUNT,200,"captured",NULL}
};

#define POST_LINE "POST /v1/check HTTP/1.1\r\n"
#define LOCAL_HOST "Host: localhost\r\n"
#define JSON_TYPE "Content-Type: application/json\r\n"
#define KEY "Idempotency-Key: a\r\n"
#define TENDER "X-Test-Payment: sim-01\r\n"
#define HEADERS POST_LINE LOCAL_HOST JSON_TYPE KEY
#define EMPTY_GUEST "{\"source\":\"\"}"

static char reference[3][8192], body[16384];
static size_t http_size, cursor;
static unsigned http_replies;

static void push_bytes(const char *data, size_t n) {
  REQUIRE(n <= sizeof wire - http_size);
  memcpy(wire + http_size,data,n);
  http_size += n;
}

static void push(const char *s) { push_bytes(s,strlen(s)); }

static void with_body(const char *data, size_t n) {
  char length[80];
  snprintf(length,sizeof length,"Content-Length: %zu\r\n\r\n",n);
  push(length);
  push_bytes(data,n);
}

static void guest_request(const Use *u) {
  sqlite3_stmt *q = NULL;
  size_t n;
  push(POST_LINE LOCAL_HOST JSON_TYPE "Idempotency-Key: ");
  push(u->key);
  push("\r\n");
  if (u->payment) {
    push("X-Test-Payment: ");
    push(u->payment);
    push("\r\n");
  }
  if (u->guest == PATH_FIELD) {
    const char *bad = "{\"path\":\"test/tools/indexed.lang\"}";
    with_body(bad,strlen(bad));
    return;
  }
  n = read_all(fopen(guests[u->guest],"rb"),source,sizeof source);
  REQUIRE(sqlite3_prepare_v2(reader,"SELECT json_object('source',?1)",-1,&q,NULL) == SQLITE_OK);
  REQUIRE(sqlite3_bind_text(q,1,source,(int)n,SQLITE_STATIC) == SQLITE_OK);
  REQUIRE(sqlite3_step(q) == SQLITE_ROW && sqlite3_column_type(q,0) == SQLITE_TEXT);
  with_body((const char *)sqlite3_column_text(q,0),(size_t)sqlite3_column_bytes(q,0));
  REQUIRE(sqlite3_finalize(q) == SQLITE_OK);
}

static void http_session(unsigned attempts, unsigned requests, unsigned paid) {
  char *args[] = {CLI,"http","--test-provider",NULL};
  char condition[512];
  run(0,args,wire,http_size);
  REQUIRE(strlen(output) == used);
  REQUIRE(errors[0] && strchr(errors,'\n') == errors + strlen(errors) - 1);
  snprintf(condition,sizeof condition,
    "json_extract(?1,'$.schema') = 'petition-usage-v1' AND "
    "json_extract(?1,'$.provider') = 'local-test' AND json_type(?1,'$.simulated') = 'true' "
    "AND json_extract(?1,'$.attempts') = %u AND json_extract(?1,'$.requests') = %u "
    "AND json_extract(?1,'$.completed_paid_uses') = %u",attempts,requests,paid);
  sql(errors,condition);
  cursor = http_size = 0;
}

/* Parse each response separately. Do not let a trailing reply fill a short body. */
static void http_reply(unsigned status, const char *decision, const char *id,
                       const char *error, const char *report, int close_after) {
  const char *begin = output + cursor, *end = strstr(begin,"\r\n\r\n");
  const char *len;
  char *after, condition[1024], digits[64];
  unsigned long size;
  int n = snprintf(digits,sizeof digits,"HTTP/1.1 %u ",status);
  REQUIRE(end && n > 0 && !strncmp(begin,digits,(size_t)n));
  REQUIRE(strstr(begin,"\r\nContent-Type: application/json\r\n") &&
          strstr(begin,"\r\nContent-Type: application/json\r\n") < end);
  REQUIRE(strstr(begin,"\r\nCache-Control: no-store\r\n") &&
          strstr(begin,"\r\nCache-Control: no-store\r\n") < end);
  len = strstr(begin,"\r\nConnection: close\r\n");
  REQUIRE(!!(len && len < end) == close_after);
  len = strstr(begin,"\r\nAllow: POST\r\n");
  REQUIRE(!!(len && len < end) == (status == 405));
  len = strstr(begin,"\r\nContent-Length: ");
  REQUIRE(len && len < end);
  len += strlen("\r\nContent-Length: ");
  size = strtoul(len,&after,10);
  REQUIRE(len != after && !strncmp(after,"\r\n",2) && size && size < sizeof body);
  cursor = (size_t)(end + 4 - output);
  REQUIRE(size <= used - cursor);
  memcpy(body,output+cursor,size);
  body[size] = 0;
  cursor += size;
  REQUIRE(strlen(body) == size);
  sql(body,
    "json_extract(?1,'$.payment.currency') = 'USD' AND "
    "json_extract(?1,'$.payment.price') = '0.05' AND "
    "json_type(?1,'$.payment.cents') = 'integer' AND json_extract(?1,'$.payment.cents') = 5 AND "
    "json_type(?1,'$.payment.simulated') = 'true' AND "
    "json_extract(?1,'$.payment.provider') = 'local-test' AND "
    "(SELECT count(*) FROM json_each(?1)) = 2 AND "
    "(SELECT count(*) FROM json_each(?1,'$.payment')) = 7");
  snprintf(condition,sizeof condition,
    "json_extract(?1,'$.payment.decision') = '%s' AND "
    "json_type(?1,'$.payment.id') = '%s' AND json_extract(?1,'$.payment.id') IS %s%s%s",
    decision,id ? "text" : "null",id ? "'" : "",id ? id : "NULL",id ? "'" : "");
  sql(body,condition);
  if (error) {
    snprintf(condition,sizeof condition,
      "json_extract(?1,'$.error') = '%s' AND json_type(?1,'$.result') IS NULL",error);
    sql(body,condition);
    REQUIRE(!report);
  } else {
    REQUIRE(status == 200 || status == 422);
    sql(body,status == 200 ? "json_type(?1,'$.result.ok') = 'true'" :
                             "json_type(?1,'$.result.ok') = 'false'");
    REQUIRE(report && strstr(body,report));
  }
  http_replies++;
}

static void oracle(Guest g, int code, const char *condition) {
  RUN(code,"check","--json",(char *)guests[g]);
  sql(output,condition);
  REQUIRE(used > 1 && used < sizeof reference[g] && output[used-1] == '\n');
  memcpy(reference[g],output,used-1);
  reference[g][used-1] = 0;
}

static void measure(int emit) {
  size_t i;
  unsigned completed = 0;
  task = "S11-local-v1";
  oracle(DISCOUNT,0,"json_type(?1,'$.ok') = 'true' AND json_extract(?1,'$.profile') = 'kit'");
  oracle(INDEXED,0,"json_type(?1,'$.ok') = 'true' AND json_extract(?1,'$.counts.laws_discharged') = 3");
  oracle(REFUSED,1,"json_extract(?1,'$.diagnostics[0].code') = 'K_ENDPOINT' AND "
                   "json_extract(?1,'$.counts.laws_discharged') = 1");
  for (i = 0; i < LENGTH(workload); i++) guest_request(&workload[i]);
  REQUIRE(LENGTH(workload) == 13);
  http_session(13,13,3);
  for (i = 0; i < LENGTH(workload); i++) {
    const Use *u = &workload[i];
    const char *id = u->payment;
    if (u->guest == PATH_FIELD || (id && !strcmp(id,"sim-unknown"))) id = NULL;
    http_reply(u->status,u->decision,id,u->error,u->error ? NULL : reference[u->guest],0);
    if (i == 0) strcpy(challenge,body);
    if (i == 6) strcpy(accepted,body);
    if (u->status == 200) {
      sql(body,"json_extract(?1,'$.payment.decision') = 'captured' AND "
               "json_type(?1,'$.result.ok') = 'true'");
      completed++;
    }
    if (emit) printf("%2zu %s %-11s %-29s %u %-8s %s\n",i+1,u->key,
                     u->payment ? u->payment : "-",
                     u->guest == PATH_FIELD ? "path object" : guests[u->guest],
                     u->status,u->decision,u->error ? u->error : "petition-check-v1");
  }
  REQUIRE(completed == 3 && cursor == used);
  if (emit) printf("S11-local-v1 %s",errors);
}

static void bad_frame(const char *s, unsigned status, const char *error, unsigned count) {
  push(s);
  http_session(1,count,0);
  http_reply(status,"skipped",NULL,error,NULL,1);
  REQUIRE(cursor == used);
}

static void reject_body(const char *headers, const char *payload, unsigned status,
                        const char *error, unsigned count) {
  push(headers);
  with_body(payload,strlen(payload));
  guest_request(&workload[6]);
  http_session(2,count+1,1);
  http_reply(status,"skipped",NULL,error,NULL,0);
  http_reply(200,"captured","sim-01",NULL,reference[DISCOUNT],0);
  REQUIRE(cursor == used);
}

static void controls(void) {
  static const char *const invalid[] = {
    "", "null", "[]", "{}", "{\"source\":42}", "{\"source\":\"\",\"paid\":true}",
    "{\"source\":\"\",\"price\":\"0.05\"}", "{\"source\":\"\",\"\\u0073ource\":\"\"}",
    "{\"source\\u0000\":\"\"}", "{\"source\":\"\\ud800\"}", "{\"source\":\"\xff\"}",
    "{\"source\":\"\"}true", "{\"source\":\"\",\"path\":\"a.lang\"}"
  };
  size_t i;
  task = "service controls";
  RUN(2,"http");
  REQUIRE(!used && strstr(errors,"http --test-provider"));
  RUN(2,"http","--test-provider","extra");
  REQUIRE(!used && strstr(errors,"usage:"));
  http_session(0,0,0);
  REQUIRE(used == 0);
  bad_frame("POST /v1/check HTTP/1.1\n\n",400,"bad_frame",0);
  bad_frame("POST /v1/check HTTP/1.0\r\n\r\n",400,"bad_frame",0);
  bad_frame(HEADERS,400,"bad_frame",1);
  bad_frame(HEADERS "\r\n",411,"length_required",1);
  bad_frame(HEADERS "Content-Length: 5\r\n\r\nabc",400,"bad_frame",1);
  bad_frame(HEADERS "Content-Length: -1\r\n\r\n",400,"bad_frame",1);
  bad_frame(HEADERS "Content-Length: 00\r\n\r\n",400,"bad_frame",1);
  bad_frame(HEADERS "Content-Length: 0\r\ncontent-length: 0\r\n\r\n",400,"bad_frame",1);
  bad_frame(HEADERS "Transfer-Encoding: chunked\r\nContent-Length: 0\r\n\r\n",400,"bad_frame",1);
  bad_frame(HEADERS "Host: localhost\r\n\r\n",400,"bad_frame",1);
  bad_frame(POST_LINE JSON_TYPE KEY "Content-Length: 0\r\n\r\n",400,"bad_frame",1);
  bad_frame(HEADERS TENDER "x-test-payment: sim-02\r\n\r\n",400,"bad_frame",1);
  bad_frame(HEADERS KEY "\r\n",400,"bad_frame",1);
  bad_frame(HEADERS "X-Extra: ignored\r\n\r\n",400,"bad_frame",1);
  bad_frame(HEADERS "Content-Type: application/json\r\n\r\n",400,"bad_frame",1);
  bad_frame(HEADERS "Content-Length: 1x\r\n\r\n",400,"bad_frame",1);
  bad_frame(HEADERS " Content-Length: 0\r\n\r\n",400,"bad_frame",1);
  bad_frame(HEADERS "Content-Length: 2097153\r\n\r\n",413,"body_too_large",1);
  bad_frame(HEADERS "Content-Length: 18446744073709551616\r\n\r\n",413,"body_too_large",1);
  push(HEADERS TENDER);
  push_bytes("Content-Length: 0\0x\r\n\r\n",sizeof("Content-Length: 0\0x\r\n\r\n")-1);
  guest_request(&workload[6]);
  http_session(1,1,0);
  http_reply(400,"skipped",NULL,"bad_frame",NULL,1);
  REQUIRE(cursor == used);
  reject_body("POST /v1/fmt HTTP/1.1\r\n" LOCAL_HOST JSON_TYPE KEY TENDER,
              EMPTY_GUEST,404,"route",0);
  reject_body("GET /v1/check HTTP/1.1\r\n" LOCAL_HOST JSON_TYPE KEY TENDER,
              EMPTY_GUEST,405,"method",0);
  reject_body(POST_LINE LOCAL_HOST KEY TENDER "Content-Type: text/plain\r\n",
              EMPTY_GUEST,415,"media_type",1);
  reject_body(POST_LINE LOCAL_HOST JSON_TYPE TENDER,EMPTY_GUEST,400,"key_required",1);
  reject_body(POST_LINE LOCAL_HOST JSON_TYPE "Idempotency-Key: a b\r\n" TENDER,
              EMPTY_GUEST,400,"bad_key",1);
  reject_body(HEADERS "X-Test-Payment: sim-01 x\r\n",EMPTY_GUEST,400,"bad_payment",1);
  for (i = 0; i < LENGTH(invalid); i++)
    reject_body(HEADERS TENDER,invalid[i],400,"bad_arguments",1);
}

#define ID64 "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-"

static void http_limits(void) {
  static const char zero[] =
    "{\"schema\":\"petition-check-v1\",\"ok\":true,\"profile\":\"kit\","
    "\"counts\":{\"parsed\":0,\"typed\":0,\"laws_discharged\":0},\"diagnostics\":[]}";
  static const char tail[] = "\r\n" JSON_TYPE KEY TENDER "Content-Length: 2097152\r\n\r\n";
  const char *prefix = "{\"source\":\"";
  size_t i, n = strlen(prefix);
  task = "service limits";
  memset(source,' ',MIB);
  push(POST_LINE "Host: localhost");
  push_bytes(source,4096 - http_size - strlen(tail));
  push(tail);
  REQUIRE(http_size == 4096);
  push(prefix);
  push_bytes(source,MIB);
  push("\"}");
  push_bytes(source,2*MIB + 4096 - http_size);
  http_session(1,1,1);
  http_reply(200,"captured","sim-01",NULL,zero,0);
  REQUIRE(cursor == used);
  push(POST_LINE "Host: localhost");
  push_bytes(source,4097 - http_size - strlen(tail));
  bad_frame(tail,431,"headers_too_large",1);
  memcpy(saved,prefix,n);
  memset(saved+n,' ',MIB+1);
  strcpy(saved+n+MIB+1,"\"}");
  reject_body(HEADERS TENDER,saved,413,"source_too_large",1);
  /* The limit is in decoded bytes. Use two-byte characters and a space. */
  for (i = 0; i < MIB; i += 2) {
    saved[n+i] = (char)0xc3;
    saved[n+i+1] = (char)0xa9;
  }
  reject_body(HEADERS TENDER,saved,413,"source_too_large",1);
  push(POST_LINE LOCAL_HOST JSON_TYPE "Idempotency-Key: " ID64 "\r\n" TENDER);
  with_body(EMPTY_GUEST,strlen(EMPTY_GUEST));
  push(POST_LINE LOCAL_HOST JSON_TYPE "Idempotency-Key: " ID64 "\r\n"
       "X-Test-Payment: sim-02\r\n");
  with_body(EMPTY_GUEST,strlen(EMPTY_GUEST));
  push(POST_LINE LOCAL_HOST JSON_TYPE "Idempotency-Key: " ID64 "a\r\n" TENDER);
  with_body(EMPTY_GUEST,strlen(EMPTY_GUEST));
  push(HEADERS "X-Test-Payment: " ID64 "a\r\n");
  with_body(EMPTY_GUEST,strlen(EMPTY_GUEST));
  push(HEADERS "X-Test-Payment: " ID64 "\r\n");
  with_body(EMPTY_GUEST,strlen(EMPTY_GUEST));
  http_session(5,5,1);
  http_reply(200,"captured","sim-01",NULL,zero,0);
  http_reply(409,"repeated","sim-02","already_used",NULL,0);
  http_reply(400,"skipped",NULL,"bad_key",NULL,0);
  http_reply(400,"skipped",NULL,"bad_payment",NULL,0);
  http_reply(402,"declined",NULL,"payment_declined",NULL,0);
  REQUIRE(cursor == used);
  push("POST /v1/check HTTP/1.1\r\nhost: localhost\r\ncontent-type: APPLICATION/JSON\r\n"
       "idempotency-key: retry\r\nx-test-payment: sim-01\r\n");
  with_body(EMPTY_GUEST,strlen(EMPTY_GUEST));
  http_session(1,1,1);
  http_reply(200,"captured","sim-01",NULL,zero,0);
  REQUIRE(cursor == used);
}

/* Replay the guide, including its decimal length, with CRLF on the wire. */
static void guide_frame(const char *p, int tender) {
  const char *next, *end;
  for (;;) {
    next = strchr(p,'\n');
    REQUIRE(next);
    if (p == next) break;
    push_bytes(p,(size_t)(next - p));
    push("\r\n");
    p = next+1;
  }
  if (tender) push(TENDER);
  push("\r\n");
  p = next+1;
  end = strstr(p,"\n```");
  REQUIRE(end);
  push_bytes(p,(size_t)(end - p));
}

static const char *example_body(const char *p, const char *actual) {
  const char *start = strstr(p,"```json\n");
  size_t n = strlen(actual);
  REQUIRE(start);
  start += strlen("```json\n");
  REQUIRE(!strncmp(start,actual,n) && !strncmp(start+n,"```",3));
  return start+n+3;
}

static void guide(void) {
  const char *p;
  draft("docs/SERVICE.md");
  p = strstr(saved,"```http\n");
  REQUIRE(p);
  p += strlen("```http\n");
  guide_frame(p,0);
  guide_frame(p,1);
  guide_frame(p,1);
  http_session(3,3,1);
  http_reply(402,"required",NULL,"payment_required",NULL,0);
  p = example_body(p,body);
  http_reply(200,"captured","sim-01",NULL,
             "{\"schema\":\"petition-check-v1\",\"ok\":true,\"profile\":\"kit\","
             "\"counts\":{\"parsed\":1,\"typed\":1,\"laws_discharged\":0},"
             "\"diagnostics\":[]}",0);
  p = example_body(p,body);
  http_reply(409,"repeated","sim-01","already_used",NULL,0);
  REQUIRE(cursor == used);
  example_body(p,errors);
}

static int service_mode(int argc, char **argv) {
  size_t i;
  if (argc != 2) return 2;
  REQUIRE(sqlite3_open(":memory:",&reader) == SQLITE_OK);
  if (!strcmp(argv[1],"--requests")) {
    for (i = 0; i < LENGTH(workload); i++) guest_request(&workload[i]);
    REQUIRE(fwrite(wire,1,http_size,stdout) == http_size && !fflush(stdout));
  } else if (!strcmp(argv[1],"--measure")) {
    measure(1);
  } else if (!strcmp(argv[1],"--service")) {
    measure(0);
    controls();
    http_limits();
    discovery();
    guide();
    printf("service: %u CLI runs, %u HTTP replies, %u MCP frames, %u checks, 0 failures\n",
           calls,http_replies,frames,checks);
  } else return 2;
  REQUIRE(sqlite3_close(reader) == SQLITE_OK);
  return 0;
}

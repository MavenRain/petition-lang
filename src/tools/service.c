/* One local source check. This provider recognizes only fixed test offers. */
#include <limits.h>
#include <stdlib.h>
#include "tools/http.h"

typedef struct {
  const char *currency;
  unsigned cents;
} Price;

typedef struct {
  const char *id;
  Price price;
  int approved;
} Offer;

static const Price price = {"USD",5};
static const Offer offers[] = {
  {"sim-01",{"USD",5},1}, {"sim-02",{"USD",5},1}, {"sim-03",{"USD",5},1},
  {"sim-deny",{"USD",5},0}, {"sim-low",{"USD",4},1}, {"sim-eur",{"EUR",5},1}
};
#define OFFERS (sizeof offers / sizeof offers[0])

typedef struct {
  char used[OFFERS][HTTP_ID_LIMIT+1];
  unsigned long long attempts, requests, completed;
  HttpRequest request;
  Json nodes[REQUEST_NODES];
} LocalSession;

typedef struct {
  unsigned status;
  const char *error, *decision;
  const Offer *offer;
  GuestReply guest;
} Response;

/* The index of an offer selects its only receipt slot. An empty slot is
   available. A key in any slot has already paid for one completed check. */
static const Offer *lookup(const char *id) {
  size_t i;
  for (i = 0; i < OFFERS; i++) if (!strcmp(id,offers[i].id)) return &offers[i];
  return NULL;
}

static void refuse(Response *reply, unsigned status, const char *decision,
                   const char *error) {
  reply->status = status;
  reply->decision = decision;
  reply->error = error;
}

static int authorize(const LocalSession *session, Response *reply) {
  const HttpRequest *r = &session->request;
  const Offer *offer;
  size_t i;
  if (!r->payment) {
    refuse(reply,402,"required","payment_required");
    return 0;
  }
  reply->offer = offer = lookup(r->payment);
  if (!offer || !offer->approved || offer->price.cents != price.cents ||
      strcmp(offer->price.currency,price.currency)) {
    refuse(reply,402,"declined","payment_declined");
    return 0;
  }
  for (i = 0; i < OFFERS; i++) {
    if (session->used[i][0] && (offer == &offers[i] || !strcmp(session->used[i],r->key))) {
      refuse(reply,409,"repeated","already_used");
      return 0;
    }
  }
  return 1;
}

static void check_request(LocalSession *session, Response *reply) {
  HttpRequest *r = &session->request;
  const Json *root = request_json(r->body,r->size,session->nodes);
  const Json *src = member(root,"source");
  Arena arena;
  Diag diag;
  int status;
  if (!src || src->kind != STRING || root->first != src || src->next) {
    refuse(reply,400,"skipped","bad_arguments");
    return;
  }
  if (src->text.size > SOURCE_MAX_BYTES) {
    refuse(reply,413,"skipped","source_too_large");
    return;
  }
  if (!authorize(session,reply)) return;
  arena_init(&arena,GUEST_ARENA_LIMIT);
  diag_init(&diag);
  status = guest_reply(&arena,"<http>",src->text.data,src->text.size,0,&diag,&reply->guest);
  arena_release(&arena);
  /* The check report is in GuestReply itself. No arena pointer is kept. */
  reply->status = status ? 422 : 200;
  reply->decision = status ? "released" : "captured";
}

static const char *reason(unsigned status) {
  switch (status) {
    case 200: return "OK";
    case 400: return "Bad Request";
    case 402: return "Payment Required";
    case 404: return "Not Found";
    case 405: return "Method Not Allowed";
    case 409: return "Conflict";
    case 411: return "Length Required";
    case 413: return "Content Too Large";
    case 415: return "Unsupported Media Type";
    case 422: return "Unprocessable Content";
    case 431: return "Request Header Fields Too Large";
  }
  return NULL;
}

static int respond(FILE *out, const Response *reply, int close_after) {
  char amount[32], data[sizeof reply->guest.report + 512];
  Buffer b = {data,0,sizeof data,0};
  const char *phrase = reason(reply->status);
  if (!phrase) return 0;
  snprintf(amount,sizeof amount,"%u.%02u",price.cents/100,price.cents%100);
  append_text(&b,"{\"payment\":{\"provider\":\"local-test\",\"simulated\":true,\"decision\":");
  json_text(&b,reply->decision);
  append_text(&b,",\"currency\":");
  json_text(&b,price.currency);
  append_text(&b,",\"price\":");
  json_text(&b,amount);
  append_text(&b,",\"cents\":");
  append_number(&b,price.cents);
  append_text(&b,",\"id\":");
  if (reply->offer) json_text(&b,reply->offer->id);
  else append_text(&b,"null");
  if (reply->error) {
    append_text(&b,"},\"error\":");
    json_text(&b,reply->error);
  } else {
    const GuestReply *g = &reply->guest;
    if (!g->size || g->data[g->size-1] != '\n') return 0;
    append_text(&b,"},\"result\":");
    append_bytes(&b,g->data,g->size-1);
  }
  append_text(&b,"}\n");
  if (b.failed) return 0;
  return fprintf(out,"HTTP/1.1 %u %s\r\nContent-Type: application/json\r\n"
                 "Cache-Control: no-store\r\n%s%sContent-Length: %zu\r\n\r\n",
                 reply->status,phrase,close_after ? "Connection: close\r\n" : "",
                 reply->status == 405 ? "Allow: POST\r\n" : "",b.used) > 0 &&
         fwrite(data,1,b.used,out) == b.used && !fflush(out);
}

static int serve(LocalSession *s, FILE *in, FILE *out, FILE *usage) {
  for (;;) {
    Response reply = {0};
    HttpFault fault;
    int next = read_http(in,&s->request,&fault);
    if (next < 0) return 2;
    if (next == 0) break;
    if (s->attempts == ULLONG_MAX) return 2;
    s->attempts++;
    if (s->request.is_check) s->requests++;
    if (fault.status) refuse(&reply,fault.status,"skipped",fault.error);
    else check_request(s,&reply);
    if (!respond(out,&reply,s->request.close_after)) return 2;
    if (reply.status == 200) {
      /* Only a full flushed reply can consume a key and a test ID. */
      strcpy(s->used[reply.offer-offers],s->request.key);
      s->completed++;
    }
    if (s->request.close_after) break;
  }
  if (fprintf(usage,"{\"schema\":\"petition-usage-v1\",\"provider\":\"local-test\","
              "\"simulated\":true,\"attempts\":%llu,\"requests\":%llu,"
              "\"completed_paid_uses\":%llu}\n",s->attempts,s->requests,s->completed) < 0 ||
      fflush(usage)) return 2;
  return 0;
}

int http_test_stdio(FILE *in, FILE *out, FILE *usage) {
  LocalSession *session = calloc(1,sizeof *session);
  int status;
  if (!session) return 2;
  status = serve(session,in,out,usage);
  free(session);
  return status;
}

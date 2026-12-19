/* No sockets. Only the framed test stream described in docs/SERVICE.md. */
#include "tools/http.h"

typedef struct {
  const char *host, *length, *type, *key, *payment;
  int post, path;
} Fields;

static int ascii_equal(const char *p, const char *lower) {
  for (; *p && *lower; p++,lower++) {
    int c = *p;
    if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
    if (c != *lower) return 0;
  }
  return !*p && !*lower;
}

static int identifier(const char *p) {
  size_t n = 0;
  while (*p) {
    int c = *p++;
    if (!(c >= 'a' && c <= 'z') && !(c >= 'A' && c <= 'Z') &&
        !(c >= '0' && c <= '9') && c != '_' && c != '-') return 0;
    if (++n > HTTP_ID_LIMIT) return 0;
  }
  return n != 0;
}

static int start_line(Fields *f, char *line) {
  char *path = strchr(line,' '), *version, *p;
  if (!path || path == line) return 0;
  *path++ = 0;
  for (p = line; *p; p++) if (*p < 'A' || *p > 'Z') return 0;
  version = strchr(path,' ');
  if (!version || *path != '/' || strcmp(version," HTTP/1.1")) return 0;
  *version = 0;
  f->post = !strcmp(line,"POST");
  f->path = !strcmp(path,"/v1/check");
  return 1;
}

static int field(Fields *f, char *line) {
  const char **target;
  char *value = strchr(line,':'), *end;
  if (!value) return 0;
  *value++ = 0;
  if (ascii_equal(line,"host")) target = &f->host;
  else if (ascii_equal(line,"content-length")) target = &f->length;
  else if (ascii_equal(line,"content-type")) target = &f->type;
  else if (ascii_equal(line,"idempotency-key")) target = &f->key;
  else if (ascii_equal(line,"x-test-payment")) target = &f->payment;
  else return 0;
  if (*target) return 0;
  while (*value == ' ') value++;
  end = value + strlen(value);
  while (end > value && end[-1] == ' ') *--end = 0;
  *target = value;
  return 1;
}

static int reject(HttpFault *fault, unsigned status, const char *code) {
  fault->status = status;
  fault->error = code;
  return 1;
}

/* Count the CR and LF bytes, including the CRLF that ends the headers. */
static int headers(FILE *in, HttpRequest *r, Fields *f, HttpFault *fault) {
  size_t i, begin = 0;
  for (i = 0; i < sizeof r->headers; i++) {
    int c = fgetc(in);
    char *line;
    if (c == EOF) {
      if (ferror(in)) return -1;
      return i ? reject(fault,400,"bad_frame") : 0;
    }
    if (i > begin && r->headers[i-1] == '\r' && c != '\n')
      return reject(fault,400,"bad_frame");
    if (c != '\n') {
      if (c != '\r' && (c < 32 || c > 126)) return reject(fault,400,"bad_frame");
      r->headers[i] = (char)c;
      continue;
    }
    if (i == begin || r->headers[i-1] != '\r') return reject(fault,400,"bad_frame");
    r->headers[i-1] = 0;
    line = r->headers + begin;
    if (!begin) {
      if (!start_line(f,line)) return reject(fault,400,"bad_frame");
      r->is_check = f->post && f->path;
    } else if (!*line) return 1;
    else if (!field(f,line)) return reject(fault,400,"bad_frame");
    begin = i+1;
  }
  return reject(fault,431,"headers_too_large");
}

int read_http(FILE *in, HttpRequest *r, HttpFault *fault) {
  Fields f = {0};
  const char *p;
  int status;
  r->size = 0;
  r->is_check = 0;
  r->close_after = 1;
  r->key = r->payment = NULL;
  fault->status = 0;
  fault->error = NULL;
  status = headers(in,r,&f,fault);
  if (status != 1 || fault->status) return status;
  if (!f.host || !ascii_equal(f.host,"localhost")) return reject(fault,400,"bad_frame");
  if (!f.length) return reject(fault,411,"length_required");
  if (!*f.length || (*f.length == '0' && f.length[1])) return reject(fault,400,"bad_frame");
  for (p = f.length; *p; p++) {
    if (*p < '0' || *p > '9') return reject(fault,400,"bad_frame");
    r->size = 10 * r->size + (size_t)(*p - '0');
    if (r->size > sizeof r->body) return reject(fault,413,"body_too_large");
  }
  if (fread(r->body,1,r->size,in) != r->size)
    return ferror(in) ? -1 : reject(fault,400,"bad_frame");
  r->close_after = 0;
  if (!f.path) return reject(fault,404,"route");
  if (!f.post) return reject(fault,405,"method");
  if (!f.type || !ascii_equal(f.type,"application/json")) return reject(fault,415,"media_type");
  if (!f.key) return reject(fault,400,"key_required");
  if (!identifier(f.key)) return reject(fault,400,"bad_key");
  if (f.payment && !identifier(f.payment)) return reject(fault,400,"bad_payment");
  r->key = f.key;
  r->payment = f.payment;
  return 1;
}

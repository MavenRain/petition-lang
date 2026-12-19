#include "tools/internal.h"

void append_bytes(Buffer *out, const char *p, size_t n) {
  if (out->failed || n > out->cap - out->used) {
    out->failed = 1;
    return;
  }
  if (n) memcpy(out->data + out->used, p, n);
  out->used += n;
}

void append_text(Buffer *out, const char *s) {
  append_bytes(out, s, strlen(s));
}

void append_number(Buffer *out, uint64_t n) {
  char digits[20];
  size_t at = sizeof digits;
  do {
    digits[--at] = (char)('0' + n % 10);
    n /= 10;
  } while (n);
  append_bytes(out, digits+at, sizeof digits-at);
}

/* Reject overlong encodings, surrogates and values above U+10FFFF. */
size_t utf8_width(const unsigned char *s, size_t n) {
  size_t i, count;
  if (!n) return 0;
  if (*s < 0x80) return 1;
  if (*s < 0xc2 || *s > 0xf4) return 0;
  count = *s < 0xe0 ? 2 : *s < 0xf0 ? 3 : 4;
  if (count > n) return 0;
  for (i = 1; i < count; i++) if ((s[i] & 0xc0) != 0x80) return 0;
  if ((*s == 0xe0 && s[1] < 0xa0) || (*s == 0xed && s[1] >= 0xa0) ||
      (*s == 0xf0 && s[1] < 0x90) || (*s == 0xf4 && s[1] >= 0x90)) return 0;
  return count;
}

void json_quote(Buffer *out, const char *s, size_t n) {
  static const char hex[] = "0123456789abcdef";
  size_t i = 0;
  append_text(out,"\"");
  while (i < n && !out->failed) {
    unsigned char c = (unsigned char)s[i];
    size_t width = utf8_width((const unsigned char *)s+i,n-i);
    if (c < 32 || !width) {
      char escape[6] = {'\\','u','0','0',hex[c >> 4],hex[c & 15]};
      append_bytes(out,escape,sizeof escape);
      i++;
    } else {
      if (c == '"' || c == '\\') append_text(out,"\\");
      append_bytes(out,s+i,width);
      i += width;
    }
  }
  append_text(out,"\"");
}

void json_text(Buffer *out, const char *s) {
  json_quote(out,s,strlen(s));
}

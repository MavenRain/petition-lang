/* Independent checks of the bounded byte interface. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "kernel/url.h"

#define HOST "https://github.com/"
static const char *const suffix[] = {"", "/issues", "/discussions", "/pulls"};
static unsigned checks;

static void require(int ok, const char *what) {
  checks++;
  if (!ok) {
    fprintf(stderr, "link failure: %s at check %u\n", what, checks);
    exit(1);
  }
}

static int alnum_ascii(unsigned b) {
  return (b >= 65 && b <= 90) || (b >= 97 && b <= 122) || (b >= 48 && b <= 57);
}

static UrlError base(const void *text, size_t size) {
  Repository r;
  return url_parse(text, size, URL_BASE, NULL, &r);
}

static void alphabet(void) {
  unsigned char owner[] = HOST "aXb/r", repo[] = HOST "x/aXb";
  unsigned char input[] = HOST "a/r/discussions";
  unsigned char short_input[] = HOST "a/r";
  unsigned i, c;
  Repository r, out;
  require(url_parse(short_input, sizeof short_input-1, URL_BASE, NULL, &r) == URL_OK, "base");
  for (c = 0; c < 256; c++) {
    owner[20] = (unsigned char)c;
    repo[22] = (unsigned char)c;
    require((base(owner, sizeof owner-1) == URL_OK) == (alnum_ascii(c) || c == '-'),
            "internal owner byte");
    require((base(repo, sizeof repo-1) == URL_OK) ==
            (alnum_ascii(c) || c == '-' || c == '_' || c == '.'), "repository byte");
    short_input[19] = (unsigned char)c;
    require((base(short_input, sizeof short_input-1) == URL_OK) == alnum_ascii(c), "one-byte owner");
    short_input[19] = 'a';
    short_input[21] = (unsigned char)c;
    require((base(short_input, sizeof short_input-1) == URL_OK) ==
            (alnum_ascii(c) || c == '-' || c == '_'), "one-byte repository");
    short_input[21] = 'r';
    for (i = 0; i < sizeof input-1; i++) {
      unsigned char saved = input[i];
      if (i == 19 || i == 21) continue;
      input[i] = (unsigned char)c;
      require((url_parse(input, sizeof input-1, URL_DISCUSSIONS, &r, &out) == URL_OK)
              == (c == saved), "exact prefix, separator and suffix");
      input[i] = saved;
    }
  }
  require(base(NULL, SIZE_MAX) == URL_TOO_LONG, "length first for a codebase");
  require(url_parse(NULL, SIZE_MAX, URL_PULLS, &r, &out) == URL_TOO_LONG, "length first for a collection");
  puts("S5 bytes: 256 choices at each of 36 sites");
}

static void grammar(void) {
  static const struct { const char *text; UrlError error; } bad[] = {
    {"", URL_BAD_PREFIX}, {"http://github.com/a/r", URL_BAD_PREFIX},
    {"https://github.com", URL_BAD_PREFIX}, {"https://GITHUB.com/a/r", URL_BAD_PREFIX},
    {"https://github.com.example/a/r", URL_BAD_PREFIX},
    {"https://u:p@github.com/a/r", URL_BAD_PREFIX}, {"https://github.com:443/a/r", URL_BAD_PREFIX},
    {" https://github.com/a/r", URL_BAD_PREFIX}, {"https://github.com@other/a/r", URL_BAD_PREFIX},
    {HOST, URL_BAD_OWNER}, {HOST "/r", URL_BAD_OWNER}, {HOST "owner", URL_BAD_OWNER},
    {HOST "-a/r", URL_BAD_OWNER}, {HOST "a-/r", URL_BAD_OWNER}, {HOST "a--b/r", URL_BAD_OWNER},
    {HOST "a_b/r", URL_BAD_OWNER}, {HOST "a.b/r", URL_BAD_OWNER}, {HOST "a%2Db/r", URL_BAD_OWNER},
    {HOST "a b/r", URL_BAD_OWNER}, {HOST "\xc3\xa9/r", URL_BAD_OWNER},
    {HOST "a/", URL_BAD_REPO}, {HOST "a//r", URL_BAD_REPO}, {HOST "a/.", URL_BAD_REPO},
    {HOST "a/..", URL_BAD_REPO}, {HOST "a/r.git", URL_BAD_REPO}, {HOST "a/..GiT", URL_BAD_REPO},
    {HOST "a/r%2F", URL_BAD_REPO}, {HOST "a/r?x=1", URL_BAD_REPO}, {HOST "a/r#f", URL_BAD_REPO},
    {HOST "a/r ", URL_BAD_REPO}, {HOST "a/r\n", URL_BAD_REPO}, {HOST "a/r\t", URL_BAD_REPO},
    {HOST "a/r\\", URL_BAD_REPO}, {HOST "a/\xc3\xa9", URL_BAD_REPO},
    {HOST "a/r/", URL_BAD_SUFFIX}, {HOST "a/r/x", URL_BAD_SUFFIX}, {HOST "a/r/issues", URL_BAD_SUFFIX}
  };
  static const char *const good[] = {"a/.GitHub", "a/...", "0/..git.", "x-Z-9/._-a.",
      "a/x.gitignore", "b/-.g", "c/.Gi", "d/git", "x-0-z/--", "a/X...Y", "a/repo.git.1"};
  static const char *const extra[] = {"", "/", "/issue", "/Issues", "/issues/", "//issues",
    "/issues/2", "/issues#x", "/issues?a", "/issues ", "/issues%20", "/pulls/1", "/discussions/"};
  char b[200];
  Repository r, x;
  unsigned i, j;
  for (i = 0; i < sizeof bad / sizeof *bad; i++)
    require(base(bad[i].text, strlen(bad[i].text)) == bad[i].error, bad[i].text);
  for (i = 0; i < sizeof good / sizeof *good; i++) {
    int n = snprintf(b, sizeof b, HOST "%s", good[i]);
    require(n > 0 && base(b, (size_t)n) == URL_OK, good[i]);
  }
  for (i = 0; i < 8; i++) {
    int n = snprintf(b, sizeof b, HOST "a/.%c%c%c", i & 1 ? 'G' : 'g', i & 2 ? 'I' : 'i', i & 4 ? 'T' : 't');
    require(base(b, (size_t)n) == URL_BAD_REPO, "whole .git");
    b[21] = 'x';
    require(base(b, (size_t)n) == URL_OK, "non-dot git");
  }
  require(url_parse((const unsigned char *)HOST "a/r", 22, URL_BASE, NULL, &r) == URL_OK, "expected base");
  for (i = 0; i < sizeof extra / sizeof *extra; i++) {
    int n = snprintf(b, sizeof b, HOST "a/r%s", extra[i]);
    require(url_parse((const unsigned char *)b, (size_t)n, URL_ISSUES, &r, &x) == URL_BAD_SUFFIX,
            "malformed collection suffix");
  }
  for (i = 1; i < 4; i++) {
    for (j = 1; j < 4; j++) {
      int n = snprintf(b, sizeof b, HOST "A/R%s", suffix[j]);
      require(url_parse((const unsigned char *)b, (size_t)n, (UrlKind)i, &r, &x) ==
              (i == j ? URL_OK : URL_WRONG_KIND), "kind apart from repository");
    }
    for (j = 0; j < 2; j++) {
      int n = snprintf(b, sizeof b, HOST "%s%s", j ? "A/Fork" : "fork/r", suffix[i]);
      require(url_parse((const unsigned char *)b, (size_t)n, (UrlKind)i, &r, &x) == URL_WRONG_REPO,
              "same suffix, different repository");
    }
  }
}

static void lengths(void) {
  unsigned char input[176], expected[176], output[176];
  unsigned a, b, t, i, layouts = 0;
  Repository r, again;
  for (a = 0; a <= 40; a++) {
    for (b = 0; b <= 101; b++) {
      unsigned end = 20+a+b;
      memcpy(input, HOST, 19);
      memset(input+19, 'A', a);
      input[19+a] = '/';
      memset(input+20+a, 'Z', b);
      memcpy(expected, input, end);
      memset(expected+19, 'a', a);
      memset(expected+20+a, 'z', b);
      if (!a || !b || a == 40 || b == 101) {
        UrlError reason = end > 159 ? URL_TOO_LONG :
                          (!a || a == 40) ? URL_BAD_OWNER : URL_BAD_REPO;
        require(base(input, end) == reason, "component and total bounds");
        continue;
      }
      require(url_parse(input, end, URL_BASE, NULL, &r) == URL_OK, "accepted lengths");
      for (t = 0; t < 4; t++) {
        size_t n = end + strlen(suffix[t]);
        memcpy(input+end, suffix[t], n-end);
        memcpy(expected+end, suffix[t], n-end);
        require(url_parse(input, n, (UrlKind)t, t ? &r : NULL, &again) == URL_OK, "mixed case");
        memset(output, 0xa5, sizeof output);
        require(!url_render(output, n-1, &again, (UrlKind)t), "short destination");
        for (i = 0; i < sizeof output; i++) require(output[i] == 0xa5, "no partial write");
        require(url_render(output, n, &again, (UrlKind)t) == n &&
                !memcmp(output, expected, n) && output[n] == 0xa5, "exact canonical bytes");
        require(url_parse(output, n, (UrlKind)t, t ? &r : NULL, &again) == URL_OK,
                "parse after render");
        require(url_render(output, n, &again, (UrlKind)t) == n &&
                !memcmp(output, expected, n), "idempotent");
        require(url_spell(output, n, &r, (UrlKind)t, input, end, URL_PRESERVE) == n &&
                !memcmp(output, input, n) && output[n] == 0xa5, "keep the full spelling");
        require(url_spell(output, n, &r, (UrlKind)t, input, end, URL_CANONICAL) == n &&
                !memcmp(output, expected, n) && output[n] == 0xa5, "fold only names");
        require(!url_spell(output, n-1, &r, (UrlKind)t, input, end, URL_PRESERVE) &&
                !memcmp(output, expected, n) && output[n] == 0xa5, "no short spelling");
        if (a == 1 && b == 1) require(n == 22+strlen(suffix[t]), "minimum");
        if (a == 39 && b == 100) {
          static const unsigned max[] = {159, 166, 171, 165};
          require(n == max[t], "maximum");
          output[n] = '/';
          require(url_parse(output, n+1, (UrlKind)t, t ? &r : NULL, &again) ==
                  (t == 0 || t == 2 ? URL_TOO_LONG : URL_BAD_SUFFIX), "over maximum");
        }
        layouts++;
      }
    }
  }
  require(layouts == 15600, "length coverage");
  printf("S5 links: %u layouts, %u checks\n", layouts, checks);
}

static void spelling(void) {
  unsigned char b[LINK_LIMIT], base_bytes[] = HOST "X-y/.gitHub";
  const unsigned char other[] = HOST "X-y/.gitHub2";
  Repository r;
  size_t n = sizeof base_bytes-1;
  unsigned i;
  require(url_parse(base_bytes, n, URL_BASE, NULL, &r) == URL_OK, "spelling source");
  memset(b, 0xa5, sizeof b);
  require(!url_spell(b, sizeof b, &r, URL_PULLS, NULL, SIZE_MAX, URL_PRESERVE), "length first");
  require(!url_spell(b, sizeof b, &r, URL_BASE, other, sizeof other-1, URL_CANONICAL), "foreign spelling");
  base_bytes[0] = 'H';
  require(!url_spell(b, sizeof b, &r, URL_ISSUES, base_bytes, n, URL_CANONICAL), "exact prefix");
  for (i = 0; i < sizeof b; i++) require(b[i] == 0xa5, "no partial spelling");
}

int main(void) {
  require(url_prove(), "all grammar premises");
  spelling();
  alphabet();
  grammar();
  lengths();
  return 0;
}

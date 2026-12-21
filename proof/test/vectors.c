/* Public, deterministic fixtures for proof/test/Vectors.lean. */
#include "zk4_internal.h"
#include <stdio.h>

static int emit(const uint8_t *bytes, unsigned n) {
  unsigned i;
  if (putchar('"') == EOF) return 0;
  for (i = 0; i < n; i++)
    if (printf("%02x", (unsigned)bytes[i]) != 2) return 0;
  return puts("\"") != EOF;
}

static int vectors(const uint8_t seed[ZK4_SEED]) {
  static const unsigned widths[] = {Z_WIDTH + 2*Z4_LANES, Z4_MAX_COLS};
  uint8_t bytes[Z4_PAD], record[Z4_RECORD];
  Z4Key key;
  ZPoint point;
  unsigned i, n;
  for (i = Z4_INPUT; i <= Z4_POINT; i++) {
    z4_expand(bytes, (Z4Purpose)i, seed);
    if (!emit(bytes, i == Z4_POINT ? Z4_PAD : ZK4_ID)) return 0;
  }
  for (i = 0; i < Z4_MAX_COLS; i++) point.v[i] = Z_P-1-i*101;
  for (i = 0; i < Z4_MAX_COLS+Z4_CHECKS-1; i++) key.h[i] = Z_P-1-i;
  for (i = 0; i < sizeof widths / sizeof widths[0]; i++) {
    n = widths[i];
    if (!z4_record(record, &key, &point, n, seed)) return 0;
    if (!emit(record, 4*(n+Z4_CHECKS))) return 0;
  }
  return 1;
}

int main(void) {
  uint8_t seed[ZK4_SEED] = {0};
  unsigned i;
  if (!vectors(seed)) return 1;
  for (i = 0; i < ZK4_SEED; i++) seed[i] = (uint8_t)(i*73+59);
  if (!vectors(seed)) return 1;
  return fflush(stdout) != 0;
}

/* Never substitute a deterministic seed when the OS refuses entropy. */
#include "zk_internal.h"
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>

int z_entropy(void *data, size_t size) {
  uint8_t *p = data;
  int fd = open("/dev/urandom",O_RDONLY);
  if (fd < 0) return 0;
  while (size) {
    ssize_t n = read(fd,p,size);
    if (n < 0 && errno == EINTR) continue;
    if (n <= 0) break;
    p += (size_t)n;
    size -= (size_t)n;
  }
  return close(fd) == 0 && size == 0;
}

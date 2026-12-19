/* Make a new local base. Never read a reference or replace a file. */
#include "gguf_fixture.h"
#include <fcntl.h>
#include <unistd.h>

int main(int argc, char **argv) {
  uint8_t bytes[8192];
  Fixture base = fixture(bytes,128);
  int fd, ok;
  if (argc != 2) return 2;
  fd = open(argv[1],O_CREAT|O_WRONLY|O_EXCL,0600);
  if (fd < 0) return 2;
  ok = write(fd,bytes,base.size) == (ssize_t)base.size;
  if (close(fd) || !ok) {
    unlink(argv[1]);
    return 1;
  }
  printf("fixture bytes=%zu keys=%u tensors=5 alignment=%u data=%zu\n",
         base.size,base.pairs,base.alignment,base.data);
  return 0;
}

/* Private output and file lifetime. The caller owns the resolved
   request. No loader state is retained across close and reopen. */
#define _DARWIN_C_SOURCE
#define _GNU_SOURCE
#define _POSIX_C_SOURCE 200809L
#include "gguf_internal.h"
#include <errno.h>
#include <fcntl.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <unistd.h>

static int valid_path(const char *path, size_t limit) {
  return path && path[0] && strnlen(path,limit+1) <= limit;
}

int gguf_regular(const char *path) {
  struct stat st;
  return valid_path(path,GGUF_PATH_LIMIT) && !lstat(path,&st) && S_ISREG(st.st_mode);
}

static GgufBytes contents(const GgufInput *file) {
  GgufBytes b;
  b.data = file->data;
  b.size = file->size;
  return b;
}

/* Short reads make positive progress or fail. Reject growth and a
   changed size. File bytes never control more than the fixed limit. */
static int load(const char *path, size_t limit, int private_file,
                GgufInput *file, GgufError *error) {
  int fd, ok = 0;
  size_t at = 0;
  struct stat st, end;
  uint8_t extra;
  const char *code = "G_IO";
  memset(file,0,sizeof *file);
  if (!valid_path(path,GGUF_PATH_LIMIT+(private_file ? 15u : 0u)) ||
      lstat(path,&st) || !S_ISREG(st.st_mode)) return gguf_fail(error,code,0,0);
  fd = open(path,O_RDONLY|O_NOFOLLOW|O_NONBLOCK);
  if (fd < 0) return gguf_fail(error,code,0,0);
  if (fstat(fd,&st) || !S_ISREG(st.st_mode) || st.st_size < 0) goto finish;
  if ((uint64_t)st.st_size > limit) {
    code = "G_SIZE";
    goto finish;
  }
  file->device = (uint64_t)st.st_dev;
  file->inode = (uint64_t)st.st_ino;
  file->size = (size_t)st.st_size;
  file->data = malloc(file->size ? file->size : 1);
  if (!file->data) {
    code = "OOM";
    goto finish;
  }
  while (at < file->size) {
    ssize_t n = read(fd,file->data+at,file->size-at);
    if (n <= 0) goto finish;
    at += (size_t)n;
  }
  if (read(fd,&extra,1) != 0 || fstat(fd,&end) || st.st_size != end.st_size ||
      st.st_mtime != end.st_mtime || st.st_ctime != end.st_ctime) goto finish;
  ok = 1;
finish:
  if (close(fd) || !ok) {
    free(file->data);
    file->data = NULL;
    return gguf_fail(error,code,at,0);
  }
  return 1;
}

int gguf_read_pair(const char *path, uint8_t *data, size_t size, GgufError *error) {
  GgufInput part;
  if (!load(path,size,0,&part,error)) {
    if (!strcmp(error->code,"G_SIZE")) error->code = "W_SIZE";
    return 0;
  }
  if (part.size == size) memcpy(data,part.data,size);
  free(part.data);
  return part.size == size || gguf_fail(error,"W_SIZE",0,0);
}

static int unchanged(const char *path, const GgufInput *original, GgufError *error) {
  GgufInput latest;
  int same;
  if (!load(path,GGUF_BASE_LIMIT,0,&latest,error)) return 0;
  same = latest.device == original->device && latest.inode == original->inode &&
         latest.size == original->size && !memcmp(latest.data,original->data,latest.size);
  free(latest.data);
  return same || gguf_fail(error,"G_CHANGED",0,0);
}

int gguf_read_images(const char *path, const char *file, GgufInput *base,
                     GgufInput *candidate, GgufError *error) {
  if (!load(path,GGUF_BASE_LIMIT,0,base,error)) return 0;
  if (load(file,GGUF_FILE_LIMIT,0,candidate,error)) return 1;
  free(base->data);
  base->data = NULL;
  return 0;
}

int gguf_check_file(const char *path, const char *file,
                    const GgufRequest *req, GgufError *error) {
  GgufInput base, candidate;
  int ok;
  if (!gguf_read_images(path,file,&base,&candidate,error)) return 0;
  ok = gguf_verify(contents(&base),contents(&candidate),req,error) &&
       unchanged(path,&base,error);
  free(candidate.data);
  free(base.data);
  return ok;
}

int gguf_bind_file(const char *path, const GgufRequest *req,
                   GgufBinding out[GGUF_ROUTES], GgufError *error) {
  GgufInput base;
  int ok;
  if (!load(path,GGUF_BASE_LIMIT,0,&base,error)) return 0;
  ok = gguf_bindings(contents(&base),req,out,error) && unchanged(path,&base,error);
  free(base.data);
  return ok;
}

void gguf_cancel(GgufPending *file) {
  if (file->path[0]) unlink(file->path);
  free(file->original.data);
  memset(file,0,sizeof *file);
}

static int private_write(GgufPending *file, const uint8_t *bytes, size_t n, GgufError *error) {
  char name[sizeof file->path];
  int len, fd, ok;
  size_t at = 0;
  struct stat st;
  if (!valid_path(file->destination,GGUF_PATH_LIMIT) || !lstat(file->destination,&st) ||
      errno != ENOENT) return gguf_fail(error,"G_DEST",0,0);
  len = snprintf(name,sizeof name,"%s.ptn.XXXXXX",file->destination);
  if (len <= 0 || (size_t)len >= sizeof name) return gguf_fail(error,"G_DEST",0,0);
  /* mkstemp gives mode 0600: the published file stays owner-only,
     as the proof output in main.c does (docs/GGUF.md). */
  fd = mkstemp(name);
  if (fd < 0) return gguf_fail(error,"G_DEST",0,0);
  memcpy(file->path,name,(size_t)len+1);
  while (at < n) {
    ssize_t wrote = write(fd,bytes+at,n-at);
    if (wrote <= 0) break;
    at += (size_t)wrote;
  }
  ok = at == n && !fstat(fd,&st) && S_ISREG(st.st_mode) && st.st_size == (off_t)n;
  if (close(fd) || !ok) return gguf_fail(error,"G_IO",at,0);
  file->device = (uint64_t)st.st_dev;
  file->inode = (uint64_t)st.st_ino;
  return 1;
}

int gguf_stage(GgufPending *file, const char *input, const char *destination,
               const GgufRequest *req, GgufError *error) {
  size_t n = 0;
  uint8_t *bytes;
  int ok;
  memset(file,0,sizeof *file);
  if (!load(input,GGUF_BASE_LIMIT,0,&file->original,error)) return 0;
  file->input = input;
  file->destination = destination;
  file->request = req;
  bytes = malloc(GGUF_FILE_LIMIT);
  if (!bytes) {
    gguf_cancel(file);
    return gguf_fail(error,"OOM",0,0);
  }
  ok = gguf_encode(contents(&file->original),req,bytes,GGUF_FILE_LIMIT,&n,error) &&
       private_write(file,bytes,n,error);
  free(bytes);
  if (!ok) gguf_cancel(file);
  return ok;
}

/* Do not emulate an exclusive rename with an existence check. */
static int publish_new(const char *path, const char *dest) {
#if defined(__APPLE__)
  return renamex_np(path,dest,RENAME_EXCL) == 0;
#elif defined(__linux__) && defined(RENAME_NOREPLACE)
  return renameat2(AT_FDCWD,path,AT_FDCWD,dest,RENAME_NOREPLACE) == 0;
#else
  (void)path;
  (void)dest;
  return 0;
#endif
}

int gguf_publish(GgufPending *file, GgufError *error) {
  GgufInput actual;
  int ok = load(file->path,GGUF_FILE_LIMIT,1,&actual,error);
  if (ok && (actual.device != file->device || actual.inode != file->inode))
    ok = gguf_fail(error,"G_CHANGED",0,0);
  if (ok) ok = gguf_verify(contents(&file->original),contents(&actual),file->request,error);
  free(actual.data);
  if (ok) ok = unchanged(file->input,&file->original,error);
  if (ok) {
    if (!publish_new(file->path,file->destination)) ok = gguf_fail(error,"G_DEST",0,0);
    else file->path[0] = 0;
  }
  gguf_cancel(file);
  return ok;
}

// Minimal system calls that newlib's printf family needs to link.
// Only _sbrk does real work, there are no files on this device.

#include <errno.h>
#include <sys/stat.h>

#include "hal.h"

extern char _end[], _estack[];  // Defined in link.ld

// Grow the heap, which starts after .bss and goes up towards the stack
void *_sbrk(ptrdiff_t incr) {
  static char *brk = _end;
  char *old = brk;
  if (incr > _estack - brk - 4096) {  // Keep 4k for the stack
    errno = ENOMEM;
    return (void *) -1;
  }
  brk += incr;
  return old;
}

int _write(int fd, char *ptr, int len) {
  (void) fd, (void) ptr, (void) len;
  return -1;
}

int _read(int fd, char *ptr, int len) {
  (void) fd, (void) ptr, (void) len;
  return -1;
}

int _close(int fd) {
  (void) fd;
  return -1;
}

int _lseek(int fd, int offset, int whence) {
  (void) fd, (void) offset, (void) whence;
  return -1;
}

int _fstat(int fd, struct stat *st) {
  (void) fd, (void) st;
  return -1;
}

int _isatty(int fd) {
  (void) fd;
  return 0;
}

int _kill(int pid, int sig) {
  (void) pid, (void) sig;
  return -1;
}

int _getpid(void) {
  return 1;
}

void _exit(int status) {
  (void) status;
  for (;;) (void) 0;  // Nowhere to exit to
}

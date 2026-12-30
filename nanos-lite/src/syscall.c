#include <proc.h>
#include <sys/time.h>
#include "syscall.h"

#define CALLS(X) X(exit) X(yield) X(open) X(read) X(write) X(close) X(lseek) \
                 X(brk) X(fstat) X(getpid) X(gettimeofday) X(execve)
#define ENTRY(n) [SYS_##n] = #n,
static const char *const names[] = { CALLS(ENTRY) };

Context *do_syscall(Context *c) {
  uintptr_t id = c->GPR1, a = c->GPR2, b = c->GPR3, d = c->GPR4;
  intptr_t rc;
  if (tracing) {
    const char *name = id < LENGTH(names) && names[id] ? names[id] : "?";
    const char *file = id == SYS_open || id == SYS_execve ? (char *)a :
      id == SYS_read || id == SYS_write || id == SYS_close || id == SYS_lseek ? fs_name(a) : "";
    printf("strace %d %s(%x,%x,%x) %s\n", current->id, name, a, b, d, file);
  }
  switch (id) {
    case SYS_exit: return proc_exit(a);
    case SYS_yield: yield(); rc = 0; break;
    case SYS_open: rc = fs_open((char *)a, b, d); break;
    case SYS_read: rc = fs_read(a, (void *)b, d); break;
    case SYS_write: rc = fs_write(a, (void *)b, d); break;
    case SYS_lseek: rc = fs_lseek(a, (intptr_t)b, d); break;
    case SYS_close: rc = fs_close(a); break;
    case SYS_getpid: rc = current->id; break;
    case SYS_fstat: rc = fs_stat(a, (void *)b); break;
    case SYS_brk: rc = mm_brk(a); break;
    case SYS_gettimeofday: {
      uint64_t us = io_read(AM_TIMER_UPTIME).us;
      struct timeval *tv = (void *)a;
      if (tv) { tv->tv_sec = us / 1000000; tv->tv_usec = us % 1000000; }
      rc = 0;
      break;
    }
    case SYS_execve:
      rc = context_uload(current, (char *)a, (char **)b, (char **)d);
      if (!rc) return current->cp;
      break;
    default: rc = -38;
  }
  if (tracing) printf("strace -> %d\n", (int)rc);
  c->GPRx = rc;
  return c;
}

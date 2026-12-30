#ifndef __PROC_H__
#define __PROC_H__

#include <common.h>
#include <memory.h>
#include <fs.h>

#define STACK_SIZE (8 * PGSIZE)

typedef struct {
  AM_INPUT_KEYBRD_T keys[128];
  unsigned front, back;
  bool held[256];
} KeyQueue;

typedef union {
  uint8_t stack[STACK_SIZE] PG_ALIGN;
  struct {
    Context *cp;
    AddrSpace as, retired;
    uintptr_t max_brk, min_brk;
    Handle handles[NR_FD];
    int id;
    uint32_t *screen;
    KeyQueue input;
  };
} PCB;

extern PCB *current;
Context *schedule(Context *prev);
Context *do_syscall(Context *c);
void context_kload(PCB *p, void (*entry)(void *), void *arg);
int context_uload(PCB *p, const char *filename, char *const argv[], char *const envp[]);
int mm_brk(uintptr_t brk);
void select_fg(int n);
PCB *foreground_task(void);
void release_keys(PCB *p);
void poll_input(void);
void restore_screen(PCB *p);
Context *proc_exit(int code);

#endif

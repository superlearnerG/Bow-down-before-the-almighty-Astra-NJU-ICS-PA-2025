#include <proc.h>

#define MAX_NR_PROC 4

static PCB pcb[MAX_NR_PROC] __attribute__((used)) = {};
static PCB pcb_boot = {};
PCB *current = NULL;
static int foreground = 1;
static bool multi, single_test, threads;
static const char *launcher = "/bin/nterm";

void switch_boot_pcb() {
  current = &pcb_boot;
}

void hello_fun(void *arg) {
  int j = 1;
  while (1) {
    Log("Hello World from Nanos-lite with arg '%p' for the %dth time!", (uintptr_t)arg, j);
    j ++;
    yield();
  }
}

void context_kload(PCB *p, void (*entry)(void *), void *arg) {
  p->cp = kcontext(RANGE(p->stack, p->stack + STACK_SIZE), entry, arg);
}

static void launch(PCB *p, const char *file) {
  char *argv[] = {(char *)file, NULL};
  char *envp[] = {"PATH=/bin:/usr/bin", "TERM=navy", NULL};
  int rc = context_uload(p, file, argv, envp);
  if (rc) panic("cannot execute %s (%d)", file, rc);
}

PCB *foreground_task(void) {
  return &pcb[foreground];
}

void select_fg(int n) {
  if (!multi || threads || n < 1 || n > 3 || !pcb[n].cp || foreground == n) return;
  release_keys(foreground_task());
  foreground = n;
  Log("foreground F%d", n);
  restore_screen(&pcb[n]);
}

Context *proc_exit(int code) {
  Log("pid=%d exit=%d", current->id, code);
  if (single_test) halt(code);
  launch(current, launcher);
  if (current->screen) {
    AM_GPU_CONFIG_T gpu = io_read(AM_GPU_CONFIG);
    memset(current->screen, 0, gpu.width * gpu.height * 4);
    restore_screen(current);
  }
  return current->cp;
}

void init_proc() {
  switch_boot_pcb();

  Log("Initializing processes...");

  for (int i = 0; i < MAX_NR_PROC; i++) pcb[i].id = i;
  single_test = boot_args[0] == '/';
  threads = !strcmp(boot_args, "threads");
  multi = !single_test && strcmp(boot_args, "batch");
  if (threads) {
    context_kload(&pcb[0], hello_fun, (void *)1);
    context_kload(&pcb[1], hello_fun, (void *)2);
    return;
  }
  if (!multi && !single_test) launcher = "/bin/menu";
  launch(&pcb[1], single_test ? boot_args : launcher);
  if (multi) {
    if (cooperative) context_kload(&pcb[0], hello_fun, (void *)1);
    else launch(&pcb[0], "/bin/hello");
    launch(&pcb[2], "/bin/menu");
    launch(&pcb[3], "/bin/nslider");
  }
}

Context* schedule(Context *prev) {
  static unsigned slice;
  current->cp = prev;
  if (multi && current == &pcb[foreground] && (threads || cooperative || ++slice % 10 == 0))
    current = &pcb[0];
  else current = &pcb[foreground];
  assert(current->cp);
  return current->cp;
}

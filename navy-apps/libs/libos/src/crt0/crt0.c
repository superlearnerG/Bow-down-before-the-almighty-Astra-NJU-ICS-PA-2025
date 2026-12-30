#include <stdint.h>
#include <stdlib.h>
#include <assert.h>

int main(int argc, char *argv[], char *envp[]);
extern char **environ;
void __libc_init_array(void);
void __libc_fini_array(void);
void call_main(uintptr_t *args) {
  int argc = args[0];
  char **argv = (char **)(args + 1);
  environ = argv + argc + 1;
  atexit(__libc_fini_array);
  __libc_init_array();
  exit(main(argc, argv, environ));
  assert(0);
}

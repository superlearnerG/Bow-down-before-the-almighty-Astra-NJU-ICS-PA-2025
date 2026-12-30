#include <am.h>
#include <klib.h>

void rt_hw_interrupt_enable(intptr_t level) {
  iset(level != 0);
}

intptr_t rt_hw_interrupt_disable() {
  intptr_t old = ienabled();
  iset(0);
  return old;
}

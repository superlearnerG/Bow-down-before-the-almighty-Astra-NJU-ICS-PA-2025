#include <proc.h>

static Context* do_event(Event e, Context* c) {
  if (current->retired.ptr) {
    unprotect(&current->retired);
    current->retired.ptr = NULL;
  }
  switch (e.event) {
    case EVENT_SYSCALL: return do_syscall(c);
    case EVENT_YIELD: return schedule(c);
    case EVENT_IRQ_TIMER: {
      static unsigned ticks;
      if (++ticks <= 3) Log("timer %u pid=%d pc=%p", ticks, current->id, (void *)e.ref);
      poll_input();
      return cooperative ? c : schedule(c);
    }
    case EVENT_IRQ_IODEV: return c;
    default: panic("Unhandled event ID = %d", e.event);
  }

  return c;
}

void init_irq(void) {
  Log("Initializing interrupt/exception handler...");
  cte_init(do_event);
}

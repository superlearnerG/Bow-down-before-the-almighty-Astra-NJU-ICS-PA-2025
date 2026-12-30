#include <am.h>
#include <klib.h>
#include <rtthread.h>

// The scheduler on this uniprocessor enters with interrupts disabled.
static Context **save_to, **resume;

static Context* ev_handler(Event e, Context *c) {
  switch (e.event) {
    case EVENT_IRQ_TIMER:
      rt_interrupt_enter();
      rt_tick_increase();
      rt_interrupt_leave();
      break;
    case EVENT_YIELD: break;
    default: printf("Unhandled event ID = %d\n", e.event); assert(0);
  }
  if (resume) {
    if (save_to) *save_to = c;
    c = *resume;
    save_to = resume = NULL;
  }
  return c;
}

void __am_cte_init() {
  cte_init(ev_handler);
}

void rt_hw_context_switch_to(rt_ubase_t to) {
  save_to = NULL;
  resume = (Context **)to;
  yield();
}

void rt_hw_context_switch(rt_ubase_t from, rt_ubase_t to) {
  save_to = (Context **)from;
  resume = (Context **)to;
  yield();
}

void rt_hw_context_switch_interrupt(rt_ubase_t from, rt_ubase_t to,
                                    rt_thread_t old_thread, rt_thread_t new_thread) {
  if (!resume) save_to = (Context **)from;
  resume = (Context **)to;
}

typedef struct {
  void (*entry)(void *);
  void *arg;
  void (*finish)(void);
} Start;

static void bootstrap(void *ptr) {
  Start s = *(Start *)ptr;
  s.entry(s.arg);
  s.finish();
  halt(1);
}

rt_uint8_t *rt_hw_stack_init(void *tentry, void *parameter, rt_uint8_t *stack_addr, void *texit) {
  uintptr_t top = (uintptr_t)stack_addr & ~(uintptr_t)15;
  Start *s = (Start *)(top - ((sizeof(Start)+15) & ~(size_t)15));
  *s = (Start){tentry, parameter, texit};
  return (rt_uint8_t *)kcontext((Area){NULL, s}, bootstrap, s);
}

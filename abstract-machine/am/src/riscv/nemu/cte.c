#include <am.h>
#include <riscv/riscv.h>
#include <klib.h>

static Context* (*user_handler)(Event, Context*) = NULL;
void __am_get_cur_as(Context *c);
void __am_switch(Context *c);
_Static_assert(sizeof(Context) == (NR_REGS+4)*sizeof(uintptr_t), "trap.S layout");
_Static_assert(offsetof(Context, mepc) == (NR_REGS+2)*sizeof(uintptr_t), "trap.S mepc");

Context* __am_irq_handle(Context *c) {
  __am_get_cur_as(c);
  if (user_handler) {
    Event ev = { .cause = c->mcause, .ref = c->mepc };
    switch (c->mcause) {
      case 8: case 11:
        c->mepc += 4;
        ev.event = c->GPR1 == (uintptr_t)-1 ? EVENT_YIELD : EVENT_SYSCALL;
        break;
      case ((uintptr_t)1 << (__riscv_xlen - 1)) | 7:
        ev.event = EVENT_IRQ_TIMER;
        break;
      default: ev.event = EVENT_ERROR; break;
    }

    c = user_handler(ev, c);
    assert(c != NULL);
  }

  __am_switch(c);
  return c;
}

extern void __am_asm_trap(void);

bool cte_init(Context*(*handler)(Event, Context*)) {
  // initialize exception entry
  asm volatile("csrw mscratch, zero; csrw mtvec, %0" : : "r"(__am_asm_trap) : "memory");

  // register event handler
  user_handler = handler;

  return true;
}

Context *kcontext(Area kstack, void (*entry)(void *), void *arg) {
  uintptr_t top = (uintptr_t)kstack.end & ~(uintptr_t)15;
  Context *c = (Context *)top - 1;
  memset(c, 0, sizeof(*c));
  c->mepc = (uintptr_t)entry;
  c->np = 3;
  c->mstatus = 0x1880; // MPP=M, MPIE=1
  c->gpr[2] = top;
  c->GPRx = (uintptr_t)arg;
  return c;
}

void yield() {
#ifdef __riscv_e
  asm volatile("li a5, -1; ecall" ::: "a5", "memory");
#else
  asm volatile("li a7, -1; ecall" ::: "a7", "memory");
#endif
}

bool ienabled() {
  uintptr_t status;
  asm volatile("csrr %0, mstatus" : "=r"(status));
  return (status & 8) != 0;
}

void iset(bool enable) {
  if (enable) asm volatile("csrsi mstatus, 8" ::: "memory");
  else asm volatile("csrci mstatus, 8" ::: "memory");
}

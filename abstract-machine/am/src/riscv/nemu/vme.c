#include <am.h>
#include <nemu.h>
#include <klib.h>

static AddrSpace kas = {};
static void* (*pgalloc_usr)(int) = NULL;
static void (*pgfree_usr)(void*) = NULL;
static int vme_enable = 0;

static Area segments[] = {      // Kernel memory mappings
  NEMU_PADDR_SPACE
};

#define USER_SPACE RANGE(0x40000000, 0x80000000)

static inline void set_satp(void *pdir) {
  uintptr_t mode = 1ul << (__riscv_xlen - 1);
  asm volatile("csrw satp, %0; sfence.vma" : : "r"(mode | ((uintptr_t)pdir >> 12)) : "memory");
}

static inline uintptr_t get_satp() {
  uintptr_t satp;
  asm volatile("csrr %0, satp" : "=r"(satp));
  return satp << 12;
}

bool vme_init(void* (*pgalloc_f)(int), void (*pgfree_f)(void*)) {
  pgalloc_usr = pgalloc_f;
  pgfree_usr = pgfree_f;

  kas.ptr = pgalloc_f(PGSIZE);

  int i;
  for (i = 0; i < LENGTH(segments); i ++) {
    void *va = segments[i].start;
    for (; va < segments[i].end; va += PGSIZE) {
      map(&kas, va, va, MMAP_READ | MMAP_WRITE);
    }
  }

  set_satp(kas.ptr);
  vme_enable = 1;

  return true;
}

void protect(AddrSpace *as) {
  PTE *updir = (PTE*)(pgalloc_usr(PGSIZE));
  as->ptr = updir;
  as->area = USER_SPACE;
  as->pgsize = PGSIZE;
  // map kernel space
  memcpy(updir, kas.ptr, PGSIZE);
}

void unprotect(AddrSpace *as) {
  PTE *root = as->ptr;
  // User mappings are privately owned. Never free shared kernel page tables.
  for (unsigned i = (uintptr_t)as->area.start >> 22; i < ((uintptr_t)as->area.end >> 22); i++) {
    if (!(root[i] & 1)) continue;
    PTE *leaf = (PTE *)((root[i] >> 10) << 12);
    for (unsigned j = 0; j < 1024; j++)
      if (leaf[j] & 1) pgfree_usr((void *)((leaf[j] >> 10) << 12));
    pgfree_usr(leaf);
  }
  pgfree_usr(root);
  as->ptr = NULL;
}

void __am_get_cur_as(Context *c) {
  c->pdir = (vme_enable ? (void *)get_satp() : NULL);
}

void __am_switch(Context *c) {
  if (vme_enable && c->pdir != NULL) {
    set_satp(c->pdir);
  }
}

void map(AddrSpace *as, void *va, void *pa, int prot) {
  uintptr_t v = (uintptr_t)va, p = (uintptr_t)pa;
  assert(!((v | p) & (PGSIZE-1)));
  PTE *dir = (PTE *)as->ptr + (v >> 22);
  if (!(*dir & 1)) {
    if (!prot) return;
    *dir = ((uintptr_t)pgalloc_usr(PGSIZE) >> 12 << 10) | 1;
  }
  PTE *table = (PTE *)((*dir >> 10) << 12);
  PTE flags = 1 | 0xc0 | (as != &kas ? 16 : 0);
  if (prot & MMAP_READ) flags |= 2 | 8;
  if (prot & MMAP_WRITE) flags |= 2 | 4;
  table[(v >> 12) & 1023] = prot ? (p >> 12 << 10) | flags : 0;
}

Context *ucontext(AddrSpace *as, Area kstack, void *entry) {
  Context *c = (Context *)((uintptr_t)kstack.end & ~(uintptr_t)15) - 1;
  memset(c, 0, sizeof(*c));
  c->pdir = as ? as->ptr : NULL;
  c->mepc = (uintptr_t)entry;
  c->mstatus = 0xc0080; // MPP=U, MPIE, SUM, MXR
  c->np = 0;
  c->gpr[2] = (uintptr_t)(as ? as->area.end : heap.end);
  return c;
}

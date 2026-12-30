#include <proc.h>
#include <elf.h>

#ifdef __LP64__
typedef Elf64_Ehdr Ehdr;
typedef Elf64_Phdr Phdr;
#define MACHINE EM_X86_64
#define CLASS ELFCLASS64
#else
typedef Elf32_Ehdr Ehdr;
typedef Elf32_Phdr Phdr;
#define MACHINE EM_RISCV
#define CLASS ELFCLASS32
#endif

static bool read_at(int fd, void *ptr, size_t pos, size_t bytes) {
  return fs_lseek(fd, pos, SEEK_SET) >= 0 && fs_read(fd, ptr, bytes) == bytes;
}

// Validate headers before installing the new process. PT_LOAD entries are
// ordered by VA; adjacent segments can share the final page.
static uintptr_t loader(AddrSpace *as, int fd, uintptr_t *brk) {
  Ehdr e;
  Phdr headers[32];
  size_t size = fs_size(fd);
  if (!read_at(fd, &e, 0, sizeof(e)) || memcmp(e.e_ident, ELFMAG, SELFMAG) ||
      e.e_ident[EI_CLASS] != CLASS || e.e_ident[EI_DATA] != ELFDATA2LSB ||
      e.e_machine != MACHINE || e.e_type != ET_EXEC || e.e_phentsize != sizeof(Phdr) ||
      e.e_phnum > LENGTH(headers) ||
      !read_at(fd, headers, e.e_phoff, sizeof(Phdr)*e.e_phnum)) return 0;
  uintptr_t limit = (uintptr_t)as->area.end - STACK_SIZE - PGSIZE;
  bool entry_ok = false;
  for (int i = 0; i < e.e_phnum; i++) {
    Phdr *h = headers+i;
    if (h->p_type != PT_LOAD) continue;
    if (h->p_vaddr < (uintptr_t)as->area.start || h->p_vaddr > limit ||
        h->p_memsz > limit - h->p_vaddr || h->p_filesz > h->p_memsz ||
        h->p_offset > size || h->p_filesz > size - h->p_offset ||
        h->p_vaddr < *brk) return 0;
    *brk = h->p_vaddr + h->p_memsz;
    if ((h->p_flags & PF_X) && e.e_entry >= h->p_vaddr && e.e_entry < *brk) entry_ok = true;
  }
  if (!entry_ok) return 0;
  uintptr_t last = 0;
  uint8_t *page = NULL;
  for (int i = 0; i < e.e_phnum; i++) {
    Phdr *h = headers+i;
    if (h->p_type != PT_LOAD || !h->p_memsz) continue;
    uintptr_t base = h->p_vaddr, file_end = base + h->p_filesz;
    for (uintptr_t v = ROUNDDOWN(base, PGSIZE); v < base+h->p_memsz; v += PGSIZE) {
      if (v != last) {
        page = new_page(1);
        if (!page) return 0;
        map(as, (void *)v, page, MMAP_READ | MMAP_WRITE);
        last = v;
      }
      uintptr_t lo = v > base ? v : base, hi = v + PGSIZE < file_end ? v + PGSIZE : file_end;
      if (hi > lo && !read_at(fd, page+(lo-v), h->p_offset+(lo-base), hi-lo)) return 0;
    }
  }
  return e.e_entry;
}

// Non-preemptible system call. Build the argument block before replacing
// satp, since all supplied strings may live in the old address space.
static uint8_t args[STACK_SIZE] __attribute__((aligned(16)));
static uintptr_t pack(uintptr_t end, char *const argv[], char *const envp[]) {
  size_t ac = 0, ec = 0, sp = STACK_SIZE;
  while (argv && argv[ac]) if (++ac > 128) return 0;
  while (envp && envp[ec]) if (++ec > 128) return 0;
  size_t bytes = (ac+ec+3)*sizeof(uintptr_t);
  uintptr_t refs[259] = {ac};
  for (size_t i = 0; i < ac + ec; i++) {
    const char *s = i < ac ? argv[i] : envp[i-ac];
    size_t len = strlen(s) + 1;
    if (len > sp - bytes - PGSIZE) return 0;
    sp -= len;
    memcpy(args + sp, s, len);
    refs[i + (i < ac ? 1 : 2)] = end - STACK_SIZE + sp;
  }
  sp = ROUNDDOWN(sp - bytes, 16);
  memcpy(args + sp, refs, bytes);
  return end - STACK_SIZE + sp;
}

int context_uload(PCB *p, const char *filename, char *const argv[], char *const envp[]) {
  int fd = fs_open(filename, 0, 0);
  if (fd < 0) return fd;
  AddrSpace next;
  protect(&next);
  uintptr_t end = (uintptr_t)next.area.end, brk = 0;
  uintptr_t entry = loader(&next, fd, &brk);
  fs_close(fd);
  memset(args, 0, sizeof(args));
  uintptr_t sp = pack(end, argv, envp);
  if (!entry || !sp) {
    unprotect(&next);
    return entry ? -7 : -8;
  }
  for (size_t i = 0; i < STACK_SIZE; i += PGSIZE) {
    void *page = new_page(1);
    if (!page) { unprotect(&next); return -12; }
    memcpy(page, args + i, PGSIZE);
    map(&next, (void *)(end-STACK_SIZE+i), page, MMAP_READ | MMAP_WRITE);
  }
  Log("pid=%d exec %s entry=%p root=%p sp=%p", p->id, filename, (void *)entry, next.ptr, (void *)sp);
  AddrSpace old = p->as;
  p->as = next;
  p->min_brk = brk;
  p->max_brk = ROUNDUP(brk, PGSIZE);
  memset(p->handles, 0, sizeof(p->handles));
  memset(p->input.held, 0, sizeof(p->input.held));
  p->cp = ucontext(&p->as, RANGE(p->stack, p->stack + STACK_SIZE), (void *)entry);
  p->cp->GPRx = sp;
#ifdef __riscv
  p->cp->gpr[2] = sp;
#endif
  // All remaining code, data and stack accesses are kernel identity mappings.
  // Defer reclamation until the next trap, after the page table switch.
  if (old.ptr) p->retired = old;
  return 0;
}

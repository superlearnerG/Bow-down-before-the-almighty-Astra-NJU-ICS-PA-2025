#include <proc.h>

static uintptr_t pf;
static void *recycled;

void* new_page(size_t nr_page) {
  if (!nr_page) return NULL;
  void *p;
  if (nr_page == 1 && recycled) {
    p = recycled;
    recycled = *(void **)p;
  } else {
    if (nr_page > ((uintptr_t)heap.end - pf)/PGSIZE) return NULL;
    p = (void *)pf;
    pf += nr_page * PGSIZE;
  }
  return memset(p, 0, nr_page * PGSIZE);
}

#ifdef HAS_VME
static void* pg_alloc(int n) {
  assert(n > 0 && n % PGSIZE == 0);
  void *p = new_page(n / PGSIZE);
  assert(p);
  return p;
}
#endif

void free_page(void *p) {
  assert(IN_RANGE(p, heap) && !((uintptr_t)p & (PGSIZE-1)));
  *(void **)p = recycled;
  recycled = p;
}

/* The brk() system call handler. */
int mm_brk(uintptr_t brk) {
  if (brk < current->min_brk || brk > (uintptr_t)current->as.area.end - STACK_SIZE - PGSIZE)
    return -12;
  while (brk > current->max_brk) {
    void *page = new_page(1);
    if (!page) return -12;
    map(&current->as, (void *)current->max_brk, page, MMAP_READ | MMAP_WRITE);
    current->max_brk += PGSIZE;
  }
  return 0;
}

void init_mm() {
  pf = ROUNDUP(heap.start, PGSIZE);
  Log("free physical pages starting from %p", (void *)pf);

#ifdef HAS_VME
  vme_init(pg_alloc, free_page);
#endif
}

#include <am.h>
#include <klib.h>
#include <klib-macros.h>

#if !defined(__ISA_NATIVE__) || defined(__NATIVE_USE_KLIB__)
static unsigned long int next = 1;

int rand(void) {
  // RAND_MAX assumed to be 32767
  next = next * 1103515245 + 12345;
  return (unsigned int)(next/65536) % 32768;
}

void srand(unsigned int seed) {
  next = seed;
}

int abs(int x) {
  return (x < 0 ? -x : x);
}

int atoi(const char* nptr) {
  int x = 0;
  while (*nptr == ' ' || (*nptr >= '\t' && *nptr <= '\r')) nptr++;
  int sign = *nptr == '-' ? -1 : 1;
  if (*nptr == '+' || *nptr == '-') nptr++;
  while (*nptr >= '0' && *nptr <= '9') {
    x = x * 10 + sign * (*nptr - '0');
    nptr ++;
  }
  return x;
}

#ifndef __ISA_NATIVE__
typedef struct block {
  size_t size;
  struct block *next;
} __attribute__((aligned(16))) Block;
static Block *available;
static uintptr_t top;

void *malloc(size_t size) {
  if (!size || size > SIZE_MAX - 15 - sizeof(Block)) return NULL;
  if (!top) top = ROUNDUP(heap.start, 16);
  size = ROUNDUP(size, 16);
  Block **p = &available;
  while (*p && (*p)->size < size) p = &(*p)->next;
  Block *b = *p;
  if (b) {
    *p = b->next;
    if (b->size >= size + sizeof(Block) + 16) {
      Block *rest = (Block *)((uintptr_t)(b + 1) + size);
      rest->size = b->size - size - sizeof(Block);
      rest->next = *p;
      *p = rest;
      b->size = size;
    }
  } else {
    if (size + sizeof(Block) > (uintptr_t)heap.end - top) return NULL;
    b = (Block *)top;
    top += sizeof(Block) + size;
    b->size = size;
  }
  return memset(b + 1, 0, size);
}

void free(void *ptr) {
  if (!ptr) return;
  Block *b = (Block *)ptr - 1, **p = &available;
  while (*p && (uintptr_t)*p < (uintptr_t)b) p = &(*p)->next;
  b->next = *p;
  *p = b;
  for (b = available; b && b->next; ) {
    if ((uintptr_t)(b+1) + b->size == (uintptr_t)b->next) {
      b->size += sizeof(Block) + b->next->size;
      b->next = b->next->next;
    } else b = b->next;
  }
}
#endif

#endif

#include <sdl-file.h>
#include <stdlib.h>
#include <string.h>

static int64_t length(SDL_RWops *f) {
  if (f->type == RW_TYPE_MEM) return f->mem.size;
  long saved = ftell(f->fp);
  if (saved < 0 || fseek(f->fp, 0, SEEK_END)) return -1;
  long size = ftell(f->fp);
  return fseek(f->fp, saved, SEEK_SET) ? -1 : size;
}

static int64_t seek(SDL_RWops *f, int64_t off, int whence) {
  if (f->type == RW_TYPE_FILE) return fseek(f->fp, off, whence) ? -1 : ftell(f->fp);
  int64_t pos = whence == SEEK_SET ? 0 : whence == SEEK_CUR ? f->mem.pos :
                whence == SEEK_END ? f->mem.size : -1;
  if (pos < 0) return -1;
  if (off < -pos) return f->mem.pos = 0;
  if (off > f->mem.size-pos) return f->mem.pos = f->mem.size;
  return f->mem.pos = pos + off;
}

static size_t transfer(SDL_RWops *f, void *buf, size_t size, size_t count, int write) {
  if (!size || !count) return 0;
  if (f->type == RW_TYPE_FILE)
    return write ? fwrite(buf, size, count, f->fp) : fread(buf, size, count, f->fp);
  size_t max = (f->mem.size - f->mem.pos)/size;
  if (count > max) count = max;
  uint8_t *p = (uint8_t *)f->mem.base + f->mem.pos;
  if (write) memmove(p, buf, count*size);
  else memmove(buf, p, count*size);
  f->mem.pos += count*size;
  return count;
}

static size_t rd(SDL_RWops *f, void *buf, size_t size, size_t count) {
  return transfer(f, buf, size, count, 0);
}
static size_t wr(SDL_RWops *f, const void *buf, size_t size, size_t count) {
  return transfer(f, (void *)buf, size, count, 1);
}
static int finish(SDL_RWops *f) {
  int rc = f->fp ? fclose(f->fp) : 0;
  free(f);
  return rc;
}
static SDL_RWops *create(void) {
  SDL_RWops *f = malloc(sizeof(*f));
  if (f) *f = (SDL_RWops){length, seek, rd, wr, finish, RW_TYPE_FILE, NULL, {0}};
  return f;
}

SDL_RWops* SDL_RWFromFile(const char *filename, const char *mode) {
  SDL_RWops *f = create();
  if (f && !(f->fp = fopen(filename, mode))) { free(f); return NULL; }
  return f;
}

SDL_RWops* SDL_RWFromMem(void *mem, int size) {
  if (!mem || size < 0) return NULL;
  SDL_RWops *f = create();
  if (f) { f->type = RW_TYPE_MEM; f->mem.base = mem; f->mem.size = size; }
  return f;
}

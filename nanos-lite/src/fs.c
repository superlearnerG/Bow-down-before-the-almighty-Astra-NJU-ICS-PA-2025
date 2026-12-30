#include <proc.h>
#include <sys/stat.h>

typedef size_t (*ReadFn) (void *buf, size_t offset, size_t len);
typedef size_t (*WriteFn) (const void *buf, size_t offset, size_t len);

typedef struct {
  char *name;
  size_t size;
  size_t disk_offset;
  ReadFn read;
  WriteFn write;
} Finfo;

enum {FD_STDIN, FD_STDOUT, FD_STDERR, FD_FB, EVENTS, DISPLAY, SBCTL, SB, REGULAR};

size_t invalid_read(void *buf, size_t offset, size_t len) {
  return -9;
}

size_t invalid_write(const void *buf, size_t offset, size_t len) {
  return -9;
}

/* This is the information about all files in disk. */
static Finfo file_table[] __attribute__((used)) = {
  [FD_STDIN]  = {"stdin", 0, 0, invalid_read, invalid_write},
  [FD_STDOUT] = {"stdout", 0, 0, invalid_read, serial_write},
  [FD_STDERR] = {"stderr", 0, 0, invalid_read, serial_write},
  [FD_FB] = {"/dev/fb", 0, 0, invalid_read, fb_write},
  [EVENTS] = {"/dev/events", 0, 0, events_read, invalid_write},
  [DISPLAY] = {"/proc/dispinfo", 0, 0, dispinfo_read, invalid_write},
  [SBCTL] = {"/dev/sbctl", 0, 0, sound_free, sound_ctrl},
  [SB] = {"/dev/sb", 0, 0, invalid_read, sound_play},
#include "files.h"
};

void init_fs() {
  AM_GPU_CONFIG_T gpu = io_read(AM_GPU_CONFIG);
  file_table[FD_FB].size = gpu.width * gpu.height * 4;
  char info[64];
  file_table[DISPLAY].size = dispinfo_read(info, 0, sizeof(info));
}

static Handle *lookup(int fd) {
  if (fd < 0 || fd >= NR_FD) return NULL;
  Handle *h = &current->handles[fd];
  if (fd < 3) h->file = fd;
  else if (!h->file) return NULL;
  return h;
}

const char *fs_name(int fd) {
  Handle *h = lookup(fd);
  return h ? file_table[h->file].name : "<invalid>";
}

intptr_t fs_size(int fd) {
  Handle *h = lookup(fd);
  if (!h) return -9;
  return file_table[h->file].size;
}

int fs_stat(int fd, void *out) {
  Handle *h = lookup(fd);
  if (!h) return -9;
  struct stat *st = out;
  st->st_mode = h->file < REGULAR ? S_IFCHR : S_IFREG;
  st->st_size = fs_size(fd);
  return 0;
}

int fs_open(const char *path, int flags, int mode) {
  if (!path) return -2;
  // A directory argument ending in '/' may be joined with another '/'.
  char clean[512];
  size_t n = 0;
  while (*path) {
    if (n >= sizeof(clean)-1) return -36;
    clean[n++] = *path++;
    if (clean[n-1] == '/') while (*path == '/') path++;
  }
  clean[n] = 0;
  for (int i = 3; i < LENGTH(file_table); i++) {
    if (strcmp(file_table[i].name, clean)) continue;
    for (int fd = 3; fd < NR_FD; fd++) {
      if (lookup(fd)) continue;
      current->handles[fd] = (Handle){i, 0};
      return fd;
    }
    return -24;
  }
  return -2;
}

int fs_close(int fd) {
  Handle *h = lookup(fd);
  if (!h) return -9;
  *h = (Handle){0};
  return 0;
}

intptr_t fs_lseek(int fd, intptr_t offset, int whence) {
  Handle *h = lookup(fd);
  if (!h) return -9;
  if (h->file < REGULAR && h->file != FD_FB && h->file != DISPLAY) return -29;
  intptr_t end = fs_size(fd), pos;
  switch (whence) {
    case SEEK_SET: pos = 0; break;
    case SEEK_CUR: pos = h->pos; break;
    case SEEK_END: pos = end; break;
    default: return -22;
  }
  if (offset < -pos || offset > end - pos) return -22;
  return h->pos = pos + offset;
}

static intptr_t transfer(int fd, void *buf, size_t len, bool write) {
  Handle *h = lookup(fd);
  if (!h) return -9;
  Finfo *f = &file_table[h->file];
  bool seekable = h->file >= REGULAR || h->file == FD_FB || h->file == DISPLAY;
  if (seekable && len > f->size - h->pos) len = f->size - h->pos;
  if (!len) return 0;
  intptr_t done;
  if (write && f->write) done = f->write(buf, h->pos, len);
  else if (!write && f->read) done = f->read(buf, h->pos, len);
  else {
    size_t off = f->disk_offset + h->pos;
#ifdef USE_DISK
    done = write ? disk_write(buf, off, len) : disk_read(buf, off, len);
#else
    done = write ? ramdisk_write(buf, off, len) : ramdisk_read(buf, off, len);
#endif
  }
  if (seekable && done > 0) h->pos += done;
  return done;
}

intptr_t fs_read(int fd, void *buf, size_t len) {
  return transfer(fd, buf, len, false);
}

intptr_t fs_write(int fd, const void *buf, size_t len) {
  return transfer(fd, (void *)buf, len, true);
}

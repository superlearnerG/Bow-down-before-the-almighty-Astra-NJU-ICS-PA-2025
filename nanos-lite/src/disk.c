#include <fs.h>

enum { BLOCK = 512 };
static size_t capacity;

void init_disk(void) {
  AM_DISK_CONFIG_T disk = io_read(AM_DISK_CONFIG);
  assert(disk.present && disk.blksz == BLOCK);
  capacity = disk.blkcnt * BLOCK;
  Log("Disk: %u sectors", disk.blkcnt);
}

static size_t transfer(void *buffer, size_t off, size_t len, bool write) {
  assert(off <= capacity && len <= capacity - off);
  uint8_t block[BLOCK], *data = buffer;
  size_t done = 0;
  while (done < len) {
    size_t start = off % BLOCK, n = BLOCK - start;
    if (n > len - done) n = len - done;
    if (!write || n != BLOCK) io_write(AM_DISK_BLKIO, false, block, off / BLOCK, 1);
    if (write) {
      memcpy(block + start, data + done, n);
      io_write(AM_DISK_BLKIO, true, block, off / BLOCK, 1);
    } else memcpy(data + done, block + start, n);
    done += n;
    off += n;
  }
  return done;
}

size_t disk_read(void *buf, size_t off, size_t len) { return transfer(buf, off, len, false); }
size_t disk_write(const void *buf, size_t off, size_t len) { return transfer((void *)buf, off, len, true); }

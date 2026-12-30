#include <am.h>
#include <nemu.h>

void __am_disk_config(AM_DISK_CONFIG_T *cfg) {
  cfg->blkcnt = inl(DISK_ADDR);
  cfg->blksz = 512;
  cfg->present = cfg->blkcnt > 0;
}

void __am_disk_status(AM_DISK_STATUS_T *stat) {
  stat->ready = inl(DISK_ADDR + 20);
}

void __am_disk_blkio(AM_DISK_BLKIO_T *io) {
  outl(DISK_ADDR + 4, (uintptr_t)io->buf);
  outl(DISK_ADDR + 8, io->blkno);
  outl(DISK_ADDR + 12, io->blkcnt);
  outl(DISK_ADDR + 16, io->write);
  panic_on(!inl(DISK_ADDR + 20), "disk I/O failed");
}

#ifndef __FS_H__
#define __FS_H__

#include <common.h>
#define NR_FD 64
typedef struct {
  int file;
  size_t pos;
} Handle;
int fs_open(const char *path, int flags, int mode);
int fs_close(int fd);
intptr_t fs_lseek(int fd, intptr_t offset, int whence);
intptr_t fs_read(int fd, void *buf, size_t len);
intptr_t fs_write(int fd, const void *buf, size_t len);
const char *fs_name(int fd);
intptr_t fs_size(int fd);
int fs_stat(int fd, void *out);
size_t ramdisk_read(void *buf, size_t offset, size_t len);
size_t ramdisk_write(const void *buf, size_t offset, size_t len);
size_t disk_read(void *buf, size_t offset, size_t len);
size_t disk_write(const void *buf, size_t offset, size_t len);
void init_disk(void);
#define READ_FN(name) size_t name(void *, size_t, size_t)
#define WRITE_FN(name) size_t name(const void *, size_t, size_t)
READ_FN(events_read);
READ_FN(dispinfo_read);
READ_FN(sound_free);
WRITE_FN(serial_write);
WRITE_FN(fb_write);
WRITE_FN(sound_ctrl);
WRITE_FN(sound_play);

#ifndef SEEK_SET
enum {SEEK_SET, SEEK_CUR, SEEK_END};
#endif

#endif

/***************************************************************************************
* Copyright (c) 2014-2024 Zihao Yu, Nanjing University
*
* NEMU is licensed under Mulan PSL v2.
* You can use this software according to the terms and conditions of the Mulan PSL v2.
* You may obtain a copy of Mulan PSL v2 at:
*          http://license.coscl.org.cn/MulanPSL2
*
* THIS SOFTWARE IS PROVIDED ON AN "AS IS" BASIS, WITHOUT WARRANTIES OF ANY KIND,
* EITHER EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO NON-INFRINGEMENT,
* MERCHANTABILITY OR FIT FOR A PARTICULAR PURPOSE.
*
* See the Mulan PSL v2 for more details.
***************************************************************************************/

#include <device/map.h>
#include <memory/paddr.h>
#include <sys/stat.h>

enum { BLOCKS, BUFFER, LBA, COUNT, COMMAND, READY, REGS };
static uint32_t *ctl;
static FILE *image;

static void transfer(uint32_t off, int len, bool write) {
  if (!write || off != 4*COMMAND) return;
  uint32_t addr = ctl[BUFFER], block = ctl[LBA], n = ctl[COUNT];
  ctl[READY] = 0;
  if (!image || !in_pmem(addr) || n > (PMEM_RIGHT - addr + 1u)/512 ||
      block > ctl[BLOCKS] || n > ctl[BLOCKS] - block || fseek(image, 512L*block, SEEK_SET)) return;
  uint8_t *buf = guest_to_host(addr);
  if (ctl[COMMAND]) ctl[READY] = fwrite(buf, 512, n, image) == n && !fflush(image);
  else ctl[READY] = fread(buf, 512, n, image) == n;
}

void init_disk() {
  const char *path = getenv("diskimg");
  if (!path) path = CONFIG_DISK_IMG_PATH;
  ctl = (uint32_t *)new_space(4*REGS);
  memset(ctl, 0, 4*REGS);
  if (*path) {
    struct stat st;
    Assert(stat(path, &st) == 0 && S_ISREG(st.st_mode) && st.st_size % 512 == 0, "Bad disk image %s", path);
    image = fopen(path, "r+b");
    Assert(image, "Cannot open %s", path);
    ctl[BLOCKS] = st.st_size / 512;
    ctl[READY] = 1;
  }
  add_mmio_map("disk", CONFIG_DISK_CTL_MMIO, ctl, 4*REGS, transfer);
}

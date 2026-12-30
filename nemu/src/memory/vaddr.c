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

#include <isa.h>
#include <memory/paddr.h>
#include <memory/vaddr.h>

static inline paddr_t translate(vaddr_t addr, int len, int type) {
  if (likely(isa_mmu_check(addr, len, type) == MMU_DIRECT)) return addr;
  paddr_t page = isa_mmu_translate(addr, len, type);
  Assert((page & PAGE_MASK) == MEM_RET_OK, "page walk failed: va=" FMT_WORD " pc=" FMT_WORD " access=%d", addr, cpu.pc, type);
  return page | (addr & PAGE_MASK);
}

// Debugger reads must not consume keyboard events or abort on an unmapped VA.
bool vaddr_peek(vaddr_t addr, word_t *out) {
  word_t value = 0;
  for (unsigned i = 0; i < sizeof(value); i++, addr++) {
    paddr_t pa = addr;
    if (isa_mmu_check(addr, 1, MEM_TYPE_READ) != MMU_DIRECT) {
      pa = isa_mmu_translate(addr, 1, MEM_TYPE_READ);
      if (pa & PAGE_MASK) return false;
      pa |= addr & PAGE_MASK;
    }
    if (!in_pmem(pa)) return false;
    value |= (word_t)*guest_to_host(pa) << (i * 8);
  }
  *out = value;
  return true;
}

static inline word_t read_va(vaddr_t addr, int len, int type) {
  if (unlikely((addr & PAGE_MASK) + len > PAGE_SIZE)) {
    word_t value = 0;
    for (int i = 0; i < len; i++)
      value |= paddr_read(translate(addr+i, 1, type), 1) << (8*i);
    return value;
  }
  return paddr_read(translate(addr, len, type), len);
}

word_t vaddr_ifetch(vaddr_t addr, int len) {
  return read_va(addr, len, MEM_TYPE_IFETCH);
}

word_t vaddr_read(vaddr_t addr, int len) {
  return read_va(addr, len, MEM_TYPE_READ);
}

void vaddr_write(vaddr_t addr, int len, word_t data) {
  if (unlikely((addr & PAGE_MASK) + len > PAGE_SIZE)) {
    for (int i = 0; i < len; i++)
      paddr_write(translate(addr+i, 1, MEM_TYPE_WRITE), 1, data >> (8*i));
  } else paddr_write(translate(addr, len, MEM_TYPE_WRITE), len, data);
}

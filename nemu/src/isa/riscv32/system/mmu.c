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
#include <memory/vaddr.h>
#include <memory/paddr.h>

paddr_t isa_mmu_translate(vaddr_t vaddr, int len, int type) {
  if ((vaddr & PAGE_MASK) + len > PAGE_SIZE) return MEM_RET_CROSS_PAGE;
  // Sv32: PTE[31:10] is the PPN. NEMU has a 32-bit physical bus.
  if (cpu.satp & 0x300000) return MEM_RET_FAIL;
  paddr_t base = cpu.satp << 12;
  for (int shift = 22; shift >= 12; shift -= 10) {
    paddr_t addr = base + ((vaddr >> shift) & 1023) * 4;
    if (!in_pmem(addr)) return MEM_RET_FAIL;
    uint32_t pte = paddr_read(addr, 4);
    if (!(pte & 1) || (pte & 0xc0000000u) || (pte & 6) == 4) return MEM_RET_FAIL;
    base = (pte >> 10) << 12;
    if (pte & 10) {
      if (cpu.priv == 0 && !(pte & 16)) return MEM_RET_FAIL;
      unsigned bit = type == MEM_TYPE_IFETCH ? 8 : type == MEM_TYPE_WRITE ? 4 : 2;
      if (!(pte & bit)) return MEM_RET_FAIL;
      if (shift == 22) {
        if (base & 0x3fffff) return MEM_RET_FAIL;
        base |= vaddr & 0x3ff000;
      }
      uint32_t ad = type == MEM_TYPE_WRITE ? 0xc0 : 0x40;
      if ((pte & ad) != ad) paddr_write(addr, 4, pte | ad);
      return base | MEM_RET_OK;
    }
  }
  return MEM_RET_FAIL;
}

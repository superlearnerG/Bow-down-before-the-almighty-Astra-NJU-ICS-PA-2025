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
#include "local-include/reg.h"

const char *regs[] = {
  "$0", "ra", "sp", "gp", "tp", "t0", "t1", "t2",
  "s0", "s1", "a0", "a1", "a2", "a3", "a4", "a5",
  "a6", "a7", "s2", "s3", "s4", "s5", "s6", "s7",
  "s8", "s9", "s10", "s11", "t3", "t4", "t5", "t6"
};

void isa_reg_display() {
  for (int i = 0; i < MUXDEF(CONFIG_RVE, 16, 32); i++) {
    printf("%-3s " FMT_WORD "\n", regs[i], (word_t)cpu.gpr[i]);
  }
  printf("pc  " FMT_WORD "\n", (word_t)cpu.pc);
  printf("mepc " FMT_WORD " mcause " FMT_WORD " mstatus " FMT_WORD " satp " FMT_WORD "\n",
         cpu.mepc, cpu.mcause, cpu.mstatus, cpu.satp);
}

word_t isa_reg_str2val(const char *s, bool *success) {
  if (*s == '$') s++;
  if (!strcmp(s, "zero")) s = "0";
  if (!strcmp(s, "fp")) s = "s0";
#define CSR(field) if (!strcmp(s, #field)) { *success = true; return cpu.field; }
  CSR(mepc) CSR(mcause) CSR(mstatus) CSR(mtvec) CSR(mscratch) CSR(satp) CSR(priv)
#undef CSR
  if (strcmp(s, "pc") == 0) {
    *success = true;
    return cpu.pc;
  }

  int index = -1;
  for (int i = 0; i < MUXDEF(CONFIG_RVE, 16, 32); i++) {
    if (strcmp(s, regs[i]) == 0 || (i == 0 && strcmp(s, "0") == 0)) {
      index = i;
      break;
    }
  }
  if (index < 0 && s[0] == 'x') {
    if (s[1] >= '0' && s[1] <= '9' && (!s[2] || (s[2] >= '0' && s[2] <= '9' && !s[3])))
      index = atoi(s + 1);
  }
  if (index >= 0 && index < ARRLEN(cpu.gpr)) {
    *success = true;
    return cpu.gpr[index];
  }
  *success = false;
  return 0;
}

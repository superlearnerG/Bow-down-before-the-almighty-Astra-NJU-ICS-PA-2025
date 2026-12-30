/***************************************************************************************
* Copyright (c) 2014-2024 Zihao Yu, Nanjing University
*
* NEMU is licensed under Mulan PSL v2.
* You can use this software according to the terms and conditions of the Mulan PSL v2.
* You may obtain a copy of the License at:
*          http://license.coscl.org.cn/MulanPSL2
*
* THIS SOFTWARE IS PROVIDED ON AN "AS IS" BASIS, WITHOUT WARRANTIES OF ANY KIND,
* EITHER EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE NON-INFRINGEMENT,
* MERCHANTABILITY OR FITNESS FOR A PARTICULAR PURPOSE.
*
* See the Mulan PSL v2 for more details.
***************************************************************************************/

#include "local-include/reg.h"
#include <cpu/cpu.h>
#include <cpu/decode.h>
#include <cpu/ifetch.h>
#include <memory/vaddr.h>

#define R(i) gpr(i)
#define Mr vaddr_read
#define Mw vaddr_write

static inline word_t imm_i(uint32_t inst) {
  return (word_t)SEXT(BITS(inst, 31, 20), 12);
}

static inline word_t imm_s(uint32_t inst) {
  uint32_t value = (BITS(inst, 31, 25) << 5) | BITS(inst, 11, 7);
  return (word_t)SEXT(value, 12);
}

static inline word_t imm_b(uint32_t inst) {
  uint32_t value = (BITS(inst, 31, 31) << 12) |
                   (BITS(inst, 7, 7) << 11) |
                   (BITS(inst, 30, 25) << 5) |
                   (BITS(inst, 11, 8) << 1);
  return (word_t)SEXT(value, 13);
}

static inline word_t imm_u(uint32_t inst) {
  return (word_t)(SEXT(BITS(inst, 31, 12), 20) << 12);
}

static inline word_t imm_j(uint32_t inst) {
  uint32_t value = (BITS(inst, 31, 31) << 20) |
                   (BITS(inst, 19, 12) << 12) |
                   (BITS(inst, 20, 20) << 11) |
                   (BITS(inst, 30, 21) << 1);
  return (word_t)SEXT(value, 21);
}

static word_t csr_read(uint32_t csr) {
  switch (csr) {
    case 0x180: return cpu.satp;
    case 0x300: return cpu.mstatus;
    case 0x304: return cpu.mie;
    case 0x343: return cpu.mtval;
    case 0x305: return cpu.mtvec;
    case 0x340: return cpu.mscratch;
    case 0x341: return cpu.mepc;
    case 0x342: return cpu.mcause;
    case 0xf14: return 0;
    default: panic("unknown CSR: 0x%x", csr);
  }
}

static void csr_write(uint32_t csr, word_t value) {
  switch (csr) {
    case 0x180: cpu.satp = value; break;
    case 0x300: cpu.mstatus = value; break;
    case 0x304: cpu.mie = value; break;
    case 0x343: cpu.mtval = value; break;
    case 0x305: cpu.mtvec = value; break;
    case 0x340: cpu.mscratch = value; break;
    case 0x341: cpu.mepc = value; break;
    case 0x342: cpu.mcause = value; break;
    default: break;
  }
}

static void execute_csr(Decode *s, uint32_t inst) {
  int rd = BITS(inst, 11, 7);
  int rs1 = BITS(inst, 19, 15);
  uint32_t csr = BITS(inst, 31, 20);
  uint32_t funct3 = BITS(inst, 14, 12);
  word_t old = csr_read(csr);
  word_t source = (funct3 & 4) ? (word_t)rs1 : R(rs1);
  word_t value = old;

  switch (funct3 & 3) {
    case 1: value = source; break;                 // CSRRW/CSRRWI
    case 2: if (source != 0) value = old | source; break; // CSRRS/CSRRSI
    case 3: if (source != 0) value = old & ~source; break; // CSRRC/CSRRCI
    default: INV(s->pc); return;
  }
  if (rd != 0) R(rd) = old;
  if ((funct3 & 3) == 1 || rs1 != 0) csr_write(csr, value);
}

static int decode_exec(Decode *s) {
  uint32_t inst = s->isa.inst;
  uint32_t opcode = BITS(inst, 6, 0);
  int rd = BITS(inst, 11, 7);
  int rs1 = BITS(inst, 19, 15);
  int rs2 = BITS(inst, 24, 20);
  uint32_t funct3 = BITS(inst, 14, 12);
  uint32_t funct7 = BITS(inst, 31, 25);
  word_t src1 = R(rs1);
  word_t src2 = R(rs2);
  word_t imm;

  s->dnpc = s->snpc;
  switch (opcode) {
    case 0x37: // LUI
      R(rd) = imm_u(inst);
      break;
    case 0x17: // AUIPC
      R(rd) = s->pc + imm_u(inst);
      break;
    case 0x6f: // JAL
      R(rd) = s->snpc;
      s->dnpc = s->pc + imm_j(inst);
      break;
    case 0x67: // JALR
      if (funct3 != 0) {
        INV(s->pc);
        break;
      }
      imm = imm_i(inst);
      R(rd) = s->snpc;
      s->dnpc = (src1 + imm) & ~(word_t)1;
      break;
    case 0x63: // conditional branches
      imm = imm_b(inst);
      {
        bool take = false;
        switch (funct3) {
          case 0: take = src1 == src2; break; // BEQ
          case 1: take = src1 != src2; break; // BNE
          case 4: take = (sword_t)src1 < (sword_t)src2; break; // BLT
          case 5: take = (sword_t)src1 >= (sword_t)src2; break; // BGE
          case 6: take = src1 < src2; break; // BLTU
          case 7: take = src1 >= src2; break; // BGEU
          default: INV(s->pc); break;
        }
        if (take) s->dnpc = s->pc + imm;
      }
      break;
    case 0x03: // loads
      imm = imm_i(inst);
      switch (funct3) {
        case 0: R(rd) = (word_t)(sword_t)(int8_t)Mr(src1 + imm, 1); break;
        case 1: R(rd) = (word_t)(sword_t)(int16_t)Mr(src1 + imm, 2); break;
        case 2: R(rd) = Mr(src1 + imm, 4); break;
        case 4: R(rd) = (word_t)Mr(src1 + imm, 1); break;
        case 5: R(rd) = (word_t)Mr(src1 + imm, 2); break;
        default: INV(s->pc); break;
      }
      break;
    case 0x23: // stores
      imm = imm_s(inst);
      switch (funct3) {
        case 0: Mw(src1 + imm, 1, src2); break;
        case 1: Mw(src1 + imm, 2, src2); break;
        case 2: Mw(src1 + imm, 4, src2); break;
        default: INV(s->pc); break;
      }
      break;
    case 0x13: // integer immediate operations
      imm = imm_i(inst);
      switch (funct3) {
        case 0: R(rd) = src1 + imm; break; // ADDI
        case 2: R(rd) = (sword_t)src1 < (sword_t)imm; break; // SLTI
        case 3: R(rd) = src1 < imm; break; // SLTIU
        case 4: R(rd) = src1 ^ imm; break; // XORI
        case 6: R(rd) = src1 | imm; break; // ORI
        case 7: R(rd) = src1 & imm; break; // ANDI
        case 1:
          if (funct7 != 0) INV(s->pc);
          else R(rd) = src1 << BITS(inst, 24, 20); // SLLI
          break;
        case 5:
          if (funct7 == 0) R(rd) = src1 >> BITS(inst, 24, 20); // SRLI
          else if (funct7 == 0x20) R(rd) = (word_t)((sword_t)src1 >> BITS(inst, 24, 20)); // SRAI
          else INV(s->pc);
          break;
        default: INV(s->pc); break;
      }
      break;
    case 0x33: // register operations, including M extension
      if (funct7 == 0x01) {
        switch (funct3) {
          case 0: R(rd) = src1 * src2; break; // MUL
          case 1: R(rd) = (word_t)(((int64_t)(sword_t)src1 * (int64_t)(sword_t)src2) >> 32); break;
          case 2: R(rd) = (word_t)(((int64_t)(sword_t)src1 * (uint64_t)src2) >> 32); break;
          case 3: R(rd) = (word_t)(((uint64_t)src1 * (uint64_t)src2) >> 32); break;
          case 4:
            if (src2 == 0) R(rd) = (word_t)-1;
            else if (src1 == (word_t)0x80000000 && src2 == (word_t)-1) R(rd) = src1;
            else R(rd) = (word_t)((sword_t)src1 / (sword_t)src2);
            break;
          case 5: R(rd) = src2 == 0 ? (word_t)-1 : src1 / src2; break;
          case 6:
            if (src2 == 0) R(rd) = src1;
            else if (src1 == (word_t)0x80000000 && src2 == (word_t)-1) R(rd) = 0;
            else R(rd) = (word_t)((sword_t)src1 % (sword_t)src2);
            break;
          case 7: R(rd) = src2 == 0 ? src1 : src1 % src2; break;
          default: INV(s->pc); break;
        }
      } else if (funct7 != 0 && !(funct7 == 0x20 && (funct3 == 0 || funct3 == 5))) {
        INV(s->pc);
      } else {
        switch (funct3) {
          case 0: R(rd) = funct7 == 0x20 ? src1 - src2 : src1 + src2; break;
          case 1: R(rd) = src1 << (src2 & 0x1f); break;
          case 2: R(rd) = (sword_t)src1 < (sword_t)src2; break;
          case 3: R(rd) = src1 < src2; break;
          case 4: R(rd) = src1 ^ src2; break;
          case 5:
            if (funct7 == 0) R(rd) = src1 >> (src2 & 0x1f);
            else if (funct7 == 0x20) R(rd) = (word_t)((sword_t)src1 >> (src2 & 0x1f));
            else INV(s->pc);
            break;
          case 6: R(rd) = src1 | src2; break;
          case 7: R(rd) = src1 & src2; break;
          default: INV(s->pc); break;
        }
      }
      break;
    case 0x0f: // FENCE is a no-op in the sequential emulator
      if (funct3 != 0 && funct3 != 1) INV(s->pc);
      break;
    case 0x73: // system and CSR instructions
      if (funct3 == 0) {
        if (inst == 0x73) {
          s->dnpc = isa_raise_intr(cpu.priv == 3 ? 11 : 8, s->pc);
        } else if (inst == 0x100073) {
          NEMUTRAP(s->pc, R(10));
        } else if (inst == 0x30200073) {
          cpu.priv = (cpu.mstatus >> 11) & 3;
          cpu.mstatus = (cpu.mstatus & ~0x1808u) | ((cpu.mstatus >> 4) & 8) | 0x80;
          if (cpu.priv != 3) cpu.mstatus &= ~(1u << 17);
          s->dnpc = cpu.mepc;
        } else if ((inst & 0xfe007fff) != 0x12000073) { // sfence.vma: no TLB
          INV(s->pc);
        }
      } else {
        execute_csr(s, inst);
      }
      break;
    default:
      INV(s->pc);
      break;
  }

  R(0) = 0;
  return 0;
}

int isa_exec_once(Decode *s) {
  s->isa.inst = inst_fetch(&s->snpc, 4);
  IFDEF(CONFIG_IRINGBUF, ring_push(s->pc, s->isa.inst));
  return decode_exec(s);
}

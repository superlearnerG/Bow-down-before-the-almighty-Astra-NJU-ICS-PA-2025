include $(NAVY_HOME)/scripts/riscv/common.mk
CFLAGS  += -march=rv32im_zicsr -mabi=ilp32 -mstrict-align
LDFLAGS += -melf32lriscv

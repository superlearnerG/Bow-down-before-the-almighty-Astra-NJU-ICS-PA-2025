# Local build entry. No submission hooks.
.DEFAULT_GOAL := build
JOBS ?= 8
ARCH := riscv32-nemu
NEMU := nemu/build/riscv32-nemu-interpreter
NANOS := nanos-lite/build/nanos-lite-$(ARCH).bin
.PHONY: build run test test-full test-game image nemu spike report count native-test
build: nemu image
nemu:
	$(MAKE) -s -C nemu pa_defconfig
	$(MAKE) -s -C nemu -j$(JOBS)
image:
	python3 tests/fixtures.py
	$(MAKE) -s -C nanos-lite -j$(JOBS) ARCH=$(ARCH) update
	$(MAKE) -s -C nanos-lite -j$(JOBS) ARCH=$(ARCH) insert-arg
run: build
	$(if $(filter 1,$(DISK)),diskimg=$(NAVY_HOME)/build/ramdisk.img) $(NEMU) -b -l nemu/build/nemu-log.txt $(NANOS)
spike:
	$(MAKE) -s -j$(JOBS) -C nemu/tools/spike-diff GUEST_ISA=riscv32
test test-full: build spike
	python3 tests/run.py $@
test-game: build
	python3 tests/run.py $@
count:
	python3 tests/count.py
native-test:
	python3 tests/native.py
report:
	python3 tests/report.py

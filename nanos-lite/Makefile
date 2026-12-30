HAS_NAVY = 1
VME = 1
RAMDISK_FILE = build/ramdisk.img
ifeq ($(DISK),1)
CFLAGS += -DUSE_DISK
ASFLAGS += -DUSE_DISK
endif

NAME = nanos-lite
SRCS = $(shell find -L ./src/ -name "*.c" -o -name "*.cpp" -o -name "*.S")
include $(AM_HOME)/Makefile

ifeq ($(ARCH),native)
ISA = am_native
else
INC_PATH += include $(NAVY_HOME)/libs/libc/include
endif

$(DST_DIR)/./src/resources.o: $(RAMDISK_FILE) force
$(DST_DIR)/./src/main.o $(DST_DIR)/./src/fs.o: force

ifeq ($(HAS_NAVY),)
files = $(RAMDISK_FILE) src/files.h src/syscall.h
# create an empty file if it does not exist
$(foreach f,$(files),$(if $(wildcard $f),, $(shell touch $f)))
else

ifeq ($(wildcard $(NAVY_HOME)/libs/libos/src/syscall.h),)
  $(error $$NAVY_HOME must be a Navy-apps repo)
endif

update:
	$(MAKE) -s -C $(NAVY_HOME) ISA=$(ISA) VME=1 ramdisk
	@ln -srf $(NAVY_HOME)/build/ramdisk.img $(RAMDISK_FILE)
	@ln -srf $(NAVY_HOME)/build/ramdisk.h src/files.h
	@ln -srf $(NAVY_HOME)/libs/libos/src/syscall.h src/syscall.h

.PHONY: update
endif

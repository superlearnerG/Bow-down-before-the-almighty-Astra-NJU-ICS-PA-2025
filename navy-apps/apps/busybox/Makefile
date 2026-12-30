REPO_PATH = repo
CONFIG_FILE = config/nanos-lite.config
PATCH_FILE = $(abspath patch/diff.patch)
ifeq ($(wildcard repo/include/busybox.h),)
  $(error Expected patched BusyBox 1_32_stable in $(REPO_PATH))
endif

NAME = busybox
include $(NAVY_HOME)/Makefile

ifeq ($(ISA), native)
CFLAGS += -I$(WORK_DIR)/include/native/
else
CFLAGS += -I$(WORK_DIR)/include/navy/ -D__GLIBC__ -fdata-sections -ffunction-sections -nostdlib
comma = ,
LDFLAGS := $(addprefix -Wl$(comma), $(LDFLAGS))
unexport LDFLAGS
unexport LINKAGE
endif

unexport CFLAGS
export CROSS_COMPILE

# The busybox Makefile can not correctly handle the dependency when
# $(LINKAGE) are updated. If it is the case, perform a fresh build.
$(REPO_PATH)/.config: $(CONFIG_FILE)
	cp $< $@

$(APP): force $(REPO_PATH)/.config
	LINKAGE="$(LINKAGE)" CFLAGS="$(CFLAGS)" LDFLAGS="$(LDFLAGS)" $(MAKE) -C $(REPO_PATH)
	cp $(REPO_PATH)/busybox $@

force: ;

menuconfig:
	$(MAKE) -C $(REPO_PATH) $@

install:
	LINKAGE="$(LINKAGE)" CFLAGS="$(CFLAGS)" LDFLAGS="$(LDFLAGS)" $(MAKE) -C $(REPO_PATH) CONFIG_PREFIX=$(NAVY_HOME)/fsimg $@

clean: clean-busybox

clean-busybox:
	$(MAKE) -C $(REPO_PATH) clean

.PHONY: force menuconfig clean-busybox

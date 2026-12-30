REPO_PATH = repo
ifeq ($(wildcard repo/include/palcommon.h),)
  $(error Expected NJU-ProjectN/pal-navy sources in $(REPO_PATH))
endif

NAME = pal
SRCS = $(shell find $(REPO_PATH)/src/ -name "*.c" -or -name "*.cpp")
INC_PATH = $(REPO_PATH)/include
LIBS += libminiSDL libfixedptc
include $(NAVY_HOME)/Makefile

install: install-file
init:;

install-file:
	@mkdir -p $(NAVY_HOME)/fsimg/share/games
	@if test -d repo/data; then ln -srfT repo/data $(NAVY_HOME)/fsimg/share/games/pal; fi

.PHONY: install-file init

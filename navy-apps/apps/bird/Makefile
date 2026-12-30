REPO_PATH = repo
ifeq ($(wildcard repo/include/BirdGame.h),)
  $(error Expected NJU-ProjectN/sdlbird sources in $(REPO_PATH))
endif

NAME = bird
SRCS = $(shell find $(REPO_PATH)/src/ -name "*.cpp")
INC_PATH = $(REPO_PATH)/include
LIBS += libminiSDL libSDL_image libfixedptc
include $(NAVY_HOME)/Makefile

install: install-file
init:;

install-file:
	@mkdir -p $(NAVY_HOME)/fsimg/share/games
	@if test -d repo/res; then ln -srfT repo/res $(NAVY_HOME)/fsimg/share/games/bird; fi

.PHONY: install-file init

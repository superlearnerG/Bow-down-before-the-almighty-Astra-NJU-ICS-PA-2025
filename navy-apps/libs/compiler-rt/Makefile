REPO_PATH = repo
ifeq ($(wildcard repo/LICENSE.TXT),)
  $(error Expected NJU-ProjectN/compiler-rt in $(REPO_PATH))
endif

NAME = compiler-rt
SRCS = $(shell find repo/ -name "*.c")
include $(NAVY_HOME)/Makefile

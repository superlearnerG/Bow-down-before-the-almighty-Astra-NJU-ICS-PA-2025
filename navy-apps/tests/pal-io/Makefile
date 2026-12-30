NAME = pal-io
SRCS = main.c palcommon.c
vpath palcommon.c $(NAVY_HOME)/apps/pal/repo/src/global
INC_PATH = $(NAVY_HOME)/apps/pal/repo/include
LIBS = libminiSDL libfixedptc
CFLAGS += -ffunction-sections -fdata-sections
LDFLAGS += $(WL)--gc-sections
include $(NAVY_HOME)/Makefile

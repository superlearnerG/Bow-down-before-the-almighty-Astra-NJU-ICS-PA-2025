NAME = relay
SRCS = main.c palcommon.c
vpath palcommon.c $(NAVY_HOME)/apps/pal/repo/src/global
INC_PATH = $(NAVY_HOME)/apps/pal/repo/include
LIBS = libminiSDL libfixedptc libndl
CFLAGS += -ffunction-sections -fdata-sections
LDFLAGS += $(WL)--gc-sections
include $(NAVY_HOME)/Makefile

RELAY = $(NAVY_HOME)/../fceux-am/nes/relay
install: install-art
.PHONY: install-art
install-art:
	@$(MAKE) -C $(RELAY) all
	@mkdir -p $(NAVY_HOME)/fsimg/share/games
	@ln -srfT $(RELAY)/build/relay.mkf $(NAVY_HOME)/fsimg/share/games/relay.mkf

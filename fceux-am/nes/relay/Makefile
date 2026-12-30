ROM := ../rom/relay.nes
SOURCE := $(shell find lib data config -type f) first_nes.s
.PHONY: all clean
all: $(ROM) build/relay.mkf

build/relay.mkf $(ROM) &: $(SOURCE) art.py Makefile
	@mkdir -p build ../rom
	python3 art.py tiles
	ca65 --cpu 6502 -g -o build/relay.o first_nes.s
	ld65 -C config/ines.cfg -o /dev/null -Ln build/relay.lbl build/relay.o
	python3 art.py pack

clean:
	rm -rf build
	rm -f $(ROM)

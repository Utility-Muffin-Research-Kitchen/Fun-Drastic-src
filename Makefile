# Fun Drastic — build the hook, then package it (Linux / macOS / WSL).
# Windows: use build.bat / pack.bat instead (same Docker underneath).
#
#   make image           build the toolchain image (once; needs Docker)
#   make leaf            build the Leaf hook   (64-bit)       -> build/leaf/
#   make brick           build the Brick hook  (64-bit)       -> build/brick/
#   make h700            build the H700 hook   (32-bit armhf) -> build/h700/
#   make rgdsplus        build the RG DS Plus hook (64-bit)   -> build/rgdsplus/
#   make test            check the LCD masks, pen and sound   (host SDL2)
#   make all             build every hook
#   make pack-<target>   assemble a package                  -> dist/<target>/
#
# The build logic lives in build.sh and the packaging in pack.sh — one source
# of truth, shared with the Windows wrappers. build.sh runs inside the image
# (it needs the cross-compilers) and picks the compiler from the target: a
# target folder with an `armhf` marker builds 32-bit (-DDRASTIC_ARM32), else
# 64-bit. Per-device settings: src/platforms/platform_<target>.h. See
# docs/BUILDING.md and CONTRIBUTING.md.

ROOT  := $(CURDIR)
IMAGE := fundrastic-build
DK     = docker run --rm --user root -v "$(ROOT)":/workspace $(IMAGE)

.PHONY: all image help leaf h700 brick rgdsplus test pack-leaf pack-h700 pack-brick

help:
	@echo "build:  make image | make leaf | make h700 | make brick | make rgdsplus | make all"
	@echo "pack:   make pack-leaf | make pack-h700 | make pack-brick"
	@echo "Windows: build.bat / pack.bat.  See docs/BUILDING.md."

all: leaf h700 brick rgdsplus

image:
	docker build -t $(IMAGE) toolchain/

leaf h700 brick rgdsplus:
	$(DK) bash /workspace/build.sh $@

test:
	mkdir -p build/test
	$(CC) -I$$(sdl2-config --prefix)/include $$(sdl2-config --cflags) \
	    tests/lcd_grid_test.c src/lcd_grid.c \
	    src/lcd_grid_mask.c src/lcd1x.c src/lcd3x.c \
	    -o build/test/lcd_grid_test $$(sdl2-config --libs) -lm
	./build/test/lcd_grid_test
	$(CC) -std=c11 -Wall -Wextra tests/pen_test.c -o build/test/pen_test
	./build/test/pen_test
	$(CC) -std=c11 -Wall -Wextra tests/sound_ring_test.c -o build/test/sound_ring_test
	./build/test/sound_ring_test

pack-leaf pack-h700 pack-brick:
	./pack.sh $(patsubst pack-%,%,$@)

# make         build/squares.dat from the release
# make film    ~/.cache/esg/compare.mp4, the film left and ours right
# make check   the test of the easing, then every picture against the film
# make count   the figures of docs/data.md
RELEASE = $(HOME)/.cache/esg/orig/x
WORK = $(RELEASE)/Bonus/Work_files
AVI = $(RELEASE)/HBC-00002_Elemental_Square_Garden_60fps.avi
SIDE = $(HOME)/.cache/esg/compare.mp4
PYTHON = nice -n 19 python3 -I
CC = gcc -O3 -march=native -ffast-math -Wall -Wextra

build/squares.dat: tools/convert.py tools/flatten.py tools/motion.py tools/aep.py tools/bitmap.py tools/original.py | build
	$(PYTHON) tools/convert.py $(WORK)/Elemental_Square_Garden_video.aep $(WORK)/Bitmaps $(AVI) $@

build/film: tools/film.c | build
	$(CC) -o $@ $< -lm

build/count: tools/count.c tools/film.c | build
	$(CC) -o $@ $< -lm

# the player's code on the PC, with the model of the 3D engine
PLAY = src/shapes.c src/lines.c src/engine.c tools/honig/model.c
build/play: tools/play.c $(PLAY) $(wildcard src/*.h tools/honig/*.h) | build
	gcc -g -O2 -DHOST -fno-math-errno -Wall -Wextra -Wno-parentheses -o $@ tools/play.c $(PLAY) -lm

# the 68k's. The Bartman/Abyss "Amiga C/C++" VSCode extension brings the compiler. -malign-int alone makes GCC pass each 32-bit argument in two halves
CROSS = $(lastword $(wildcard $(HOME)/.vscode/extensions/bartmanabyss.amiga-debug-*/bin/linux))/opt/bin/m68k-amiga-elf-
M68K = -m68060 -mhard-float -malign-int -mno-strict-align -O3 -fno-math-errno -ffinite-math-only -fno-signed-zeros -fno-trapping-math -nostdlib -fomit-frame-pointer \
  -fno-tree-loop-distribute-patterns -fsingle-precision-constant
flags:
	@echo $(M68K)
# no warning, no library, no jump that elf2hunk breaks, no instruction that a 68060 leaves to software: from Masagin
BAD = \s(fint\.|fintx|fmovecr|f[sd]?(sin|cos|tan|etox|log|mod|rem|scale|sgl)|(mul|div)[su]\.l .*,d[0-7],d[0-7]|movep)
build/render68k.elf: src/shapes.c src/lines.c src/engine.c $(wildcard src/*.h) | build
	$(CROSS)gcc $(M68K) -Wall -Wextra -Wno-parentheses -Werror -flto -flto-partition=one -Wl,--emit-relocs,-Ttext=0x1000,-e,shapes_open,-u,engine_open,-u,engine_picture,-u,engine_run $(filter %.c,$^) -o $@
	@! $(CROSS)objdump -d $@ | grep -E '$(BAD)' || { echo "$@: not for a 68060"; false; }
	@! $(CROSS)objdump -r $@ | grep R_68K_PC32 || { echo "$@: a jump that elf2hunk breaks"; false; }
build/engine.so: $(PLAY) $(wildcard src/*.h tools/honig/*.h) | build
	gcc -O2 -DHOST -fno-math-errno -w -shared -fPIC -o $@ $(PLAY) -lm

build:
	mkdir -p $@

film: build/film build/squares.dat
	$(PYTHON) tools/side.py $^ $(AVI) $(SIDE)

check: build/film build/squares.dat
	$(PYTHON) tests/test_motion.py
	$(PYTHON) tools/check.py $^ $(AVI)

count: build/count build/squares.dat
	nice -n 19 $^

.PHONY: film check count flags
.DELETE_ON_ERROR:

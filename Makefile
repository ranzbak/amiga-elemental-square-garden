# make         build/squares.dat from the release
# make amiga   build/Garden, the program for the Amiga; make dist: build/garden.zip with all that belongs to it
# make test    a quick one, a minute; make check is the long one
# make film    ~/.cache/esg/compare.mp4, the film left and ours right
# make engine  ~/.cache/esg/engine.mp4, the film left and the 3D engine's pictures right
# make aga     ~/.cache/esg/aga.mp4, the same with AGA's
# make check   the tests, then every picture of ours and of the engine against the film (half an hour)
# make count   the figures of docs/data.md
RELEASE = $(HOME)/.cache/esg/orig/x
WORK = $(RELEASE)/Bonus/Work_files
AVI = $(RELEASE)/HBC-00002_Elemental_Square_Garden_60fps.avi
SIDE = $(HOME)/.cache/esg/compare.mp4
SIDE_ENGINE = $(HOME)/.cache/esg/engine.mp4
SIDE_AGA = $(HOME)/.cache/esg/aga.mp4
# a python 3 with the module unicorn
UNICORN = $(HOME)/.cache/asd-meta/venv/bin/python3
PYTHON = nice -n 19 python3 -I
CC = gcc -O3 -march=native -ffast-math -Wall -Wextra

build/squares.dat: tools/convert.py tools/flatten.py tools/motion.py tools/aep.py tools/bitmap.py tools/original.py | build
	$(PYTHON) tools/convert.py $(WORK)/Elemental_Square_Garden_video.aep $(WORK)/Bitmaps $(AVI) $@

build/film: tools/film.c | build
	$(CC) -o $@ $< -lm

# what each shape is worth, so that the player need not draw it all
build/seen: tools/seen.c src/shapes.c src/shapes.h | build
	gcc -O3 -march=native -DHOST -fno-math-errno -Wall -Wextra -Wno-parentheses -Wno-unused-function -o $@ $< -lm
build/seen.dat: build/seen build/squares.dat
	nice -n 19 $^ $@
# the bitmaps for AGA
build/aga.dat: tools/agadat.py build/squares.dat
	OPENBLAS_NUM_THREADS=2 $(PYTHON) $^ $@
# squares.dat and seen.dat, as the player has them in memory
build/film.dat: build/squares.dat build/seen.dat
	cat $^ > $@

build/count: tools/count.c tools/film.c | build
	$(CC) -o $@ $< -lm

# the player's code on the PC, with the model of the 3D engine
PLAY = src/shapes.c src/lines.c src/engine.c tools/honig/model.c
build/play: tools/play.c $(PLAY) $(wildcard src/*.h tools/honig/*.h) | build
	gcc -g -O2 -DHOST -fno-math-errno -Wall -Wextra -Wno-parentheses -o $@ tools/play.c $(PLAY) -lm

# that draws each row, so that only what is left out can make a difference
build/play_exact: tools/play.c $(PLAY) $(wildcard src/*.h tools/honig/*.h) | build
	gcc -O2 -DHOST -DEXACT -fno-math-errno -w -o $@ tools/play.c $(PLAY) -lm

# and for AGA, 320x180
AGA = src/aga.c src/shapes_half.c src/lines_half.c
build/playaga: tools/playaga.c $(AGA) $(wildcard src/*.[ch]) | build
	gcc -g -O2 -DHOST -fno-math-errno -Wall -Wextra -Wno-parentheses -o $@ tools/playaga.c $(AGA) -lm
build/playaga_san: tools/playaga.c $(AGA) $(wildcard src/*.[ch]) | build
	gcc -g -O1 -fsanitize=address,undefined -fno-sanitize=shift -fno-sanitize-recover -DHOST -fno-math-errno -w -o $@ tools/playaga.c $(AGA) -lm

# the 68k's. The Bartman/Abyss "Amiga C/C++" VSCode extension brings the compiler. -malign-int alone makes GCC pass each 32-bit argument in two halves
TOOLS = $(lastword $(wildcard $(HOME)/.vscode/extensions/bartmanabyss.amiga-debug-*/bin/linux))
CROSS = $(TOOLS)/opt/bin/m68k-amiga-elf-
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
build/renderaga68k.elf: $(AGA) src/mem.c $(wildcard src/*.[ch]) | build
	$(CROSS)gcc $(M68K) -Wall -Wextra -Wno-parentheses -Werror -flto -flto-partition=one -Wl,--emit-relocs,-Ttext=0x1000,-e,aga_open,-u,aga_bitmaps,-u,aga_buffer,-u,aga_picture $(AGA) src/mem.c -o $@

# the program for the Amiga
amiga: build/Garden
build/Garden: build/garden.elf
	@! $(CROSS)objdump -d $< | grep -E '$(BAD)' || { echo "$<: not for a 68060"; false; }
	@! $(CROSS)objdump -r $< | grep R_68K_PC32 || { echo "$<: a jump that elf2hunk breaks"; false; }
	$(TOOLS)/elf2hunk $< $@ > /dev/null
build/garden.elf: src/amiga.c src/shapes.c src/lines.c src/engine.c src/mem.c $(AGA) $(wildcard src/*.h) | build
	$(CROSS)gcc $(M68K) -Wall -Wextra -Wno-parentheses -Wno-pointer-sign -Wno-volatile-register-var -Wno-array-bounds -Werror -g -flto -flto-partition=one -fwhole-program \
	  -Wl,--emit-relocs,-Ttext=0 $(filter %.c,$^) -o $@
# for any AGA machine from a 68020 on, without an FPU
build/BlitTest: src/blittest.c src/mem.c | build
	$(CROSS)gcc -m68020 -msoft-float -mno-strict-align -O2 -flto -fno-strict-aliasing -fno-tree-loop-distribute-patterns -nostdlib -fomit-frame-pointer -Wall -Wextra -Wno-parentheses -Wno-pointer-sign -Wno-volatile-register-var \
	  -Wno-array-bounds -Wno-missing-field-initializers -Werror -fwhole-program -Wl,--emit-relocs,-Ttext=0 $(filter %.c,$^) -o $@.elf
	@! $(CROSS)objdump -r $@.elf | grep R_68K_PC32 || { echo "$@: a jump that elf2hunk breaks"; false; }
	$(TOOLS)/elf2hunk $@.elf $@ > /dev/null
# the film's own track: it is the authors', as squares.dat is, and stays out of git
build/garden.pcm: | build
	nice -n 19 ffmpeg -nostdin -loglevel error -y -threads 1 -i $(AVI) -vn -f s16le -c:a pcm_s16le $@
build/mkmusic: tools/mkmusic.c src/adpcm.h | build
	gcc -O2 -Wall -Wextra $< -o $@
build/garden.snd: build/mkmusic build/garden.pcm
	nice -n 19 build/mkmusic 44100 < build/garden.pcm > $@
build/Garden.info: tools/mkicon.py | build
	$(PYTHON) $< build
dist: build/garden.zip
build/garden.zip: build/Garden build/BlitTest build/squares.dat build/seen.dat build/aga.dat build/garden.snd build/Garden.info src/ReadMe
	rm -rf build/dist $@; mkdir -p build/dist/Garden
	cp build/Garden build/BlitTest build/squares.dat build/seen.dat build/aga.dat build/garden.snd build/Garden.info src/ReadMe build/dist/Garden
	cp build/Drawer.info build/dist/Garden.info
	cd build/dist && nice -n 19 zip -qrX ../garden.zip Garden Garden.info
build/corner_test: tests/corner_test.c src/lines.c src/lines.h src/shapes.h | build
	gcc -g -O2 -DHOST -fno-math-errno -Wall -Wextra -Wno-parentheses -o $@ tests/corner_test.c src/lines.c -lm
build/machine_test: tests/machine_test.c src/machine.h src/adpcm.h | build
	gcc -g -O1 -fsanitize=address,undefined -fno-sanitize-recover -Wall -Wextra $< -lm -o $@
build/old_test: tests/old_test.c $(AGA) $(wildcard src/*.[ch]) | build
	gcc -g -O2 -DHOST -fno-math-errno -Wall -Wextra -Wno-parentheses -o $@ tests/old_test.c src/shapes_half.c src/lines_half.c -lm
test: build/corner_test build/machine_test build/old_test build/garden.snd build/garden.pcm build/Garden build/play build/play_san build/film.dat build/playaga build/playaga_san build/renderaga68k.elf build/aga.dat
	build/corner_test
	build/machine_test build/garden.snd build/garden.pcm
	nice -n 19 build/play_san build/film.dat 0 119 39.7 costs > /dev/null
	$(PYTHON) tests/test_changes.py build/play build/film.dat
	nice -n 19 build/playaga_san build/film.dat build/aga.dat 0 126 37.7 costs > /dev/null
	nice -n 19 build/old_test build/film.dat build/aga.dat 2.4
	nice -n 19 $(UNICORN) tools/agacheck.py build/renderaga68k.elf build/playaga build/film.dat build/aga.dat 0 367

build:
	mkdir -p $@

film: build/film build/squares.dat
	$(PYTHON) tools/side.py $^ $(AVI) $(SIDE)

engine: build/play build/film.dat
	$(PYTHON) tools/side.py $^ $(AVI) $(SIDE_ENGINE) 1

aga: build/playaga build/film.dat build/aga.dat
	$(PYTHON) tools/side.py build/playaga build/film.dat $(AVI) $(SIDE_AGA) build/aga.dat

# the same with checks of each access, for some pictures of each part
build/play_san: tools/play.c $(PLAY) $(wildcard src/*.h tools/honig/*.h) | build
	gcc -g -O1 -fsanitize=address,undefined -fno-sanitize=shift -fno-sanitize-recover -DHOST -fno-math-errno -w -o $@ tools/play.c $(PLAY) -lm

check: build/corner_test build/film build/film.dat build/play build/play_exact build/play_san build/render68k.elf build/engine.so build/playaga build/renderaga68k.elf build/aga.dat
	build/corner_test
	$(PYTHON) tests/test_motion.py
	$(PYTHON) tests/test_times.py build/play build/film.dat
	$(PYTHON) tests/test_seen.py build/play_exact build/squares.dat build/film.dat
	nice -n 19 build/play_san build/film.dat 0 80 59.7 costs > /dev/null
	nice -n 19 $(UNICORN) tools/enginecheck.py build/render68k.elf build/engine.so build/film.dat 0 67
	$(PYTHON) tools/check.py build/film build/squares.dat $(AVI)
	$(PYTHON) tools/check.py build/film build/squares.dat $(AVI) build/play build/film.dat
	nice -n 19 $(UNICORN) tools/agacheck.py build/renderaga68k.elf build/playaga build/film.dat build/aga.dat 0 37.7
	$(PYTHON) tools/check.py build/film build/squares.dat $(AVI) build/playaga build/film.dat build/aga.dat

count: build/count build/squares.dat
	nice -n 19 $^

.PHONY: film engine aga check count flags amiga dist test
.DELETE_ON_ERROR:

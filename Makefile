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

build:
	mkdir -p $@

film: build/film build/squares.dat
	$(PYTHON) tools/side.py $^ $(AVI) $(SIDE)

check: build/film build/squares.dat
	$(PYTHON) tests/test_motion.py
	$(PYTHON) tools/check.py $^ $(AVI)

count: build/count build/squares.dat
	nice -n 19 $^

.PHONY: film check count
.DELETE_ON_ERROR:

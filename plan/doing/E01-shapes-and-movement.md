# E01 Shapes and movement as a data file, and a film from it on the PC

## Goal
`tools/convert.py` turns the After Effects project into `build/squares.dat` (docs/design.md, "The data file"); `tools/film.py` or a small C program draws any picture from only that file. With E02: the comparison with the 60 fps film.

## Acceptance
- Position, scale, rotation, opacity, anchor, parents, in and out points, time stretch, nested compositions, masks, track mattes, inverting layers and the outlines of texts are read from the .aep, with the easing between keys (temporal and spatial). Whatever is not supported is named by the tool, never skipped in silence.
- `make check` compares pictures over the whole film at 1280x720 or 640x360 and prints the difference per part. Goal: edges within one pixel at 640x360 wherever nothing turns fast; every part that misses it is listed with its reason.
- The data file's size, shapes, uses and the most spans, edges and pixels changed in a picture are counted: E03 is designed from that.
- Side by side film for Paul: `~/.cache/esg/compare.mp4`, film left, ours right.

## Notes
- Input: `~/.cache/esg/orig/x` (the release, read only). `~/.cache/esg/tools/aep.py` walks the file and lists layers and keys; the values are in `ldat` with `lhd3` as header, layers in `ldta`.

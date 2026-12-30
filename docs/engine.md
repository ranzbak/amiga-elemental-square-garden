# How the Honig 3D engine draws a picture

`engine_picture(time, at, pitch)` makes the lists, `engine_run()` gives them to the engine and waits. `time` is any time, in pictures of 1/60 s; it may go back. The whole picture is drawn each time, so it
does not matter what the buffer held. Only what Maggie 3D has is used: spans of a texture, copied, added or multiplied, with one light that changes evenly along the span.

| file | what |
|---|---|
| `src/shapes.c` | which shapes are there at a time, where they are while the shutter is open, their order, and what is hidden by a shape over all of the picture. For both ways to draw (E04) |
| `src/lines.c` | those shapes as lines of grey, row by row, with soft edges and blur; what lies under a shape that covers it is not worked out. For both ways |
| `src/engine.c` | the lines as spans, textures and where they go, the registers |
| `tools/honig/model.c` | the engine on the PC: from Masagin |

## Each kind of shape

**Upright squares, still or moving.** The CPU flattens all of them into one line of grey for each row; where shapes end or are blurred the grey runs evenly from one point to the next. Each such piece is
one span, copied: a white texture of one colour, and the light on it starts at the grey and changes evenly. So each pixel is written once however many shapes lie there, opacity needs no pass of its own, and
blur along a row is exact but for its bend (a shape has two or three places while the shutter is open). Blur up and down is another grey in each row.
A row is ten columns of 64 pixels. Only columns in which something changes from one row to the next are worked out again, and the engine draws the same spans for all the rows between.

**Turned squares.** In the lines, too. A still one has edges a pixel wide at least. A moving one is looked at every 12 pixels of its way (6 at AGA's 320x180) (if it is thin, every 0.4 of its shorter side), eight (16) times for each of its straight pieces at most; from look to look its sides move evenly.

**What is not drawn.** Most of the hundreds of shapes in a full picture make no difference in it. `tools/seen.c` finds out on the PC, in one to two minutes, in which pictures each use does, and writes `build/seen.dat` (next section).
Without that file what lies under all of one of the eight largest squares is still left out, but the player works out where all shapes are.
A shape that goes less than 1/32 pixel a picture takes steps of that size, with a look at its place in the file for each step only. The steps are fixed in the film's time, so a time gives the same picture however one gets there.

**Fast shapes in full pictures.** If many blurred rows meet, squares that move up or down or turn are worked out for two to six rows at a time (`WORK` in `src/lines.c`), all of them in the same rows, for each row in which one changes is a new line.
What stands still, and outlines, always keep each row. With more than 64 shapes (`FEW`) the CPU's time goes into the shapes themselves, and then
- up to twelve rows are taken at a time;
- if more than 64 of them go round a bend, all do so straight on;
- what is smaller than 0.15 of its way is left out, for it is hardly seen (`seen.dat` has none of these);
- turned squares get fewer looks, and one that stays with its way inside 8 x 8 pixels is drawn as that box, as much fainter.

**Outlines (texts) that are there for ten pictures or more** in one size, white or black, are textures, made once at the start (DXT1, 512 texels wide tiles). The first is made for the fraction of a pixel at which
the outline stands the longest, and is sharp there. If the outline moves there are more of them, each with fewer texels along the way than the one before: stretched back by the engine's filter they are its blur.
White over black is one pass, added. Over anything else a second texture takes away what is under it first (multiplied by white less the outline). Black is that second texture alone.

**Other outlines** (they change size or turn, or are there for a few pictures) are edges, and go into the lines. If they move they are drawn as up to three copies for each of their straight pieces, ten pixels or more from one to the next, each blurred along the row.

**Photos, the donut and the cheese** are DXT1 textures with the filter on, copied; two that fade into each other are the lines below, darker, and the photo added.

**Colour** (red rectangles, for two pictures at a time, in the city) is a rectangle of the white texture with the engine's colour register.

**A fade of all of the picture** is no pass: it changes the greys of the lines and the light of the textures.

The engine cuts light off to 565; so the lines' greys go from 3 to 253 instead of 0 to 255, which makes the cut a rounding.

## seen.dat: which shapes count
The player wants it right behind `squares.dat` in memory and gives `shapes_open()` the size of both. Big endian: `ESGV`; the size of the `squares.dat` that it was made from; the number of runs; then 10 bytes a run, in the order of
their first pictures and in each of those back to front: the first picture, how many, the use, how many of the use's nodes are over by then, the level. 7395 runs for the 7923 uses, 73,962 bytes.
- A use counts in a picture if, at one of four moments up to the next picture, it has a pixel that nothing opaque hides and that has another colour without it. Soft edges count; but where a still shape lies upon one of its
  own colour with the same edge, the bit that the edge gets lighter or darker does not, if it is less than a quarter of white.
- In pictures with more than 64 shapes the ones smaller than 0.15 of their way do not count: the player leaves them out anyway.
- It is decided for all four moments at once, and with and without the strobes, as the Amiga program leaves them out. While the title's 60 is there all counts, for the program draws over it.
- The level says how much the use stands out: 1 + 8 log2(1 + pixels x contrast), up to 144; 255: always wanted. It is the most of a run, and of the runs less than a second from it. Small ones side by side stand out together: those within
  20 pixels that stand out no more than it does count for a quarter each.
- `shapes_limits` is a list of pictures with a level: what is there in one of these pictures and stands out less is left out, in all of its run, so that nothing goes on and off. The engine has one entry, the end of the city
  (2968 to 3007) with level 9, one pixel of white on black. AGA has its own list, level 30 for the whole film ([aga.md](aga.md)).

`tests/test_seen.py` draws the film with and without the file, every row and without a limit, at 2790 times of which most lie between two pictures, with the strobes and without them.

## For the Amiga program (E05)
- `engine_picture()` works out the lists before anything is known of the engine; `engine_run()` finds out at its end if the engine stops (0: it did not). Look that the engine is there and works before the first picture, so that no
  lists are made that nobody draws (Masagin's board run, 2026-12-29).
- `seen.dat` belongs beside `squares.dat` on the card; the program loads both (`film_load()` in `src/amiga.c`) and goes without it, slower.
- With P96 on this board `ChangeScreenBuffer` waits for nothing (the same board run). So with three buffers, wait until 20 ms after the flip before the last one, and only then draw into the next buffer. This rule is not proven on the board yet.
- `engine_open()` makes 12.1 MB of textures. Simulated: outline 4 (199 KB) 20.2 M clocks, photo 400 (186 KB) 11.0 M. By size that is about 8 s for all of them at 113.44 MHz. If that is too long the converter can store them ready made.

## What a picture costs
Millions of clocks (113.44 a second; 2.27 are 1/50 s, 5.67 are 1/20 s): half of the pictures cost less than the first figure, 95 % less than the second, the third is the worst. `tools/costs.py build/play build/film.dat tools/bench/clocks.txt` makes the table.

| part | pictures | engine | CPU | both | worst at | % within 1/50 s | the same, CPU x 1.22 | % within 1/20 s, CPU x 1.22 |
|---|---|---|---|---|---|---|---|---|
| logo, titles | 0-424 | 0.56 / 0.62 / 0.96 | 0.06 / 0.09 / 4.07 | 0.60 / 0.75 / 4.60 | 422 | 98.6 | 98.6 | 100.0 |
| boxes | 425-1349 | 0.46 / 0.52 / 0.56 | 0.17 / 0.98 / 2.67 | 0.63 / 1.49 / 3.15 | 425 | 99.9 | 99.8 | 100.0 |
| bowling ball | 1350-1882 | 0.47 / 0.61 / 0.63 | 0.98 / 1.81 / 2.59 | 1.45 / 2.40 / 3.17 | 1701 | 93.2 | 83.5 | 100.0 |
| four squares | 1883-2190 | 0.44 / 0.54 / 1.23 | 0.04 / 1.24 / 3.04 | 0.51 / 1.79 / 4.08 | 2155 | 96.8 | 95.8 | 100.0 |
| wave of squares | 2191-2255 | 0.50 / 0.54 / 0.57 | 1.06 / 1.70 / 1.76 | 1.56 / 2.20 / 2.26 | 2237 | 100.0 | 78.5 | 100.0 |
| rolling boxes | 2256-2695 | 0.46 / 0.61 / 1.10 | 0.59 / 1.98 / 3.64 | 1.03 / 2.60 / 4.74 | 2665 | 93.4 | 92.0 | 100.0 |
| city | 2696-3019 | 0.61 / 0.79 / 1.53 | 1.83 / 2.90 / 4.90 | 2.45 / 3.60 / 6.10 | 2875 | 42.9 | 29.3 | 98.8 |
| big box | 3020-3441 | 0.41 / 0.51 / 0.52 | 0.26 / 2.00 / 2.08 | 0.67 / 2.49 / 2.59 | 3256 | 86.7 | 69.4 | 100.0 |
| grid of squares | 3442-3571 | 0.63 / 0.80 / 0.80 | 0.25 / 0.44 / 0.44 | 0.88 / 1.24 / 1.24 | 3498 | 100.0 | 100.0 | 100.0 |
| squares in squares | 3572-3758 | 0.53 / 0.61 / 0.61 | 0.21 / 2.44 / 2.44 | 0.74 / 3.04 / 3.04 | 3746 | 83.4 | 78.6 | 100.0 |
| photos | 3759-3872 | 0.86 / 1.36 / 1.81 | 0.01 / 0.02 / 2.44 | 0.87 / 1.37 / 3.52 | 3760 | 97.4 | 97.4 | 100.0 |
| corridor | 3873-3986 | 0.70 / 0.79 / 0.82 | 0.59 / 2.31 / 3.11 | 1.37 / 3.07 / 3.83 | 3883 | 77.2 | 67.5 | 100.0 |
| texts | 3987-4530 | 0.54 / 1.09 / 1.35 | 0.01 / 1.44 / 3.80 | 0.57 / 1.89 / 4.26 | 4326 | 97.6 | 95.2 | 100.0 |
| cheese | 4531-4744 | 0.42 / 1.51 / 1.51 | 0.02 / 0.08 / 0.08 | 0.45 / 1.58 / 1.58 | 4655 | 100.0 | 100.0 | 100.0 |
| whole film | 0-4744 | 0.47 / 0.86 / 1.81 | 0.15 / 2.01 / 4.90 | 0.69 / 2.58 / 6.10 | 2875 | 91.7 | 86.9 | 99.9 |

- **Measured on the board:** what a span costs (Masagin's CardCost), 24 clocks more for its registers (the engine's time per part in Garden's STATS against the spans' own), and that lists take 1.22 times as long as simulated (Masagin). Not measured: spans under 8 pixels, short
  ones that are added or multiplied, and the light's change along a span; the model takes them to be as the others.
- **Counted:** the spans of all 4745 pictures.
- **Simulated:** the CPU's clocks for the 46 pictures of `tools/bench/clocks.txt`, on the core in RTL with the board's memory (28 clocks to the first beat), each after the picture before it. The dearest ones by all counts are among them.
- **Fitted:** the CPU's clocks for all others, a sum over counts that is off by 10 % in the middle and by up to 34 % for the 46.
- With CPU x 1.22, four single pictures take more than 1/20 s, and none more than 1/15 s: 2835, 2875, 2909 and 2915 (6.1 to 7.1 M), each a jump in the city, where all of up to 460 shapes begin a new way at once and are blurred over half of the picture.
- Garden on the board before `seen.dat` (commit 2e29572, 2026-12-30, 3773 pictures in the whole film): 47.6 pictures a second, lists 5.7 ms and engine 4.8 ms a picture, 12 pictures over 1/20 s, 3 over 1/15 s, the slowest 70.8 ms at 49.7 s. Simulated then and now: 2989 8.02 and 3.67 M,
  2254 5.72 and about 1.4 M, 3759 4.61 and 2.12 M. The build with `seen.dat` has not been on the board.

## How near it is to the film
`make check` compares all 4745 pictures with the film: mean difference 0.551 of 255 (the exact drawing on the PC: 0.310), 75 pictures with more than 1 % of the picture off by more than a pixel. `tools/check.py` lists them with the reasons:
- 28 in the city's jumps (2723-2930), at worst 15.8 % (2915), and 2669, 3002: many fast shapes, see "Fast shapes in full pictures".
- 15 where the exact drawing misses it, too: 1889-1890, a composition that turns 90 degrees in one picture (42.6 %); 3759-3761, a photo's Unsharp Mask while it fades in (31 %); blur that is denser at one end.
- 23 with quick texts (325-327, 4166-4171, 4222-4232, 4293-4295, 4321-4322; at worst 4.2 %): textures blurred by the nearest of some sizes.
- 7 with fast shapes at a few rows at a time (2151, 2156, 3880-3889; at worst 3.8 %).

The 68k's code gives the PC's pictures to the pixel in 71 pictures all over the film, and stores nothing but the engine's registers while the engine works (`tools/enginecheck.py`).

## Not tried
- The jumps: at a time between the last picture before a jump and the first one after it the shapes' ways are a mix of both, so `seen.dat` has to keep shapes that are too faint to see in the jump itself. If the player held such a picture's time to a whole one,
  2875 could do without 285 of its 409 shapes and 2915 without 354 of 462.
- The engine could get blurred shapes one over the other, back to front, instead of one line made of all. But Maggie 3D has no mix of old and new: each soft edge would be two passes (a multiply and an add) of short spans.

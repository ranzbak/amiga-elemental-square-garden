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

**Turned squares.** In the lines, too. A still one has edges a pixel wide at least. A moving one is looked at every 12 pixels of its way (if it is thin, every 0.4 of its shorter side), eight (16) times for each of its straight pieces at most; from look to look its sides move evenly.

**What is not worked out.** What lies under all of one of the eight largest squares (40 pixels or more, opaque, moving or not) is left out before the lines are made: in the wave of squares that is 627 of 738 shapes.
A shape that goes less than 1/32 pixel a picture takes steps of that size, with a look at its place in the file for each step only. The steps are fixed in the film's time, so a time gives the same picture however one gets there.

**Fast shapes in full pictures.** If many blurred rows meet, squares that move up or down or turn are worked out for two to six rows at a time (`WORK` in `src/lines.c`), all of them in the same rows, for each row in which one changes is a new line.
What stands still, and outlines, always keep each row. With more than 64 shapes (`FEW`) the CPU's time goes into the shapes themselves, and then
- up to twelve rows are taken at a time;
- if more than 64 of them go round a bend, all do so straight on;
- what is smaller than 0.15 of its way is left out, for it is hardly seen;
- turned squares get fewer looks, and one that stays with its way inside 8 x 8 pixels is drawn as that box, as much fainter.

**Outlines (texts) that are there for ten pictures or more** in one size, white or black, are textures, made once at the start (DXT1, 512 texels wide tiles). The first is made for the fraction of a pixel at which
the outline stands the longest, and is sharp there. If the outline moves there are more of them, each with fewer texels along the way than the one before: stretched back by the engine's filter they are its blur.
White over black is one pass, added. Over anything else a second texture takes away what is under it first (multiplied by white less the outline). Black is that second texture alone.

**Other outlines** (they change size or turn, or are there for a few pictures) are edges, and go into the lines. If they move they are drawn as up to three copies for each of their straight pieces, ten pixels or more from one to the next, each blurred along the row.

**Photos, the donut and the cheese** are DXT1 textures with the filter on, copied; two that fade into each other are the lines below, darker, and the photo added.

**Colour** (red rectangles, for two pictures at a time, in the city) is a rectangle of the white texture with the engine's colour register.

**A fade of all of the picture** is no pass: it changes the greys of the lines and the light of the textures.

The engine cuts light off to 565; so the lines' greys go from 3 to 253 instead of 0 to 255, which makes the cut a rounding.

## For the Amiga program (E05)
- `engine_picture()` works out the lists before anything is known of the engine; `engine_run()` finds out at its end if the engine stops (0: it did not). Look that the engine is there and works before the first picture, so that no
  lists are made that nobody draws (Masagin's board run, 2026-12-29).
- With P96 on this board `ChangeScreenBuffer` waits for nothing (the same board run). So with three buffers, wait until 20 ms after the flip before the last one, and only then draw into the next buffer. This rule is not proven on the board yet.
- `engine_open()` makes 12.1 MB of textures. Simulated: outline 4 (199 KB) 20.2 M clocks, photo 400 (186 KB) 11.0 M. By size that is about 8 s for all of them at 113.44 MHz. If that is too long the converter can store them ready made.

## Not tried
In the slowest pictures (jumps in the city) the CPU's lists take most of the time and the engine has room left. The engine could get blurred shapes one over the other, back to front, instead of one line made of all.
But Maggie 3D has no mix of old and new: each soft edge would be two passes (a multiply and an add) of short spans, and working out where the blurred edges are, a third of the CPU's time or more there (picture 2875), would stay.

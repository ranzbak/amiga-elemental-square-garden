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

**Fast shapes in full pictures.** If many blurred rows meet, squares that move up or down or turn are worked out for two to six rows at a time (`WORK` in `src/lines.c`). What stands still, and outlines, always keep each row.

**Outlines (texts) that are there for ten pictures or more** in one size, white or black, are textures, made once at the start (DXT1, 512 texels wide tiles). The first is made for the fraction of a pixel at which
the outline stands the longest, and is sharp there. If the outline moves there are more of them, each with fewer texels along the way than the one before: stretched back by the engine's filter they are its blur.
White over black is one pass, added. Over anything else a second texture takes away what is under it first (multiplied by white less the outline). Black is that second texture alone.

**Other outlines** (they change size or turn, or are there for a few pictures) are edges, and go into the lines. If they move they are drawn as up to six copies for each of their straight pieces, ten pixels or more from one to the next, each blurred along the row.

**Photos, the donut and the cheese** are DXT1 textures with the filter on, copied; two that fade into each other are the lines below, darker, and the photo added.

**Colour** (red rectangles, for two pictures at a time, in the city) is a rectangle of the white texture with the engine's colour register.

**A fade of all of the picture** is no pass: it changes the lines and the light of the textures.

The engine cuts light off to 565; so the lines' greys go from 3 to 253 instead of 0 to 255, which makes the cut a rounding.

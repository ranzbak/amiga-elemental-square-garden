# The data file and the project it comes from

`make` builds `build/squares.dat` (8,337,608 bytes) from the release; `make film`, `make check` and `make count` use it. The film draws from this file alone. It holds the film's own pictures of the cheese and of the photos, so it is not in git and must not be published.

## squares.dat
Big endian. All parts, and all 32-bit values, are at multiples of 4. Offsets count from the start of the file. The film's plane is 1280x720 with y down; a player at 640x360 halves the places. A *picture* is 1/60 s; picture 0 is the film's first.

| Header | | |
|---|---|---|
| 0 | u32 | `ESGS` |
| 4 | u16 | version, 1 |
| 6 | u16 | pictures a second, 60 |
| 8, 10 | u16 | width and height of the plane, 1280 and 720 |
| 12 | u32 | pictures in the film, 4745 |
| 16, 20 | u32 | number of shapes, offset of the shape table |
| 24, 28 | u32 | number of uses, offset of the use table |
| 32 | u32 | offset of the start table: u16 use numbers, sorted by first picture |
| 36, 40 | 16.16 | shutter open and close, in pictures after the picture's own time: 200/360 and 400/360 |
| 44 | u32 | size of the file |

**Shape**, 8 bytes: u32 offset, u16 contours, u16 points in all contours. Every shape lies in a square of 0..1 by 0..1.
- Shape 0 is that square itself, with 0 contours. 7413 of the 7923 uses are of it.
- An outline has at its offset one u16 per contour with its number of points (an even number of these, the last may be 0), then the points as s16 x, y with 16384 = 1. Curves are already straight pieces. Outer contours and holes run in opposite directions, so nonzero and even-odd filling give the same.
- For a use with BITMAP the two u16 are width and height. At the offset are 256 colours as u32 00RRGGBB, then one byte a pixel, row by row.

**Use**, 20 bytes: a shape with a colour for a number of pictures. The use table is in drawing order, back to front. The screen starts black.

| 0 | u16 | shape |
|---|---|---|
| 2 | u16 | flags |
| 4 | u32 | colour 00RRGGBB |
| 8, 10 | u16 | first picture, number of pictures |
| 12 | u32 | offset of its track |
| 16 | u32 | 0 |

| Flag | | |
|---|---|---|
| 1 | UPRIGHT | a full square or a bitmap that stands upright at every moment, width and height never negative: a plain rectangle |
| 2 | OPAQUE | opacity 1 in all its pictures |
| 4 | BLUR | it moves while the shutter is open: two places per node |
| 8 | FADES | nodes have an opacity |
| 16 | TURNS | nodes have b and c |
| 32 | ADDS | colour times opacity is added to what is there, up to 255 |
| 64 | BITMAP | the shape is a picture |
| 128 | BENT | with BLUR: three places per node, and when the middle one is |

**Track**: nodes, all of one length in one use. Between two nodes every value runs in a straight line; `count` 0 is the last node.

| u16 | picture |
|---|---|
| u16 | count: pictures to the next node |
| 1, 2 or 3 places | shutter open; with BENT the bend; with BLUR shutter close |
| 16.16 | with BENT: the part of the open time that lies before the bend, 0..1 |
| 16.16 | with FADES: opacity, 0..1 |

A place is 16.16 values x, y, a, d and with TURNS also b, c. It is the shape's one affine transform: a point (u, v) of the square of 0..1 is at X = x + a*u + c*v, Y = y + b*u + d*v. Texture coordinates per pixel and row are its inverse.
A blurred shape moves straight and evenly from the first place to the bend and from there to the last; its cover is the mean over that time. A player without blur can use the first place.
A track is off by at most 1/16 pixel of 1280x720 and 1/512 of opacity (the converter's own limits, PLACE and FADE).

## aga.dat
The film's bitmaps once more, for AGA: 320x180, 256 colours, made from `squares.dat` by `tools/agadat.py`. Big endian. `ESGA`, the size of the `squares.dat` that it was made from, how many bitmaps, then 24 bytes for each:

| | |
|---|---|
| u16 | the shape in `squares.dat` |
| u16 | if it fades over another bitmap, that one's shape; else 0 |
| 4 x u16 | x, y, width, height in pixels of 320x180; x and the width are multiples of 4 |
| u32 | where in the file its pixels are, a byte each |
| u32 | where its 256 colours are, `00RRGGBB` each |
| u32 | where the 256 colours are that show the other one with the same pixels |

A grey bitmap has its greys as pixels, so several can be mixed byte by byte. Those with colours that are there at the same time share a palette. The two of the donut are one picture of pairs: a pixel's number stands for a
colour of the one and a colour of the other, and a fade from one to the other changes the palette alone. The first colour is black and the last one white.
50 bitmaps, 10 of them grey, one pair, four palettes: 1,208,039 bytes. It is made of the authors' film, as `squares.dat` is.

## How the .aep is read
After Effects CS3, `RIFX`: big-endian chunks as in IFF. Only what this project uses is read. Found by comparing with the film unless it says stored.

- `Item` of kind 4 is a composition: `cdta` has 30720 time units a second at 8, and width and height at 140. Kind 7 is a source: a solid's colour is in `opti`, a photo's name in `alas`.
- `ldta`, a layer: id at 0, start 12, in 20, out 28 (ratios), stretch i32 at 8 over u32 at 108, switches at 37..39, source 40, blend mode 99 (2 normal, 4 add), matte 107, type 131, parent 132.
- Properties: `tdmn` has the name, `tdbs` the value (`cdat`) or the keys (`lhd3` with count at 10 and size at 18, `ldat`). Key: i32 time, ease in, ease out (1 linear, 2 bezier, 3 hold), then value, speed in, influence in, speed out, influence out. Positions have the length of the way, speeds and influences along it, the value and the two tangents. Our lengths of the ways are the stored ones within 0.02 pixel.
- Key times are in units of the composition; the property's own rate is in `tdb4` at 12 and differs from 30720 where a layer is stretched. Layer time = (time - start) / stretch. Speeds are per unit of layer time.
- Easing between two keys is a cubic bezier in time and value: x1 = influence, y1 = speed * influence * dt. The linear side of a key has the mean speed and influence 1/6; what is stored there is not used.
- Anchor points and mask outlines are in parts of the source's size. Default position is the middle of the composition, default anchor the middle of the source, 0 for nulls and outlines.
- A layer is on from the first picture at or after its in point, until before its out point. Nested compositions cut at their edges.
- Motion blur: the shutter opens 200/360 of a picture after the picture's time and closes at 400/360 (stored: angle and phase 200). In a stretched composition the open time is stretched too.
- A composition that plays backwards is two pictures early, with the shutter forward.
- Effects: Levels, Hue/Saturation, Curves and Invert are read with their settings. Curves is a stored table. Unsharp Mask is Pillow's with the stored radius and amount. Ripple's settings are read, its formula is fitted to the film's ground line: 0.35 * height * (1 - r/reach)^1.5 * cos(pi*r/width + phase - speed*time), 0.16 pixel of 1280x720 mean difference on the nearest three quarters of the columns (the rest is behind boxes).
- A composition that fades and has nothing behind it is drawn whole, with black of rising opacity over it.
- The .avi leaves out pictures that are equal to the one before, and its time stamps then belong to the last of the equal ones; `tools/original.py` puts them back.

From the film, not from the project: all pictures from 4531 on (the cheese with its counter), kept as the rectangles that change.

Not supported, and named by the converter when it runs: Mesh Warp on the last photo. The converter names every other effect, expression, layer style, blend mode, matte, 3D or adjustment layer and every other setting in use that it does not read; the 747 layers that the film uses have none. Hidden layers, guides, nulls (as parents they count) and the music are left out on purpose.

## Counts
Counted by `make count` in the data file at 640x360, all 4745 pictures. A run is a row of touching pixels of one shape. Pixels and runs are of the whole picture, back to front, overdraw included.

| in one picture | median | worst | picture | time |
|---|---|---|---|---|
| shapes visible | 6 | 478 | 2989 | 49.82 s |
| of them turned or curved | 1 | 113 | 2988 | 49.80 s |
| edges of those | 4 | 4622 | 4227 | 70.45 s |
| shapes that move over 1 pixel in the shutter | 0 | 457 | 2915 | 48.58 s |
| pixels, all shapes whole | 130469 | 1965772 | 3034 | 50.57 s |
| runs, all shapes whole | 866 | 18313 | 2269 | 37.82 s |
| pixels, without fully hidden shapes | 129078 | 1382400 | 3800 | 63.33 s |
| runs, without fully hidden shapes | 744 | 14600 | 2875 | 47.92 s |
| pixels, hidden parts cut away too | 108526 | 1382400 | 3800 | 63.33 s |
| runs, hidden parts cut away too | 779 | 14549 | 2875 | 47.92 s |
| pixels in blurred edges, upright | 0 | 601200 | 2915 | 48.58 s |
| pixels in blurred edges, turned | 0 | 198656 | 4229 | 70.48 s |
| colours of shapes | 1 | 4 | 2728 | 45.47 s |
| pixels different from the picture before | 5375 | 230400 | 11 | 0.18 s |
| pixels different from the one two before | 9843 | 230400 | 11 | 0.18 s |

| runs in the whole film | below 8 | 8-31 | 32-127 | 128 and more |
|---|---|---|---|---|
| all shapes whole | 798095 | 2240486 | 2697436 | 2447944 |
| without fully hidden shapes | 321904 | 1427169 | 2084577 | 1923822 |
| hidden parts cut away too | 1171263 | 1930581 | 2238393 | 1371078 |

pictures with a shape that moves over 1 pixel in the shutter: 2273; such shapes in all pictures together: 25681

What the lines mean:
- "All shapes whole": every shape on the screen, also where it cannot be seen. "Without fully hidden shapes" leaves out shapes of which no pixel is seen, because later shapes that are opaque and cover the pixel fully lie over it. "Hidden parts cut away" leaves out hidden pixels of the others too.
- "Blurred edges": pixels that a shape covers only partly, for shapes with a corner that moves at least 1 pixel while the shutter is open. Overlapping shapes count each, so it can be more than the screen's 230,400.
- "Different from the picture before / two before": pixels of our drawing with any other colour. Two before is what double buffering has to redraw.

Counted in the file:

| | |
|---|---|
| uses | 7923: 4756 upright, 1665 turned, 7659 opaque, 264 with opacity, 6175 blurred of which 2875 with a bend, 15 added; 1723 last one picture |
| shapes | 477: the square, 423 outlines, 53 bitmaps |
| bytes | bitmaps 5,537,652; outline points 273,220; tracks 2.3 million; tables 0.18 million |
| colours of shapes | 5: black, 47, b2 and white, and one red that is added |

Motion blur matters in 2273 of the 4745 pictures: a shape in them moves at least 1 pixel while the shutter is open.

Turned or curved shapes that are seen: 243 different ones. Largest width and height at 640x360, before the screen cuts them:

| | points | size |
|---|---|---|
| turned squares (one colour, any size) | 4 | up to 5033 x 666: a ground line |
| line of text that runs by, pictures 4239-4464 | 1698 | 4902 x 220 |
| rippling ground, one new shape or two a picture, pictures 3087-3260 | 5-363 | up to 759 x 278 |
| other texts, the bowling ball, cut pieces | 4-511 | up to 593 x 338 |

Only the line of text is wider than 1024 texels. It has 37 contours next to each other, so it can be cut between letters.

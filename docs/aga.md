# The film on AGA, drawn by the CPU

`Garden AGA`: 320x180 on a PAL screen of 320x256, at most 50 pictures a second, the OS switched off. No graphics card, no 3D engine and no AMMX is needed. `aga_picture(time, buffer)` in `src/aga.c` draws a picture into the
bitplanes of a buffer; `src/amiga.c` shows it.

## From shapes to bitplanes
1. **The shapes and their lines** are the RTG way's own files, `src/shapes.c` and `src/lines.c`, compiled a second time for a picture half as wide and high (`src/shapes_half.c`, `src/lines_half.c`, with the names in `src/half.h`). So nothing is
   worked out at 640 pixels and halved, and the compiler knows both sizes. A way that is given in pixels between two looks at a turned square is half as long, so that its blur is as fine as with RTG for the same part of the picture.
2. **A column of the lines is 32 pixels** (64 with RTG): one long in each bitplane, a *cell* here. The lines say for each cell only in which rows it changes. A cell of one grey is known at once; for another one 32 bytes are made and turned into planes (`src/c2p.h`).
3. **Only what the buffer does not show yet goes to chip RAM.** For each cell a buffer knows a number: its colour, or a hash of its longs. It stays in the CPU's cache; the longs themselves would not (that was tried: 0.93 M clocks for picture 600 in place of 0.47 M).
   Of a cell of one colour over another one only the planes are written that differ. Two different cells with the same hash of 31 bits would leave 32 pixels of an old picture; it has not happened in the film.
4. **Texts that stand still, rise or fall.** In the lines each row of a blur up or down is a new line, and it takes many copies of the outline. So such an outline is drawn once, still, into bytes, and kept: the next pictures use it again, and so do the lines of a
   text that are alike. Then each pixel is the sum of those above it, over the way that it goes; a blur of 3 pixels or more may lie half a row off, so that alike lines share it, too. To draw an outline once takes 0.7 M clocks, and still lines need it at up to four
   parts of a row: so a picture draws one more of them and takes what it has for the rest, up to half a row off, and the text is exact six pictures after its fall. This is done if an outline goes 3 pixels or more, or if the same one is there twice; the whole picture is made in bytes then. If something of another colour lies over such a text the lines do it,
   with copies 4 pixels apart. An outline that only goes along the rows is exact in one copy, and gets one (with RTG it still gets several). Simulated, picture 4229: 3.4 M clocks; 8.5 M with outlines and blurs made anew for each line and picture.
5. **Bitmaps** come from `aga.dat` ([data.md](data.md)), already at this size and in 256 colours. Grey ones that fade into each other are mixed byte by byte. The colour donut fades in over the grey one by the palette alone.
6. **A picture that is the same as the one that the buffer has** is not drawn: 130 of the 3954 that are shown at 50 a second.

## Planes and palette
Five planes for all that is grey: colour 0 is black and stays so, for the borders of the screen show it; 1 to 31 are greys in even steps, but for the two that whole squares have in the film (47 and b2), which are exact.
Fades of the whole picture and all red (a red square under the shapes, or red over all of them) are palettes, so they cost nothing. The first idea, white in one plane alone, was not needed: a cell of one colour writes only what differs.

Counted for all 4745 pictures: mean difference to the film made as small, and KB to chip RAM a picture (mean / 95 % of the pictures are below / most), at 50 pictures a second with three buffers:

| planes | mean difference, of 255 | KB a picture |
|---|---|---|
| 3 | 0.719 | 4.8 / 14.8 / 58 |
| 4 | 0.535 | 6.2 / 19.8 / 58 |
| **5** | **0.484** | **7.6 / 25.3 / 58** |
| 6 | 0.464 | 9.0 / 30.5 / 58 |
| 7 | 0.456 | 10.4 / 35.6 / 58 |
| 8 | 0.457 | 11.8 / 40.0 / 58 |

After the fifth plane the picture hardly gets better. Photos and the cheese have eight planes and a palette of their own.

## Small shapes
`seen.dat` has a level for each shape: how much it stands out ([engine.md](engine.md)). AGA leaves out what is below 30: less than 3 pixels of white on black, at this size. It is one rule for the whole film. In the city it takes away about half of the shapes (2989: 301 to 100, 2915: 401 to 167), some of the crumbs on the ground,
and the picture gets nearer to the film by it, for there is time to work out more rows. Merging squares on the PC (plan, E06) was not needed.

## How near it is to the film
`make check` compares all 4745 pictures with the film made as small by area: mean difference 0.484 of 255 (RTG at 640x360 may have 0.6). In 29 pictures more than 1 % of the pixels are off by more than a pixel's way:

| pictures | worst | reason |
|---|---|---|
| 1889-1890 | 39.7 % | a composition played backwards turns 90 degrees in one picture; its shutter times are only near |
| 3759-3761 | 26.3 % | the film sharpens the first faint photo after the fade, we before it |
| 16 of 2729-2915 | 11.4 % (2915) | the city: many shapes, so up to twelve rows at a time; and the film's blur in the last picture before the camera jumps |
| 2077, 2108, 2127, 4070 | 4.3 % | the film's blur is denser at one end than its keys say |
| 3880-3889, two | 3.5 % | fast shapes in a full picture, several rows at a time |
| 2152 | 1.9 % | a quick turn inside one picture |
| 424 | 1.8 % | a composition's edge moves while the shutter is open: ours is soft |

All but the rows at a time are in the exact drawing (`build/film`) as well. By part the mean is highest in the photos (2.1; the exact drawing has 2.1), the city (1.2) and the cheese (1.2, for its colours), and below 0.65 everywhere else.

## What a picture costs
Millions of clocks (113.44 a second; 2.27 are 1/50 s, 5.67 are 1/20 s, 7.56 are 1/15 s): half of the pictures cost less than the first figure, 95 % less than the second, the third is the worst. The shares are what is expected of the board: the CPU's clocks x 1.22, and 77 clocks for each
long to chip RAM. `python3 tools/costs.py build/playaga build/film.dat tools/bench/clocks_aga.txt build/aga.dat` makes this table.

| part | CPU | to chip RAM | dearest picture | % in 1/50 s | in 1/20 s | in 1/15 s |
|---|---|---|---|---|---|---|
| logo, titles | 1.42 / 2.52 / 5.63 | 0.21 / 0.31 / 0.63 | 323 | 52.0 | 99.5 | 100.0 |
| boxes | 0.28 / 0.94 / 1.95 | 0.16 / 0.31 / 0.37 | 425 | 99.5 | 100.0 | 100.0 |
| bowling ball | 0.79 / 1.46 / 1.86 | 0.12 / 0.23 / 0.58 | 1701 | 99.1 | 100.0 | 100.0 |
| four squares | 0.16 / 1.55 / 2.63 | 0.07 / 0.44 / 0.67 | 2152 | 95.1 | 100.0 | 100.0 |
| wave of squares | 1.04 / 1.69 / 1.81 | 0.16 / 0.26 / 0.29 | 2237 | 95.4 | 100.0 | 100.0 |
| rolling boxes | 0.58 / 2.10 / 2.85 | 0.10 / 0.34 / 0.54 | 2667 | 92.7 | 100.0 | 100.0 |
| city | 1.34 / 2.31 / 3.60 | 0.15 / 0.54 / 0.65 | 2915 | 67.0 | 100.0 | 100.0 |
| big box | 0.33 / 1.72 / 1.79 | 0.09 / 0.42 / 0.45 | 3251 | 95.7 | 100.0 | 100.0 |
| grid of squares | 0.35 / 0.55 / 0.59 | 0.03 / 0.24 / 0.38 | 3499 | 100.0 | 100.0 | 100.0 |
| squares in squares | 0.28 / 1.11 / 1.52 | 0.00 / 0.06 / 0.31 | 3714 | 100.0 | 100.0 | 100.0 |
| photos | 0.14 / 2.40 / 4.16 | 0.00 / 1.11 / 1.11 | 3800 | 57.9 | 97.4 | 100.0 |
| corridor | 0.73 / 2.36 / 2.64 | 0.11 / 0.50 / 0.69 | 3911 | 75.4 | 100.0 | 100.0 |
| texts | 0.48 / 2.87 / 5.35 | 0.05 / 0.55 / 0.62 | 4326 | 76.3 | 99.8 | 100.0 |
| cheese | 0.18 / 2.43 / 3.58 | 0.00 / 0.95 / 1.11 | 4655 | 54.7 | 100.0 | 100.0 |
| whole film | 0.47 / 2.48 / 5.63 | 0.11 / 0.49 / 1.11 | 323 | 85.4 | 99.9 | 100.0 |

- **Simulated:** the CPU's clocks of the 66 pictures in `tools/bench/clocks_aga.txt`, on the core in RTL with the board's memory, each after the picture before it.
- **Fitted:** the CPU's clocks of the others, a sum over what is counted in them. For half of the 66 it is off by less than 8 %, for one by 92 %. The dearest pictures by this sum were simulated.
- **Counted:** the longs to chip RAM. **Measured on the board, with Masagin:** 77 clocks a long, and that the CPU takes 1.22 times as long as in the simulator.

Expected below 20 a second, a picture or two each time: the title as it begins to fall (322, 323: 16 a second, three outlines are drawn at once), the photos where they change (3760, 3761, 3800: 19 to 20) and the large text that rushes at the viewer (4326: 16). Nothing is below 15.
A buffer is shown at a vertical blank only, so a picture that takes longer than 1/50 s costs a frame. The titles, the city, the photos and the cheese are the parts where that is often so; in the last two it is only where the picture changes, and then all of eight planes is new.

AMMX was not needed: the most time goes into working out the lines, not into the planes.

## The screen
From Masagin (6a1117f). The OS opens a screen of 320x256 with 256 colours and three buffers, the program copies its copper list once for each buffer, writes the number of planes and the palette into the copy, and takes the machine over: `Forbid()`, own interrupts of level 2 (keys) and 6 (CIA-B: the sound's timer). A buffer is shown from the next vertical
blank on (COP1LC), and the one that is drawn next is never the one that is seen or waits to be seen. At the end everything goes back.
F1's figures are in the palette's last colour, white; in a fade of the picture they fade, too.

Without `AGA` the program takes RTG if Picasso96 has a mode that fits and the 3D engine is there, and AGA if not.

## Memory
Fast RAM: 20 MB is enough and 18 is not (tried in FS-UAE, 2026-12-31: a 68040, AGA, no graphics card, no arguments; the memory comes in pieces of 1 MB). Counted before that: 16 MB (`squares.dat` 8.3, `seen.dat` 0.1, `aga.dat` 1.2, the sound for Paula 3.5, the program with its tables 2.8) and 0.3 MB of chip RAM (three screens of 8 planes, the sound's ring, three copper lists). No AHI, no textures and no memory for the 3D engine are taken.

## BlitTest
A program of its own, `src/blittest.c`, for one run: it says how fast the blitter fills with a screen like this one on, and with one of 640x360 in four planes; fed by the CPU and fed by a copper list; how much of its speed the CPU keeps meanwhile, in fast RAM and writing to chip RAM; and from which size
on a rectangle in four planes costs the CPU less as a piece of the copper's list than drawn by itself. It needs AGA, a 68020 and 0.6 MB, no FPU. It has run in FS-UAE as a 68040 and as a 68030 without FPU; the speeds there say nothing. The way with the blitter (E06) waits for the board's table.
- 640x360 would be interlaced on a PAL screen. The test shows 640x256 without interlace: the same fetches in each frame.
- The copper begins again at each vertical blank. Its list for the screen ends with a jump to COP2LC, and after each blit the list says there where to go on.
- The time is CIA-B's count of lines. When its lower 12 bits run over it is 4096 less for some microseconds (a fault of the chip, and FS-UAE has it, too): without a guard the test failed now and then.
- If a list or a blit does not end within a second the test ends with a message, and the OS comes back.

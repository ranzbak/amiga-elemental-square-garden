# Design

Paul, 2026-12-29: "Most ideal is when we can identify the shapes and sizes, and make that into a data file we feed to a vector engine. like what many project has done with 'bad apple'."

## Goal
The film in real time, exact in shape and movement: RTG 640x360 and AGA, both at 50 pictures a second at most (PAL; Paul, 2026-12-30), with three buffers. AMMX if there is one, else C with the same pictures. 16 bit sound (AHI, Toccata) or Paula.
Not: a video player, a stock A1200, the "30 FPS VERSION" card.

## The way
    After Effects project --+
    bitmaps ----------------+-> converter (PC) -> squares.dat -> vector engine -> card or bitplanes
    film (only what is      |
    not in the project) ----+

Bad Apple ports trace a video. Here the shapes are known: the project has about 770 layers in 23 compositions, nearly all solid squares, some 5,400 keys (position, scale, rotation, opacity), and the texts as outlines. No expressions were found.
Tracing is only for what the project lacks: the cheese counter at the end. It gets the same format.

**Considered:** tracing the whole film (less exact, more work; the way out if keys cannot be read), and playing it as compressed video (no port).

## The data file
What the engine gets has no compositions, parents, masks or easing: the converter has worked all that out.
- **Shapes**: outlines once each, a unit square is shape 0. Curves are lines already, fine enough for 640x360 at the size they are shown.
- **Uses**: a shape, its grey or colour, its place in the order, first and last picture, and a track.
- **Tracks**: where it is in each 1/60 s, as an affine transform and an opacity, packed: what stays or moves evenly is stored once. The engine may ask for any time in between, so its speed does not depend on 60.
- **Pictures**: the donut and the cheese, as bitmaps.
What the film shows and what the camera's shutter does to it (motion blur: how long it is open) come from the project too.

## The engine
Paul, 2026-12-29: use the Honig 3D engine from the beginning, and keep the CPU's copy routines as a backup.

One list of shapes for a picture, two ways to draw it:
1. **Honig 3D engine** (RTG, if the board has it): it draws the whole picture on the card, shapes in order from the back.
   - Flat areas are runs of a one-colour texture; greys are one small texture each.
   - Motion blur is a texture with a ramp, stretched over the way that an edge covered while the shutter was open; at upright edges that is exact.
   - Turned squares and outlines are textures with soft edges, or runs from the edge walker for large flat ones, whichever has fewer clocks.
   - The donut and the cheese are textures.
   - It can copy, add and multiply only, as Maggie 3D does. A shape with opacity is a multiply and an add.
2. **CPU** (no engine, `NOHONIG`, a screen in PC byte order, and always on AGA): the same list as spans, in bands, and Masagin's copy routines, AMMX or C, that send only what this screen buffer does not show yet.
A picture is drawn by one of them, never by both in turns: for 1.2 ms after a job of the engine the CPU's stores go to memory (measured on the board, Masagin's docs/board.md, CardCost).
From the same table: the engine takes 24, 45, 175 and 869 clocks for a run of 8, 32, 128 and 640 pixels of one colour. So long runs are cheap and short ones are not: what it draws is chosen by counted clocks, and what does not change since this buffer's last picture is left out if that is less.
If the engine does not end, the CPU goes on with the next picture and STATS says so (Masagin: `honig_run()`).

### AGA
The engine cannot reach chip RAM, so the CPU draws: `Garden AGA`, 320x180 in five bitplanes, the OS off and back at the end. [aga.md](aga.md) has how, the picture's error and what it costs.

The blitter is the second way, and is not made: `BlitTest` measures first whether it pays (E06). It would fill the upright rectangles while the CPU works out the next shapes.
- What is known: a blit that only writes takes two colour clocks a word, so 3.5 MB a second at most on an A1200. The CPU writes 7.0 there (measured on the board). So the blitter wins by running beside the CPU and by touching little, not by its rate: one bitplane of 640x360 takes it 8 ms, four take 32.
- Not known: whether the core's blitter keeps the A1200's rate with this screen on, and what the CPU loses meanwhile.
- The CPU already writes only the longs that change: 7.6 KB a picture on average. That much is left for a blitter to take over, and no more.

Taken from Masagin (`../masagin`, the engine's part from its branch `honig`: src/honig.c, tools/honig): the Amiga program, sound, copy routines, c2p, AMMX macros, bench, tests. See its docs/reuse.md.

## How we know that it is right
1. The PC draws the film from squares.dat; each picture is compared with the 60 fps film. The easing between keys is the risk, and this shows it.
2. The 68k code gives the same pictures as the PC's: CPU with and without AMMX, and the engine's with the model of it that Masagin has. Engine and CPU may differ at soft edges; how much is measured.
3. Speed: simulated first, then on the board. Only the board's figures count.

## Order
E01 converter and shape data, E02 PC renderer and comparison, E03 drawing with the Honig 3D engine (with its model on the PC), E05 Amiga program RTG with E07 sound, E08 board run: first a demo that runs at 20 pictures a second or more, 15 at the very least (Paul, 2026-12-30). Then E04 the CPU's way, E06 AGA with the CPU and with the blitter.

## Natty (2026-12-31)

Paul: Natty, the audio unit of the core that is compatible with Arne, is the default where there is one; `TOCCATA` and `PAULA` choose another.

- There is one if the chip ID in POTGOR (`$DFF016`, bits 7-1) is 1. The registers: `doc/natty.md` in the core's repository.
- Channel 4 plays the whole track once, 16 bits stereo, from fast RAM. No interrupt of its own, no buffer to refill. The caches are written out once, after the sound is unpacked.
- A period of 80 colour clocks is 44336 Hz: 0.5 % fast, a twelfth of a semitone. The picture follows, for its clock is the CIA timer of Paula's ring, from the same crystal.
- It needs no OS, so AGA has 16 bits, too. Without the memory for that Paula plays.
- Checked: on the PC the choices and the clock, with a build that takes the emulator for a Natty (it has none, so no sound). On the board (i4a) it plays to the end: docs/board.md.

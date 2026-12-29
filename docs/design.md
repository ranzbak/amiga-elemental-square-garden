# Design

Paul, 2026-12-29: "Most ideal is when we can identify the shapes and sizes, and make that into a data file we feed to a vector engine. like what many project has done with 'bad apple'."

## Goal
The film in real time, exact in shape and movement: RTG 640x360 aiming at 60 pictures a second, AGA aiming at 50. AMMX if there is one, else C with the same pictures. 16 bit sound (AHI, Toccata) or Paula.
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
- Each picture is a list of shapes in order. It is opaque black and white mostly, so per row it is a list of spans, and only spans that differ from what that screen buffer shows are written.
- Upright rectangles are the common case and get their own way. Turned squares and outlines go through the edge walker.
- Motion blur: a moved edge is a ramp over the way it covered while the shutter was open. For upright edges that is exact. For large turns it is a few pictures averaged.
- AGA: 4 bitplanes of greys; the two parts with colour get a palette of their own. The OS is off, and comes back at the end.
- The Honig 3D engine is not used at first. Pictures where all moves are measured before that is decided.
Taken from Masagin (`../masagin`): the Amiga program, sound, c2p, AMMX macros, bench, tests. See its docs/reuse.md.

## How we know that it is right
1. The PC draws the film from squares.dat; each picture is compared with the 60 fps film. The easing between keys is the risk, and this shows it.
2. The 68k code gives the same pictures as the PC's, with and without AMMX.
3. Speed: simulated first, then on the board. Only the board's figures count.

## Order
E01 converter and shape data, E02 PC renderer and comparison, E03 engine for the 68k, E04 Amiga program RTG, E05 AGA, E06 sound, E07 board run.

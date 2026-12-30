# E03 The Honig 3D engine draws the film

(E02, the PC renderer and the comparison, was done with E01.)

## Goal
C code for the 68k and the PC that reads `squares.dat` and draws the picture of any time with the Honig 3D engine: lists first, then only registers. On the PC the engine is Masagin's model. No Amiga program yet (E05).

## Acceptance
- All 4745 pictures at 640x360 in RGB565 through the model; compared with the film as in E01 and with E01's drawing: mean difference at most 0.6 of 255 against the film, and the pictures with more than 1 % off by more than a pixel are listed with their reasons.
- Uses only what Maggie 3D has: textured spans, copy, add, multiply. No invert.
- The 68k code gives the PC's pictures to the pixel (Unicorn, as Masagin's tools/honigcheck.py), and stores nothing but registers while the engine works.
- For each picture: clocks of the engine by CardCost's figures and of the CPU by the simulator (ACK=28), as a table per part, with the median, the 95 % and the worst. Goal: 1.89 M clocks (60 a second at 113.44 MHz) for the sum in at least 95 % of the pictures; which miss it, and why.
- The parts that the CPU's way (E04) shares are apart from the engine's: the state of the shapes at a time, the order, what is hidden.

## Notes
- 2026-12-29, estimate from E01's counts: 18 clocks a run and 1.33 a pixel (one colour, CardCost) give 0.19 M clocks for the median picture and at most about 2 M for the worst one in pixels, before blur, soft edges and the CPU's lists.
- 2026-12-30, on the board (Garden 0.4, docs/board.md): 49.4 pictures a second, lists 4.9 ms, engine 4.3 ms, the slowest picture 45.7 ms, none over 1/20 s. Done.

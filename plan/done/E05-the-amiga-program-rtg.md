# E05 The Amiga program, RTG

## Goal
The film on a Picasso96 screen, 640x360 in 16 bits: the 3D engine if it is there, else it says that it needs it, until E04 is there. With sound (E07), for the sound is its clock.

**First goal (Paul, 2026-12-30): a demo that runs, at 20 pictures a second or more everywhere; 15 is the floor.** All else comes after that.

## Acceptance
- Three screen buffers, and never a picture drawn into one that is still seen (Paul, 2026-12-30).
- At most 50 pictures a second (Paul: PAL, as AGA).
- Keys: **F1** shows the pictures a second or hides them, **Esc** and **F10** end the film (Paul).
- Arguments: `STATS` (at the end: pictures a second, and where the time went), `FROM seconds` (where to begin), `TIME seconds` (how long). As in Masagin; Ink has `TIME`, too.
- The same keys and arguments on AGA (E06).
- When it starts, and in the text that goes with the program, it says who made the film, and that they had no part in the port (Paul):

      Elemental Square Garden, a film by 1/2-bit Cheese (2008)
      graphics: maxon, music: D Fast; not for commercial use
      Amiga port by Kloot (2026), made without the original authors and not endorsed by them

## Notes
- With Picasso96 on the board `ChangeScreenBuffer()` waits for nothing, and a flip shows from the next frame on. So three buffers alone are not enough: wait until 20 ms after the flip before the last one, as `off_screen()` in `../masagin-honig/src/amiga.c`.
  To be proven on the board with masagin10.
- 50 pictures a second look even only on a screen of 50 Hz. On one of 60 Hz every fifth picture stays for two frames. So look for a mode of 50 Hz first, and say what was found.
- The film has 60 pictures a second; the data give the shapes at any time, so 50 is no loss but the time between pictures.
- 50 a second is 2.27 M clocks a picture at 113.44 MHz, for all of it; 60 was 1.89 M.
- Whether the engine is there and works has to be known before the lists are made.
- Take the keys, the counter, `STATS`, `FROM` and `TIME` from Masagin's `src/amiga.c`: its counter comes from Ink. The engine draws straight into the card's buffer, so the digits are written after it has ended.
- From the Ink session, which made Ink, Mesh and Beta (2026-12-30):
  - The digits could be the engine's last jobs of the picture: a black box, then runs of one colour. Then nothing has to be waited for, and the CPU does not touch the card. That is reasoned, nobody has tried it. With the CPU: only after bit 0 of `$DFF264` is clear, and before the flip.
  - Digits stay in the buffers where a picture is not drawn anew each time: put them where it always is, or clear them in all three after F1 goes off. (The film's pictures are drawn whole.)
  - A held F1 must not switch to and fro: ignore `IEQUALIFIER_REPEAT`. Ctrl-C and a mouse button end the film, too; a button that was down at the start does not count.
  - `STATS`: the E clock, not ticks of 50 Hz. For each scene the slowest picture beside the mean, and a line of its own for waiting for the engine.
  - Without the OS: hold the keyboard's handshake for 3 raster lines, not a counted loop; hand back the CIA bits that are not ours with `SetICR()` at the end.

### The program (branch `amiga`, 2026-12-30)
- `src/amiga.c`, from Masagin d856c33 without AGA, the CPU's way and the copies. How to build and run it: README.
- **50 Hz:** nothing to choose. Every mode in the settings of the board's own driver has 50 frames a second (49.99 to 50.10 by `amiga_sw/rtg/Picasso96Settings.txt` in MinimigAGA_TC64), and Picasso96's tags cannot ask for a rate. A mode that somebody made himself can be another; `STATS` says how many frames the raster has.
- **The pace** (from the Gravity session, checked in `rtl/rtg/rtg_crtc.v` and `minimig.card.asm`): the word at `$B80160` reads `$C7xx` if the card has a raster of its own, bit 0 is its vertical blank. The program measures 8 frames before the sound starts and allows one flip a frame: it sleeps up to a millisecond before the blank and then looks for it. Without that raster, or if it is quicker than 51 Hz, 50 a second by the E clock.
- **Never `ReadEClock()` in a loop** (found on the board by Masagin): it keeps the interrupts off, and AHI's calls stopped for good. All waits sleep in timer.device. If AHI does not call for 0.5 s the E clock goes on alone, and `STATS` says at which second.
- The picture is worked out for the second that sounds when it is begun. It is seen after it is drawn, and from the next frame on: 20 to 40 ms late at 50 a second. Not made up for.
- `STATS` lets the sound begin twice: what it takes of the processor is measured first.
- Checked in FS-UAE (says nothing about speed): the whole film with a Toccata and parts with Paula; pictures looked at and compared with the film's; Esc; no memory lost from run to run; messages without the engine (68040), with too little memory, with a wrong `FROM`; AHI falling silent, a raster and a raster that stands still, each made up in a test build.
- Not checked: F1 and F10, for FS-UAE does not pass on that a function key goes down from `run.py` (what F1 does was tested with another key); mouse button, Ctrl-C, start from the icon; the real raster; anything about speed.
- **The title** (Paul, 2026-12-30): the 60 of "60 FPS version" is crossed out and a 50 is written beside it, by `shapes_fifty()`. `squares.dat` stays the film's.
- **The strobe** (Paul saw it flicker, and wants a choice, 2026-12-30): from picture 3006 to 3441 the film lays a square over all of the picture for 2 of every 4 pictures, first red, then black: 15 flashes a second. `STROBE` shows them; without it `shapes_calm()` leaves them out, and what is under them is seen all the time. Single flashes and those further apart stay (the city has about 5 a second for three seconds), so the film without `STROBE` is **not** safe for people with photosensitive epilepsy, and says so.
- **Version 0.4** (2026-12-30): with E03's `seen.dat`, which has to lie beside `squares.dat`. Without it the film runs all the same, but slower, and `STATS` says so. On the card only `Garden`, `seen.dat` and `ReadMe` are new since 0.2. By E03's formula 99.9 % of the pictures are within 1/20 s and none is over 1/15 s; still to be proven on the board.

## Result (2026-12-30)
Garden 0.4 on the board, by Paul: 49.4 pictures a second, none of 3908 over 1/20 s, the slowest 45.7 ms (docs/board.md). No flicker or tearing seen; F1, Esc and F10 work. The card's raster is found (50.1 frames a second).
Not tried on the board: a mouse button, Ctrl-C, the start from the icon. The keys and arguments on AGA belong to E06.

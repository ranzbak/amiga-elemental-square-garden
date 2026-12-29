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

Waits for: Paul's word on the AGA picture. Then done.

# E06 AGA, with the CPU and with the blitter

With E04's part that it needs (lines to pixels by the CPU). docs/design.md, "AGA", has the screen and the two ways. 50 pictures a second at most, three buffers, Paula, the OS off and back at the end.

## The order (2026-12-30; Paul: continue with Garden, with AGA)
1. **`Garden AGA`, drawn by the CPU, 320x180, the whole film.** Worked out, not measured: four planes are 28.8 KB a picture, 4.1 ms at the CPU's 7 MB/s even if all of it is copied, so 50 pictures a second look possible without the blitter.
2. **`BlitTest`**, a program of its own: fills by the blitter fed by the CPU and fed by the copper, with this screen on, and what the CPU's own work loses meanwhile. Paul runs both in one go.
3. Then, by those figures: the blitter for what it does better, or more pixels (640x360), or neither.

### Acceptance of 1 and 2
- The whole film runs from start to end in FS-UAE with Paula, and the OS comes back clean, from a shell and from the icon, also after Esc, F10, Ctrl-C and a mouse button.
- All 4745 pictures compared with the film made as small; the figures and the worst pictures with their reasons in docs/.
- CPU's clocks simulated for the dearest pictures; expected with x 1.22: 50 a second in most parts, 20 the goal everywhere, 15 the floor.
- Works without the 3D engine, without Picasso96 and without AMMX. The RTG way draws the same pictures as before.

## The copper feeds the blitter (Paul, 2026-12-30)
The CPU writes a list of blits to chip RAM and goes on with the next picture; the copper waits for the blitter and starts each blit. So the CPU never waits for the blitter and takes no interrupt per blit.

Worked out, not measured:
- A rectangle in four bitplanes is about 23 copper instructions: masks and modulo once, then pointer, minterm, size and a wait for each plane. That is 92 bytes: 100 rectangles are 9 KB, 1.3 ms for the CPU to write at 7 MB/s, and about 2.6 ms for the copper to read.
- Only what makes a difference is blitted (Paul), as with the 3D engine: which shapes these are is worked out on the PC (E03). In the city, pictures 2968-3006, 562 shapes are drawn on average, 271 of them can be seen, and 208 have another colour than what is under them.
- AGA may show fewer shapes than RTG, for chip RAM is slower (Paul). E03's file gives each shape a level of how much it stands out; AGA takes a higher limit than RTG. Under 9 changed pixels are 102 of the 245 that make a difference in pictures 2976-3006.
- What is large costs the blitter: one bitplane of 640x360 is 8 ms (design.md), so it should fill only what changed.
- The city has up to 960 shapes: a list of all would be too long. Of what makes a difference (up to about 285) it is 26 KB, 3.7 ms to write and 7.4 ms for the copper to read. Otherwise the CPU draws there.

## Fewer pixels, fewer shapes (Paul, 2026-12-30)
AGA has a lower resolution than RTG: 320x180 to begin with, as Masagin has. The figures above for whole planes are for 640x360: at 320x180 a plane is 7200 bytes, 2 ms for the blitter in place of 8.
- **Merge shapes on the PC:** at half the resolution many edges fall on the same pixel. Squares of one colour that touch, overlap, or have less than a pixel between them become one rectangle, as long as they stand still or move together. Rows of crumbs on the ground can become a strip.
- A gap that the eye sees as a line between two squares stays: judged by the picture at 320x180, against the film made as small, not by the shapes.
- The limit for small shapes is for these pixels: 9 at 640x360 are about 2 here.
- To count first, for each part of the film: rectangles a picture before and after merging, and how many of the changed pixels they are.

To solve:
- The copper starts again at each vertical blank, also in the middle of the blits. Plain fills may be done twice without harm: so the list is in blocks, each one first makes itself the place where the copper starts again, and has the display's registers in it. Blits that read what is there (XOR, OR with soft edges) may not be done twice.
- The end of a list: a last blit's end must be known before the buffer is shown. The list itself can switch the bitplane pointers or ask for one copper interrupt.
- Order: what the CPU draws over or under a blit must wait for it. Best is a picture, or a band of it, that is all of one of them.
- Soft edges and blur need more than fills: how much of the film can do without them is E04's count.

First, before any of it: a small program that measures on the board how fast the blitter fills with the display on, fed by the CPU and fed by the copper, and how much slower the CPU's own work gets meanwhile. The way that wins there is built.

## 2026-12-30: 1 and 2 are made, the board run is open
`Garden AGA` and `BlitTest` ([docs/aga.md](../../docs/aga.md) has the way, the figures and what a picture costs). What came out otherwise than planned:
- **Five planes, not four:** the fifth takes the mean difference from 0.535 to 0.484 of 255 for 1.4 KB more a picture; a sixth gives 0.02 more. Counted.
- **A plane that alone says white is not needed:** the CPU writes only the longs that this buffer does not show yet, 7.6 KB a picture on average, not 36.
- **Small shapes:** level 30 for the whole film (3 pixels of white at this size). It makes the city's worst pictures nearer to the film, not farther.
- **Merging shapes on the PC was not done:** the clocks do not ask for it, so it was not counted either.
- **A rectangle in the copper's list is 148 bytes, not 92:** a wait before each plane, both halves of the pointer, and the place where the copper starts again.
- The text lines that fall in were the dearest pictures, not the city.

What Paul runs on the board: `BlitTest` (a photo of the table), then `Garden AGA STATS`. In FS-UAE: the whole film, Esc, Ctrl-C, no graphics card (then AGA by itself), and RTG afterwards. Not tried, for the emulator's script cannot do it: the start from the icon, the mouse button, F1 and F10. Point 3 is decided by the table; the CPU's whole traffic to chip RAM is what a blitter could take over at 320x180, so it is more likely to pay
for 640x360.
- 2026-12-31, point 3 decided by the board run (49.5 a second, none over 1/20 s): the CPU's way stays, no blitter on the AP68080. `BlitTest`'s table is now for E09 only.

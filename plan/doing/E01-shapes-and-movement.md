# E01 Shapes and movement as a data file, and a film from it on the PC

## Goal
`tools/convert.py` turns the After Effects project into `build/squares.dat` (docs/design.md, "The data file"); `tools/film.py` or a small C program draws any picture from only that file. With E02: the comparison with the 60 fps film.

## Acceptance
- Position, scale, rotation, opacity, anchor, parents, in and out points, time stretch, nested compositions, masks, track mattes, inverting layers and the outlines of texts are read from the .aep, with the easing between keys (temporal and spatial). Whatever is not supported is named by the tool, never skipped in silence.
- `make check` compares pictures over the whole film at 1280x720 or 640x360 and prints the difference per part. Goal: edges within one pixel at 640x360 wherever nothing turns fast; every part that misses it is listed with its reason.
- The data file's size, shapes, uses and the most spans, edges and pixels changed in a picture are counted: E03 is designed from that.
- Side by side film for Paul: `~/.cache/esg/compare.mp4`, film left, ours right.

## Notes
- Input: `~/.cache/esg/orig/x` (the release, read only). `~/.cache/esg/tools/aep.py` walks the file and lists layers and keys; the values are in `ldat` with `lhd3` as header, layers in `ldta`.

### 2026-12-29: done on the PC, ready for Paul's look
`make`, `make film`, `make check`, `make count`. The format, the reading of the .aep and all counts are in docs/data.md.

Result against the acceptance:
1. **Read from the .aep**: position, scale, rotation, opacity, anchor, parents, in and out, stretch, nested compositions with their edges, masks (added, subtracted, inverted, moving), inverting, Levels, Hue/Saturation, Curves, outlines of texts with holes, easing in time and along curved ways. The project has no track mattes (counted: 0 layers), no expressions, no 3D and no adjustment layers; the converter names them if they come. Named as not supported: Mesh Warp on the last photo.
2. **`make check`** passes: every picture at 640x360, a pixel is off if no pixel within one of it in the film is within 24 of 255. Whole film: mean difference 0.31 of 255; 20 of 4745 pictures have more than 1 % of their pixels off. Those, with the share of pixels:
   - 422-425 (1.7 %): the edge of a composition moves while the shutter is open; ours is soft there, the film's sharp.
   - 1889-1890 (42 %): a composition that plays backwards turns by 90 degrees in one picture. Its shutter times were fitted to the film and are only near.
   - 2119, 2152, 3880 (1.3 to 3.8 %): a quick turn in one picture; our two straight pieces are too few.
   - 2077, 2108, 2127, 4042, 4070 (2.4 to 6 %): the film's blur is denser at one end than the keys say. Reason not found.
   - 2723-2909, five pictures (up to 4 %): the last one before the camera jumps. The film blurs the big shapes evenly, small ones as the keys say. Reason not found; it looks like After Effects takes other samples for large layers.
   - 3759-3761 (27 %): Unsharp Mask brightens the first photo while it is still faint; we sharpen the photo and then fade it in.
3. **Counts**: docs/data.md.
4. **Side by side**: `~/.cache/esg/compare.mp4`, 1280x360, 60 pictures a second, with the film's sound.

Found on the way:
- Film picture n is project frame n. The .avi leaves out 118 pictures that repeat the one before; the time stamp left is that of the last repeat. Reading it the other way looked like flashes that came one picture early.
- The shutter opens after the picture's own time (200/360 to 400/360 of a picture), so the film shows movement almost one picture ahead of the keys.
- Slow edges: After Effects takes few samples there, so its blur is up to about 0.3 pixel at 640x360 from ours, which is even. Within the pixel, not corrected.
- Key times and speeds of a stretched layer have their own rate in the file. Without it the big box was 3 pixels off.
- Stored lengths of 1761 curved ways agree with ours within 0.02 pixel; five in outline groups are stored in another scale and were not used.

Measured from the film, not decoded: Ripple's formula (its settings are read), the backwards composition's two pictures, the shutter times' meaning, and all of the cheese from picture 4531 on, which is in no project file.

`make check` compares brightness. Colour was compared once by hand at 320x180: mean difference per channel 1.0 (red), 0.9, 1.0 of 255 over the film, 4.2, 2.8, 3.6 in the photos; the pictures with red flashes are right.

Not checked: nobody has looked at the whole side by side film yet.

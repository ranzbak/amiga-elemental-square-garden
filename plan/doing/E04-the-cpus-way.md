# E04 The CPU draws the film

The backup when there is no engine, and for AGA: the same shapes as E03, as spans in bands, and only what changed is copied (Masagin's copy routines, C and AMMX). Starts when E03's shared part stands.

2026-12-30: AGA comes first (E06); RTG without the engine is what is left here after it.
2026-12-30, later: AGA is there, `src/aga.c`: `lines_draw()` with a `to()` for the CPU, bitmaps, falling texts and fades. Left here is RTG without the engine at 640x360: a `to()` that writes 16 bit pixels, and the same way for bitmaps and texts at that size.

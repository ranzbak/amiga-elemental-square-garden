# Runs on the board
OpenAARS, AP68080 at 113.44 MHz, 3D engine Honig, Picasso96. By Paul, with `Garden STATS`.

## The first: Garden 0.2 (c048e9f, engine 7cc3b8f; the later 2e29572 draws the same), 640x360, Toccata Fast 16 bit stereo++, without `STROBE`, core m3a, 2026-12-30
**47.6 pictures a second**, 3773 pictures for 79.0 s. **12 took longer than 1/20 s, 3 of them longer than 1/15 s.** Lists 5.7 ms, engine 4.8, flip and wait 10.5.

| part | a second | lists, ms | engine, ms | the slowest, ms | at second |
|---|---|---|---|---|---|
| titles | 50.2 | 0.6 | 4.7 | 21.0 | 6.3 |
| boxes | 49.8 | 4.2 | 4.1 | 43.0 | 6.9 |
| towers | 50.0 | 1.5 | 4.0 | 21.0 | 22.8 |
| bowling | 48.7 | 8.8 | 4.6 | 33.5 | 31.4 |
| four squares | 50.0 | 1.9 | 3.8 | 37.6 | 35.8 |
| white | 47.2 | 7.5 | 4.3 | 48.3 | 37.5 |
| city | **32.1** | 24.3 | 5.7 | **70.8** | 49.7 |
| grid | 47.5 | 10.8 | 4.7 | 27.6 | 53.4 |
| donut | 45.7 | 5.6 | 6.4 | 53.3 | 62.6 |
| tunnel | 47.3 | 7.4 | 5.3 | 29.0 | 65.3 |
| days | 49.5 | 1.5 | 5.5 | 43.1 | 72.1 |
| cheese | 50.0 | 0.1 | 6.4 | 20.7 | 77.2 |

- The sound played to the end by STATS (79.0 s of film in 79.188 s of the E clock) and takes 7.1 % of the processor. The textures took 8.2 s.
- Paced by the E clock: "no raster to look at", though this core has one (`RTG_CRTC = 1` in `minimig_virtual_top.v`). The likely cause, not proven: the 262144 looks were for all nine frames that are measured, 180 ms, and at about 0.5 us each (an estimate) they last 130 ms. In 0.3 they are for each frame, and `STATS` says why if it takes the clock.

# Runs on the board
OpenAARS, AP68080 at 113.44 MHz, 3D engine Honig, Picasso96. By Paul, with `Garden STATS`.

## Garden 0.5 (526a35a), AGA 320x180, drawn by the CPU, Natty, without `STROBE`, core image i4a, 2026-12-31
**49.5 pictures a second**, 3894 pictures for 79.0 s, at most 50 being possible. **None took longer than 1/20 s.** Drawing 6.9 ms, 7.4 KB to chip RAM, flip and wait 13.3.

| part | a second | drawing, ms | KB to chip RAM | the slowest, ms | at second |
|---|---|---|---|---|---|
| titles | 48.0 | 12.8 | 7.8 | 45.9 | 5.3 |
| boxes | 49.9 | 4.7 | 8.6 | 23.6 | 7.0 |
| towers | 49.9 | 2.4 | 7.5 | 20.0 | 22.5 |
| bowling | 49.9 | 6.6 | 5.9 | 22.9 | 31.4 |
| four squares | 49.9 | 2.9 | 6.8 | 27.3 | 35.8 |
| white | 49.9 | 5.7 | 5.9 | 26.1 | 44.4 |
| city | 49.9 | 12.8 | 10.8 | 26.1 | 47.2 |
| grid | 49.9 | 7.4 | 6.4 | 20.1 | 53.4 |
| donut | 48.9 | 5.6 | 9.3 | 36.3 | 62.6 |
| tunnel | 49.9 | 6.8 | 6.0 | 24.8 | 65.3 |
| days | 48.2 | 8.4 | 6.7 | 40.7 | 69.4 |
| cheese | 49.6 | 7.3 | 8.0 | 25.1 | 77.1 |

- Read from a photo; a digit or two may be wrong.
- Quicker than expected: that was a slowest picture of about 16 a second (it is 22, at 5.3 s) and 85 % within 1/50 s. A picture that misses a frame can be made up for here by the third buffer, which the estimate did not count; why else was not looked into.
- Played by Natty with the OS off, 79.0 s of film in 78.676 s.

## Garden 0.5 (526a35a), 640x360, Natty, without `STROBE`, core image i4a (AP68080 6519121), 2026-12-31
**49.3 pictures a second**, 3878 pictures for 79.0 s, at most 50 being possible. **None took longer than 1/20 s.** Lists 4.9 ms, engine 4.2, flip and wait 11.2.

| part | a second | lists, ms | engine, ms | the slowest, ms | at second |
|---|---|---|---|---|---|
| titles | 48.6 | 3.0 | 4.4 | 27.6 | 0.2 |
| boxes | 49.8 | 3.9 | 3.7 | 42.2 | 7.0 |
| towers | 50.1 | 1.4 | 3.5 | 20.8 | 23.2 |
| bowling | 49.6 | 7.7 | 4.1 | 30.7 | 31.4 |
| four squares | 50.0 | 1.8 | 3.4 | 34.1 | 35.8 |
| white | 49.6 | 5.9 | 3.7 | 41.3 | 44.4 |
| city | **44.5** | 14.4 | 4.9 | **43.1** | 47.9 |
| grid | 49.9 | 8.4 | 4.1 | 22.6 | 54.2 |
| donut | 49.2 | 3.9 | 5.5 | 31.0 | 64.7 |
| tunnel | 48.4 | 5.8 | 4.6 | 31.8 | 65.1 |
| days | 49.8 | 1.3 | 5.0 | 38.2 | 72.1 |
| cheese | 50.1 | 0.1 | 5.7 | 20.3 | 78.4 |

- Read from a photo; a digit or two may be wrong. The same speed as 0.4: the lists and the engine take what they took.
- Played by Natty, 79.0 s of film in 78.675 s (its period of 80 is 0.5 % fast), 0.0 % of the processor (Paula 0.7, Toccata 7.1). The film is over 0.49 s sooner than with Paula: 24 of the 30 pictures that are missing against 0.4.
- The textures took 8.1 s.

## Garden 0.4 (7e773ed), 640x360, Paula, without `STROBE`, core m6a as far as known, 2026-12-30
**49.4 pictures a second**, 3908 pictures for 79.0 s, at most 50 being possible. **None took longer than 1/20 s.** Lists 4.9 ms, engine 4.3, flip and wait 11.1.

| part | a second | lists, ms | engine, ms | the slowest, ms | at second |
|---|---|---|---|---|---|
| titles | 48.8 | 3.0 | 4.6 | 26.7 | 0.2 |
| boxes | 49.9 | 3.8 | 3.7 | 37.5 | 6.9 |
| towers | 50.1 | 1.4 | 3.5 | 20.6 | 23.3 |
| bowling | 49.5 | 7.9 | 4.1 | 31.7 | 31.4 |
| four squares | 50.0 | 1.6 | 3.4 | 31.8 | 35.8 |
| white | 49.6 | 5.8 | 3.8 | 43.6 | 44.4 |
| city | **45.1** | 14.4 | 5.0 | **45.7** | 49.8 |
| grid | 49.8 | 8.5 | 4.1 | 22.9 | 53.5 |
| donut | 49.5 | 3.7 | 5.5 | 33.0 | 64.7 |
| tunnel | 48.9 | 5.8 | 4.6 | 29.1 | 65.1 |
| days | 49.8 | 1.3 | 5.0 | 38.3 | 72.1 |
| cheese | 50.1 | 0.1 | 5.7 | 20.1 | 77.5 |

- Read from a photo; a digit or two may be wrong.
- **The raster is found:** "50.1 frames a second by the card's raster". So the fix of 0.3 works.
- Played by Paula, 79.0 s of film in 79.163 s; the sound takes 0.7 % of the processor (Toccata with 0.2: 7.1 %). The textures took 8.2 s.
- Against 0.2: the city 45.1 for 32.1, the slowest picture 45.7 ms for 70.8, over 1/20 s none for 12. What of that is `seen.dat`, what the newer core and what Paula was not measured apart. Expected for the slowest was 43 ms (at 49.7 s).
- The titles' lists take longer than with 0.2 (3.0 for 0.6 ms); the 60 that is crossed out is new there. No picture is late by it.
- Paul saw no flicker and no tearing; F1, Esc and F10 work. Not tried: the Toccata on this core.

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

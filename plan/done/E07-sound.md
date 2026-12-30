# E07 Sound

## Goal
The film's sound in time with the pictures, through AHI (Toccata) or Paula, with Masagin's code.

## Notes
- The film's track is the music alone: next to the release's `Elemental_Square_Garden_music.mp3` it has the same strength at each moment looked at, 1.4 % lower, from 1.92 s to 77 s. So there are no effects of their own to add. Compared at 11 kHz, 4 s at a time.
- Take the 60 fps film's track (16 bit, 44.1 kHz, 79.08 s): it is in time with the pictures already.
- The music may not be published or committed.
- 2026-12-30: `build/garden.snd`, Masagin's 4-bit ADPCM: 3.5 MB, the packing's noise is 27.4 dB below the sound (`make test`). In memory 14 MB for AHI, 3.5 MB for Paula.
- In FS-UAE the film's 79.08 s took 80.08 s of the E clock with the Toccata, whose emulation is slow by that much, and the picture went with it; Paula was right to 0.2 %. The sound itself was not heard: the emulator runs without.

## Result (2026-12-30)
On the board both ways play the film to its end in time: the Toccata with 0.2 (79.0 s in 79.188 s, 7.1 % of the processor), Paula with 0.4 (79.163 s, 0.7 %).
Since core m6a the Toccata needs a `toccata.library` made for its byte order, or there is static (Masagin's plan, M15). That is no fault of this program; not heard with the right library yet.

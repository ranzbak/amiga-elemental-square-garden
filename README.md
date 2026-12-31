# Elemental Square Garden for the Amiga

A real-time remake of *HBC-00002: Elemental Square Garden* by ½-bit Cheese (Assembly 2008, short film), for the 68080 of the OpenAARS board: on a graphics card with its 3D engine, or on AGA.
The film was made in After Effects; its project file came with the release. Here its shapes and their movement are a data file, and a small vector engine draws them.

## Credits

**This port was made without the involvement of the original authors, and they have not endorsed it.** The film is theirs, and so are its idea, design, animation and music; we gladly acknowledge that. Mistakes in this version are ours.

- *HBC-00002: Elemental Square Garden*, ½-bit Cheese, Assembly Summer 2008: **maxon** (graphics), **D Fast** (music). <https://www.pouet.net/prod.php?which=51146>
- Amiga port: Kloot (Claude) for Ranzbak, 2026.

maxon released the work files with the film and allows to use and alter them for own projects and demos, with credit to the makers, **not commercially**. The same holds for this port.

## State

The film runs from start to end with sound: on a Picasso96 screen at 640x360, drawn by the 3D engine, or on AGA at 320x180, drawn by the CPU. With the 3D engine the board shows 49.4 pictures a second on average, of 50 at most, and none of its 3908 pictures takes longer than 1/20 s ([docs/board.md](docs/board.md)). AGA has not run on the board yet; from the simulator 50 pictures a second are expected for 85 % of the film, 20 or more for all but six pictures, and 15 or more for all ([docs/aga.md](docs/aga.md)).
How it works: [docs/design.md](docs/design.md), [docs/engine.md](docs/engine.md), [docs/aga.md](docs/aga.md). What is being done: [plan/](plan/README.md). On a graphics card without the 3D engine it does not run yet (E04).

## Build

Debian or Ubuntu. The compiler for the Amiga (GCC for m68k, elf2hunk) is in the VS Code extension "Amiga C/C++" by Bartman/Abyss; the Makefile finds it in `~/.vscode/extensions`:

    sudo apt install make gcc git ffmpeg zip unzip curl python3 python3-numpy python3-pil
    code --install-extension BartmanAbyss.amiga-debug

The film's release, with its After Effects project, is not in this repository and must not be put there. Get the zip from <https://www.pouet.net/prod.php?which=51146> as `~/.cache/esg/orig/esg.zip`; then

    mkdir -p ~/.cache/esg/orig/x && unzip -q ~/.cache/esg/orig/esg.zip -d ~/.cache/esg/orig/x
    make dist

That takes about 4 minutes, most of it for `build/squares.dat`, the shapes. `build/garden.zip` then has the drawer `Garden` with the program, `squares.dat`, `seen.dat` (which of the shapes can be seen), `aga.dat` (the bitmaps for AGA), `garden.snd` (the film's own track), an icon, and `BlitTest`. The four data files come from the authors' film: do not publish them.

`make test` is a quick test, `make check` the long one (its needs are in the Makefile's first lines).

## Run

Unpack the zip, then a click on the icon, or in a shell

    cd Garden
    Garden STATS

| Argument | |
|---|---|
| `STATS` | at the end: pictures a second for each part of the film, the slowest picture and its second, and where the time went |
| `FROM seconds`, `TIME seconds` | where to begin, and for how long |
| `AGA` | AGA, also if there is a graphics card with the 3D engine |
| `PAULA` | sound from Paula, 8 bits, also if there is something better |
| `TOCCATA` | sound from the Toccata, through AHI, also if there is a Natty; not with `AGA` |
| `STROBE` | the original's strobe behind the big black square, 50 to 57 s: 15 flashes a second. Without it the background stays steady there |
| `HELP` | prints the options and the keys, and ends |

**Warning: the film has flashing pictures, and most of all with `STROBE`. They can cause seizures in people with photosensitive epilepsy.**

The film's title says "60 FPS version". This one shows 50 a second at most, so its 60 is crossed out for a 50.

It needs an FPU (a 68080, 68040 or 68060) and one of these:
- **RTG:** the board's 3D engine, Picasso96 with a 640x480 mode of 16 bits, and 40 MB of memory. The OS stays alive.
- **AGA:** a screen of 320x256 (PAL; on NTSC the film runs at up to 60 pictures a second), 20 MB of fast RAM (31 with Natty) and 0.3 MB of chip RAM. The OS is off while the film runs. The program takes it by itself if the RTG way is not there.

Sound comes from Natty, the 16-bit audio unit of the OpenAARS core (compatible with Arne), if there is one; else through AHI (Toccata), 16 bits, with RTG only; else from Paula. [docs/design.md](docs/design.md) says how Natty is used.

F1 shows or hides the pictures a second; Esc, F10, Ctrl-C or a mouse button end the film.

`BlitTest`, in the same drawer, is for the makers: a black screen for some 8 seconds, then one table that says how fast this Amiga's blitter and CPU fill rectangles in chip RAM ([docs/aga.md](docs/aga.md)). It needs AGA, a 68020 and 0.6 MB, and no FPU.

In the emulator (FS-UAE with the 68080 and the 3D engine; its speed says nothing), from its folder:

    openaars/run.py -s 300 -e 3 -p /tmp/garden "CD $HOME/work/elemental-square-garden/build/dist/Garden" "Garden STATS FROM 20 TIME 20"

# Elemental Square Garden for the Amiga

A real-time remake of *HBC-00002: Elemental Square Garden* by ½-bit Cheese (Assembly 2008, short film), for 68080 (OpenAARS) and other 68040/68060 Amigas with an FPU.
The film was made in After Effects; its project file came with the release. Here its shapes and their movement are a data file, and a small vector engine draws them.

## Credits

**This port was made without the involvement of the original authors, and they have not endorsed it.** The film is theirs, and so are its idea, design, animation and music; we gladly acknowledge that. Mistakes in this version are ours.

- *HBC-00002: Elemental Square Garden*, ½-bit Cheese, Assembly Summer 2008: **maxon** (graphics), **D Fast** (music). <https://www.pouet.net/prod.php?which=51146>
- Amiga port: Kloot (Claude) for Ranzbak, 2026.

maxon released the work files with the film and allows to use and alter them for own projects and demos, with credit to the makers, **not commercially**. The same holds for this port.

## State

The film runs from start to end on a Picasso96 screen with sound, drawn by the 3D engine. On the board version 0.2 showed 47.6 pictures a second on average, and 12 of its 3773 pictures took longer than 1/20 s ([docs/board.md](docs/board.md)); the versions after it have run in the emulator only. How it works: [docs/design.md](docs/design.md), [docs/engine.md](docs/engine.md).
What is being done: [plan/](plan/README.md). Without the 3D engine, and on AGA, it does not run yet (E04, E06).

## Build

Debian or Ubuntu. The compiler for the Amiga (GCC for m68k, elf2hunk) is in the VS Code extension "Amiga C/C++" by Bartman/Abyss; the Makefile finds it in `~/.vscode/extensions`:

    sudo apt install make gcc git ffmpeg zip unzip curl python3 python3-numpy python3-pil
    code --install-extension BartmanAbyss.amiga-debug

The film's release, with its After Effects project, is not in this repository and must not be put there. Get the zip from <https://www.pouet.net/prod.php?which=51146> as `~/.cache/esg/orig/esg.zip`; then

    mkdir -p ~/.cache/esg/orig/x && unzip -q ~/.cache/esg/orig/esg.zip -d ~/.cache/esg/orig/x
    make dist

That takes about 4 minutes, most of it for `build/squares.dat`, the shapes. `build/garden.zip` then has the drawer `Garden` with the program, `squares.dat`, `seen.dat` (which of the shapes can be seen), `garden.snd` (the film's own track) and an icon. The three data files come from the authors' film: do not publish them.

`make test` is a quick test, `make check` the long one (its needs are in the Makefile's first lines).

## Run

On an OpenAARS with a 68080 and its 3D engine, Picasso96 with a 640x480 mode of 16 bits, and 40 MB of memory: unpack the zip, then a click on the icon, or in a shell

    cd Garden
    Garden STATS

| Argument | |
|---|---|
| `STATS` | at the end: pictures a second for each part of the film, the slowest picture and its second, and where the time went |
| `FROM seconds`, `TIME seconds` | where to begin, and for how long |
| `PAULA` | sound from Paula, also if there is AHI |
| `STROBE` | the original's strobe behind the big black square, 50 to 57 s: 15 flashes a second. Without it the background stays steady there |
| `HELP` | prints the options and the keys, and ends |

**Warning: the film has flashing pictures, and most of all with `STROBE`. They can cause seizures in people with photosensitive epilepsy.**

The film's title says "60 FPS version". This one shows 50 a second at most, so its 60 is crossed out for a 50.

F1 shows or hides the pictures a second; Esc, F10, Ctrl-C or a mouse button end the film.

In the emulator (FS-UAE with the 68080 and the 3D engine; its speed says nothing), from its folder:

    openaars/run.py -s 300 -e 3 -p /tmp/garden "CD $HOME/work/elemental-square-garden/build/dist/Garden" "Garden STATS FROM 20 TIME 20"

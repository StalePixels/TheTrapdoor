# The Trapdoor Enhancer

A mod for the ZX Spectrum Next of the Spectrum game The Trapdoor. The NEX downloads the original tape image and reads its pictures, scripts, objects, texts, sounds and tune from it as data. The rules are our own C, with the original's behaviour. Our own masks make the pictures 256-colour ones. It is in C for z88dk with zsdcc, on the framework at `lib/gitinit2gameshit` (the `sp_` functions) and on SPO/OGE, the start-up and the loads that `spooge.py` made.

## Where to read

- `docs/tape-map.md`: what is on the tape, the formats, and how the original behaves.
- `src/game/trap.h`: how the code reaches the tape's data, the object, the calls between the banks.
- `src/game/run.h`: the memory plan. `src/game/view.h`: the screen, the sound and the time.
- `src/spooge.h`, `src/disk/disk.h`: the memory plan, the results and the interface of SPO/OGE.
- `tools/art/README.md`: how the pictures are made. `gfx/README.md`: the tables, the masks and `tools/masks.py`.
- The framework's `README.md`, `docs/tools.md`, `docs/getting-started.md`, and the doc of each library folder. Read a folder's doc before you call its functions: it gives each function's arguments, the MMU slots and registers it changes, the library functions it calls, and where it may be linked.

## The program

### SPO/OGE

These files are as `spooge.py` made them. Do not edit them: the code of the game stays out of them.

| File | What it does |
|---|---|
| `src/boot/` | page `boot`: the start-up screen, the download, the check of the tape image |
| `src/disk/` | page `disk`: the tape image on the card, the loads, the import of the pictures, the loading screen; `far.c` is its part in main memory |
| `src/spooge.h` | the memory plan and the results |
| `spooge.mk` | the build rules |
| `tools/config.py`, `pack.py`, `pictures.py`, `masks.py` | the tools for `game.cfg`, `gfx/pictures.json` and the masks |

### The game

| Where | Files | What they do |
|---|---|---|
| main memory | `main.c`, `run.c` | the start, the loads, the order of a pass |
| main memory | `shared.c` | the variables and the random numbers |
| main memory | `screen.c` | the texts, the panel and the signs of the menu, on both buffers of Layer 2 |
| main memory | `sound.c` | the beeper, the tune, the pace, the keys |
| bank `rules` | `rules.c` | the scripts and everything that moves |
| bank `flow` | `flow.c` | the menu, the orders, the lift, the voice, the skull's advice |
| bank `view` | `pic.c`, `view.c` | the streams of the pictures, and the picture on Layer 2 |

**The tape is memory.** After the load, the tape's code block is unlocked in RAM, and its upper 32K is in MMU0 to MMU3 while the game runs. `A(address)` is the byte at an address of the original, and `OB(address)` an object. Only data is read there. Objects, scripts and pictures change in place, as in the original, so a state of this program and one of the original can be compared byte for byte. The original's variables below 0x8000 are in `vars[]`, with `V(address)`.

- A function that needs another page in MMU2 or MMU3 is in main memory or in bank `view`, and puts the tape back at its end.
- The ROM is not there while the game runs. File calls and `load_group` are only in `game_run`, before `tape_map`.
- `rnd()` is the original's sequence. A call more or less, or in another order, changes everything after it.
- A pass takes the time that it takes in the original for as much on the screen: `pace()` in `view_show`. Sounds hold the game up, and are made at 3.5 MHz with interrupts off.
- Faults of the original that a player can see are kept. `docs/tape-map.md` has them.

**The picture.** Each cell of a stream on the tape has a painted character of its own: `data/cells.bin` gives its number for the address of the cell. A character has clear pixels, so each cell of the screen is a pile with the picture of the room behind it. `view.c` draws only the cells with another pile than the buffer has. Index 227 is clear. Index 226 shows the room and hides what is behind.

### Generated files

`tools/tiles.py` writes `gfx/pictures.json`, `data/cells.bin` and `src/game/cells.h`. `tools/art/rooms.py` writes `data/rooms.bin`, and `tools/art/palette.py` writes `src/game/colours.h`. They have nothing of the original, and are tracked. The `Makefile` puts the two files of `data/` in the NEX before SPO/OGE's data.

## How this project is built

- `Makefile` is the hand-written build. It includes `banks.mk`.
- `banks.mk` belongs to `sp.py`. Do not edit it; run `sp.py` to change it.
- `src/main.lst` lists the files compiled into main memory. Each bank has
  `src/<bank>/<bank>.lst`. Paths in a `.lst` are relative to the `.lst`.
  A line `@path.lst` takes in another list; `sp.py lib add` writes one for a
  library function with a list of its own (the framework's docs/tools.md).
- `make` builds `build/debug/TheTrapdoor.nex`. `make release` builds `build/release/TheTrapdoor.nex`,
  with zsdcc's slower, deeper register allocator search. Each type builds only
  what changed in its own folder: change type without `make clean`.

## Use sp.py, not hand edits

`sp.py` is `lib/gitinit2gameshit/tools/sp.py`. Run it from this directory.

- `sp.py bank add NAME NUMBER` makes a 16K bank and adds it to `banks.mk`.
  `sp.py bank add NAME PAGE --page` makes an 8K page instead.
- `sp.py bank list` shows main memory and the banks, with their files.
- `sp.py lib add FUNCTION BANK` adds a library function, and every library
  function it calls, to a list. `BANK` is a bank name, a bank number, a page
  name, or `main`. Read its warnings: they quote the doc rules about where the
  function may be linked.
- `sp.py core set VERSION` states the core version the project requires, for
  example 3.03.03. A framework folder that needs a newer core stops the build.
- `sp.py check` compiles every framework file.
- `sp.py size` lists the bytes that each bank and page uses and has free, after
  a build. With a bank or page name, or `main`, it lists what is in it.
- `sp.py trk compile SONG.spm --out FILE` compiles a song for the music player,
  the framework's `tracker` folder (`docs/tracker.md`).

Your own `.c` files go in the `.lst` of the bank, or of main memory, where they
belong. Code in a bank runs at 0xC000; call it from main memory with `sp_far16`
or `sp_far16_ptr`. Code in a page runs at 0xC000 too; call it with `sp_far8` or
`sp_far8_ptr` (see the framework's `docs/mem.md`).

## The original game

The program reads its graphics and data from the original files on the SD card.

**Nothing of the original goes into git, the NEX or a release zip**: no code, no
data, no picture made from it. `.gitignore` covers the original files and the
finished PNGs. Masks and palettes are tracked.

- `game.cfg` has the original files, their size and CRC32, the server, the
  start-up screen's text and colours, and the place of the loading screen.
  `tools/config.py` checks it and writes `src/config.h`.
- `src/spooge.h` has the memory plan, the results and the start-up.
- `src/disk/disk.h` is the interface for the game: load a group of pictures and
  its data, load a palette, find a picture, read any bytes of an original file.
- `gfx/pictures.json` has the tables of the pictures and the data.
  `tools/pack.py` writes `src/disk/pics.h` and `src/disk/regions.h` from it.
  `gfx/README.md` describes the tables, the masks and `tools/masks.py`.
- `spooge.mk` has the build rules for all of these. The `Makefile` includes it.

Do not edit `src/config.h`, `src/disk/pics.h` or `src/disk/regions.h`: `make`
writes them. A change to the tables can change the numbers in them.

The pages `boot` (40) and `disk` (41) run at 0xC000. Main memory calls them with
`sp_far8` and `sp_far8_ptr`, and a request or a file name for them is in main
memory. The start-up runs with interrupts off. `src/boot/net.lst` has the
network functions, and `make` leaves it out when no file has an `nbn_path`.

`src/game/run.h` has the pages of the game, and `src/spooge.h` those of SPO/OGE.
The program needs a 2 MB Next (`--nex-2mb` in the `Makefile`).

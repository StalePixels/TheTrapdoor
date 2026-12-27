# The Trapdoor Enhancer

A mod for the ZX Spectrum Next of the Spectrum game The Trapdoor, by Don Priestley for Piranha, with 256-colour pictures. The game plays as the original does. Its start-up is that of [SPO/OGE](https://github.com/StalePixels/SPOOGE). It needs a Next with 2 MB of RAM.

<img src="docs/screenshots/berk.png" width="256" height="192" alt="Berk by the trap door"> <img src="docs/screenshots/kitchen.png" width="256" height="192" alt="The kitchen with the shelves"> <img src="docs/screenshots/creature.png" width="256" height="192" alt="The fire creature at the open trap door">

## Get the game

The game is on SPUN, the Next's package manager: [The Trapdoor Enhancer](https://spun.nextbestnetwork.com/catalogue/l79btz). On a Next with SPUN:

```
.spun get l79btz
```

Or download the [zip](https://spun.nextbestnetwork.com/catalogue/l79btz/download) and copy its files to a folder on the SD card. The game's page is [www.stalepixels.com/dev/spooge/the_trapdoor](https://www.stalepixels.com/dev/spooge/the_trapdoor/).

## Start it

Open `TheTrapdoor.nex` in the NextZXOS Browser. The first run downloads the original tape image through the Next's WiFi and saves it as `The Trapdoor.tap`, beside the NEX. Later runs need no network. You can also put the file there yourself. The program checks its size and its CRC32 at each start, and never writes over a file that is on the card.

The loading screen stays, with the tune, until you press a key. The menu reads the keys between two notes, so hold a key for a moment.

## Controls

| Key | |
|---|---|
| X, Z | right, left |
| Q, A | up, down: also take a thing, and push one |
| C | put down what Berk carries |
| T | tip it out |
| H | hold the game. Press it again to go on |

J in the menu chooses a Kempston joystick, and R lets you define the keys. C goes on. Then L starts a game for a learner, and S for a Super Berk, who has less time, the ghost, and one more order.

## Build

You need Docker, with the image `z88dk/z88dk:latest`, git and Python 3.9 or later. After a clone, get the framework:

```
git submodule update --init
```

`make` builds `build/debug/TheTrapdoor.nex` and `make release` builds `build/release/TheTrapdoor.nex`. The build does not need the original tape image. The tools for the pictures do, in `original/`, and they need Pillow and numpy.

## Licence

The framework in the program, Git Init to Games Hit, is Copyright (c) 2026 Xalior/Stale Pixels, under the [MIT licence](https://github.com/StalePixels/gitinit2gameshit/blob/main/LICENSE).

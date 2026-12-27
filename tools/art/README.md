# The pictures

The original has its pictures as streams of characters in two colours. These tools paint each picture in 256 colours, in its own shape, and cut it into characters again. They read the tape image in `original/`, and need Pillow and numpy.

```
tools/art/paint.py          art/pictures/ADDRESS-N.png, art/front/sign.png
tools/art/loading.py        art/loading/screen.png
tools/art/rooms.py          data/rooms.bin, and art/rooms/ to look at
tools/art/palette.py        src/game/colours.h
tools/tiles.py              art/tiles/, gfx/pictures.json, data/cells.bin
tools/masks.py palette game art/tiles/ANY.png
tools/masks.py palette loading art/loading/screen.png
tools/masks.py make
```

Run them in this order after a change. To draw a picture by hand, change its PNG in `art/pictures/`: `paint.py` leaves a file that is there alone. Then run `tiles.py` and `masks.py make`. Pictures share parts, and the first picture that has a part gives its paint, so change it there. Git ignores the PNGs, because they have the shapes of the original.

## The rule for colour

- `palette.py` has ramps from dark to light, of colours that the Next has. All pictures of the game share them.
- A surface is one flat colour. Light comes from the upper left, and moves it whole steps along its ramp, with a clear edge between the steps.
- There is no dither and no noise. Texture is lines and marks of the original, or drawn on purpose.
- What moves has a black edge, so that it stands clear of the wall. Walls and things on them have none.
- The shapes are the original's. What the original leaves black behind them, the walls, the floor, the sky and the dark openings, is ours: `rooms.py`.

`paint.py` has a table of materials by the address of the picture. A material is a function that takes the pixels of one of the Spectrum's colours and gives them light: `solid` for a full shape, `lined` for one that the original draws with lines and dots, and some for one thing only.

# The Trapdoor tape map

This is the map of `The Trapdoor.tap`, the tape image that the program reads. It gives the position and format of the data, and describes how the original behaves so that the engine can match it. `tools/tapemap/tape.py` reads the tape by this map: it unlocks the code block and decodes every picture.

All addresses and offsets are hexadecimal, except in the table of the blocks. An address is one of the original's memory. In the TAP, an address `a` of the code block is at offset 7712 + `a` - 6F04, locked.

## The blocks

| Offset | Bytes | What it is |
|---|---|---|
| 3 | 17 | header of the first BASIC program |
| 24 | 100 | the first BASIC program |
| 128 | 17 | header of the second one |
| 149 | 642 | the second BASIC program, with the tape loader in it |
| 795 | 6913 | the loading screen, after one byte that is not part of it: 796 for 6912 bytes |
| 7712 | 35600 | the code block, 6F04 to FA13 |

The last two have no header. The loader reads them by itself.

### The lock on the code block

Every byte of the block is stored with its bits in the other order, bit 7 as bit 0. After that:

```
last = 86, count = 38
for each byte c:  last = NOT ((c XOR last) + count);  count = count + 1;  the byte is last
```

All of it is in 8 bits. The loading screen is not locked.

## Memory

| Place | Contents |
|---|---|
| 6F04 to 7296 | the tune and its player. The original moves it to FC6C to FFFE before it starts |
| 72A0 to 730A | variables |
| 730B | the fonts: a word for each, numbers 1 to 6 |
| 7319 to 7418 | each byte with its bits in the other order |
| 7419 to 8B68 | the characters of the fonts |
| 8B69 to 8EE8 | objects: the rooms |
| 8EE9 to 9206 | objects: what can move, and more of the rooms |
| 9207 to AAAA | pictures |
| AAAB to F9FF | code, with scripts, texts and tables between its routines |

These are the places between the routines that have data:

| Place | Contents |
|---|---|
| AB71 | the creatures that can come out, a list for a random choice |
| AD17 | the font of the panel, 6 characters |
| AF14, AF31 | the texts of the score and of the bonus |
| B63D, B79C | where Berk is after he goes down to the cellar's door and back: row, top, bottom, left, right |
| B9A5 to BBDE | Berk's scripts |
| BBE0 to BC11 | the ghost's script |
| BC5A, C62B, D036 | the first 10 bytes of the ghost, of the fire creature and of Drutt |
| BDC3 to BE6C | pictures of the ghost |
| BE6D to BECC | the script of the bird |
| C102 to C2E3 | its pictures |
| C2E4 to C2E7 | counters of the fire creature |
| C2E8 to C377 | its script |
| C70E to CA22 | its pictures |
| CA23 to CAA6 | the script of the crusher |
| CC4B | the pictures of the bottle, from empty to full: 4 words |
| CCB9 to CE4A | the pictures of the crusher |
| CEC9 | the pictures of a plant, by its age: 12 words |
| CF44 to D011 | Drutt's script |
| D11C | four places in it, for a random choice |
| D234 to D3C7 | Drutt's pictures |
| D3C8 to D445 | the worms' script |
| D506 | where a worm comes from: 3 records of 6 bytes |
| D562 | the parts of the script for the four ways of a worm |
| D67D to D7CC | the worms' pictures |
| D965 | the skull's texts for each order: a word at 2 times the order |
| DA66 to DD9E | the skull's texts |
| DDB4 to E24D | what the voice from upstairs says |
| E24E | for each order: the address of its state byte, and of its texts |
| E42B to E6DA | the font of the voice, 16 rows for a letter |
| EDC3, EDC9 | the identities of the six objects of the trap door, open and shut |
| F404 to F43B, F474 to F517 | the texts of the menu |
| F5FB | the seven keys, as letters. F602: 1 for a joystick |
| F67E | the 40 keys of the keyboard by half row, from FE to 7F |
| F6C6 | the places of the eight signs |
| F741 | the font of the sign: characters 1 to 54, 9 to a row |
| F907 | the sounds, 8 bytes for each number |

The font at 3C00 that the scores, the menu and the skull use is the Spectrum's ROM. It is not on the tape.

## Pictures

Everything in the 32 x 20 cells of the picture is a character of 8 x 8 pixels in two colours. A picture is a stream of bytes, and it draws cells one after another, from a start cell.

A byte below EE is a cell:

| Byte | Meaning |
|---|---|
| 1 | the character, in the font that is chosen |
| 2 | the attribute. It is not there when an F2 gives one for all cells |
| 3 | bits 0 to 6, less 20: how far the next cell is to the right. When the result is 0 or less, the next cell is a row lower too. Bit 7: the paper is black |

In the attribute, bits 0 to 2 are the ink and bits 3 to 5 the paper. Bit 6 says that the ink fills the cell. Bit 7 turns the character round, left for right. A cell with paper 0 and no bit 7 in byte 3 takes the paper of the cell that is there already: its ink when that one has bit 6, else its paper. All cells show with BRIGHT.

The other bytes are operations. `ptr` is a word with the address of another stream.

| Byte | Then | What it does |
|---|---|---|
| EE | n | repeats what follows, up to EF, n times |
| EF | | the end of EE |
| F0 | n | asks for sound n |
| F1 | n | steps over 0 to n - 1 cells of three bytes, by chance |
| F2 | a | attribute a for all cells that follow, to the end of the picture |
| F3 | now, n, n × ptr | goes on in the next of n streams each time |
| F4 | n | font n. It stays for the pictures after this one |
| F5 | n, n × character | one of the characters, by chance, for the cell that follows |
| F6 | n, n × ptr | goes on in one of n streams, by chance |
| F7 | now, m, n, n × character | as F5, at every m-th time |
| F8 | ptr | goes on in another stream |
| F9 | n, now, n × (left, most, ptr) | goes on in one of n streams. It keeps it for a number of times, by chance up to `most` |
| FA | down, right | moves to another cell |
| FB | ptr | draws another stream, goes back to the start cell, and goes on |
| FC | ptr | goes on in another stream when bit 4 of Berk's third byte is set |
| FD | n × ptr | goes on in the stream for the width of what Berk carries |
| FE | down, right | as FA, and that is the start cell from now on |
| FF | | the end |

The counters in F3, F5, F7 and F9 change in the stream itself. A character of F5 or F7 stays in the cell after it.

The original draws the objects by depth, from 0 at the wall to 5 at the front. In one depth, the order is that of the table. An object is drawn when a part of it is in the 32 columns that show.

## Objects

14 bytes each. The first table ends at the second one, 8EE9, and both end at an identity of FF. A search that goes on only over the second table ends at the first identity 32, 90B7.

| Byte | Meaning |
|---|---|
| 0 | identity, 0 for nothing. Bit 7: it does not show, or it is inside another object |
| 1 | bit 0: it is something to stand on. Bit 1: it is in the way from the front. Bit 2: it is in the way from the side. Bit 3: Berk can push it. Bit 4: Berk can lift it. Bit 5: Berk holds it, or it is inside something. Bit 6: it is in the lift. Bit 7: it falls |
| 2 | bit 0: the trap door throws it up. Bit 1: things can fall into it. Bit 2: Berk can put things on it. Bit 3: too hot to hold. Bit 4: it slides into the trap door. Bit 5: it falls down there. Bit 6: tipped. Bit 7: full, or the ghost can take it |
| 3 | for Berk: bit 0, the keys do not count. Bit 1: his back shows. Bit 2: he turns. Bit 3: he pushes. Bit 4: he carries |
| 4 | depth, 0 to 5 |
| 5, 6 | top and bottom row. Row 14 is the top of the screen |
| 7, 8 | left and right column. The world has columns 20 to BF, and the cellar E0 to FF |
| 9 | for each kind another use. For what walks, the way: 1 right, 2 left, 4 front, 8 back |
| A, B | the picture |
| C, D | the object that this one is in, or two counters |

These are the objects that count for the rules:

| Address | Identity | What it is |
|---|---|---|
| 8EE9 | 1 | the skull |
| 8F13, 8F21, 8F2F, 8F3D | 9 | the slimies in the cellar, of which only the eyes show |
| 8F4B, 8F59, 8F67 | E | the eyeballs from the plants, and the seeds |
| 8F75, 8F83, 8F91 | F | the plants. 12 when they are only pots |
| 8F9F, 8FAD, 8FBB | B | the worms. A while they come out |
| 8FC9 | C | Drutt |
| 8FD7 | 6 | the egg |
| 8FE5 | 21 | the bird, which lays the eggs |
| 8FF3 | 23 | the crusher |
| 9001 | 22 | the ghost |
| 900F | 11 | the bottle |
| 901D | 10 | the seeds |
| 902B | 8 | the can |
| 9039 | 5 | the bucket |
| 9047 | 3 | the basket |
| 9055 | 4 | the pan |
| 9063 | 14 | the pot |
| 9071 | 16 | the vat |
| 907F | 17 | the safe. 18 when it is crushed |
| 908D | 37 | the weight |
| 909B | 1F | Berk |
| 90A9 | 20 | the fire creature |

## Scripts

What walks has a script: a row of words. A word with a high byte is a picture, and the object shows it for one pass. A word below 100 is an operation, and it takes no time. Operation 1 has a word after it, the place to go on. Operation 21 (decimal) has one too, for when Berk carries something. Operation 33 has a count, and repeats what follows up to 34.

| Operations, decimal | Used by |
|---|---|
| 2 to 5 | Berk: one step left, right, back, front, with what he carries or pushes |
| 6 to 14 | the bits of byte 3, and the way in byte 9 |
| 15 to 20 | Berk: lift, where the thing is while he turns, put down |
| 22 to 29 | the lift's lever, a throw, let go, the trap door's lever, the weight's lever, a fall into the trap door |
| 30 to 32 | tip, pour, upright again |
| 36 to 42 | the bird |
| 43 to 48 | the fire creature |
| 49 to 53 | the ghost |
| 54 to 61 | the worms |
| 62 to 71 | Drutt |
| 72 to 80 | the crusher |

`src/game/rules.c` has what each one does.

## Texts

A text for the menu or the panel is a list of places: a word with an attribute address, an attribute, and characters. 26 starts the next place, and 5D ends the text.

What the voice says is made of pieces. A piece has a byte in front that says when it is taken, and 5B ends it. The state byte of the order is `V`, and the thing in the lift has identity `T`.

| Byte | Meaning |
|---|---|
| 60 | this piece is said. 2B in it is a new line. 5D ends the text. 24 ends the piece, and the search goes on at the piece with the byte that follows |
| 21, id | goes on at the next piece when `T` is `id` |
| 29, ptr | the value at `ptr` is the bonus count |
| other | goes on at the next piece when `V` has one of these bits |

The skull's texts for an order end at 5B, one for each step of the order. When a step has more than one, 26 is between them. Each has a count in front: when it is 0, the skull says the text and sets the count to 1 to 3. When it is not, the count goes down by one and the next text gets its turn. When none is left, the skull says one of the four at DD1C.

## Sounds

F907 + 8 × number: how often, pulses, high time, low time, the step of each, and a byte with bit 7 set for no pause. The times are loops of 17 T-states. Without that bit there is a pause between the two halves of a pulse, of a length that comes from the bytes at this address and the next, in the ROM. A sound holds the game up until its end. The numbers go from 1 to 14.

The tune has two voices, one byte for each note, from FE3B and FF19. 40 ends a voice, and the voice starts again at the word at FC89 or FC8D. A note takes 24 × 256 turns of 96 T-states. A half wave of a note is the value at FD40 + C + note, in turns. In the first voice, a value of 80 and up after the C is added is a drum. For F0 to FE, bits 3 to 0 are four short parts, each with noise or without. FF is noise all through. C0 is a tone that falls. The byte of the second voice is then the pattern of the noise.

## How the game works

### Timing

A pass moves everything once and draws once, with no frame lock. It takes 111 ms, and 0.136 ms for each cell in the pictures that show, and 0.163 ms for each cell of the screen that changes, and then the sound. So there are about six passes a second.

### Orders

Order 1, the can of worms, is always first. Orders 2, 3 and 4 follow, by chance. For a Super Berk, order 5 comes at the end: everything has to go down the trap door. A learner has no order 5. An order has A0 steps of time, each 14 passes for a learner and F for a Super Berk. The bonus starts at 160 and goes down by one with each step. When the time is over, the game ends for a Super Berk, and a learner gets the next order.

The lift takes what is in it up, and there the order's state byte decides what the voice says and how many bonuses there are. A bonus is 50, and 25 for a learner. The panel writes two zeros after each number.

| Order | State | What has to be done |
|---|---|---|
| 1 | 72B8, count 72BD | three worms in the can |
| 2 | 72B5, count 72BF | four eggs in the pan, fried and hot from the stove |
| 3 | 72B6, count 72BE | four slimies in the pot, boiled and hot from the fire creature |
| 4 | 72B9, count 72C1 | the bottle of eyeball crush, filled three times from the vat |
| 5 | 72B4 | nothing left. Then the safe comes down |

### The trap door

The lever opens it when nothing of identity 14 or more is on it. What stands on it flies up. While it is open, a creature comes out: the bird for order 2, the fire creature for 3, the crusher for 4. When there is none, a creature comes by chance. For a Super Berk the ghost comes out by chance. What goes in is gone.

### Things

- The pan on the stove gets hot in 50 passes. After 200 it is too hot to hold. It cools down as fast.
- The fire creature heats the pot with its flame, 50 steps each time.
- A worm walks by chance, and Drutt eats the worms that he reaches, also from Berk's hands.
- An egg breaks when it lands on the floor.
- A seed in a pot grows in steps. Each step takes a time by chance, longer for each age. At the end it has an eyeball, which Berk takes, or which falls.
- The crusher jumps into the vat, and the juice of an eyeball runs into the bottle when that stands under the tap.
- The weight falls on what is under it, also when Berk walks up to the bench. The safe opens when the weight is at one height only. From higher up, it is crushed.
- A creature that hits Berk makes a flash, and he is on another screen.

### Random numbers

EAE2 has a 16-bit number `s`. The next one is 100 × s + FD - 2 × s in 24 bits, with the top byte taken from the rest. The answer for a range `n` is the high word of `s × n`. The Spectrum's frame counter gives the low byte at the start.

### Faults that are kept

- The skull speaks while Berk holds it, but the test reads another byte than it means to. In some states of the skull the answer is the wrong one.
- When the fire creature looks for the pot and Berk is in another depth, it compares with the address of its own routine.

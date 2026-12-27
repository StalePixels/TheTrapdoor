/* The memory plan of the game, and main memory's own functions.
 *
 *  0 to 3 of the MMU    the tape's code block, 0x8000 to 0xFFFF of the original
 *  4, 5                 main memory
 *  6, 7                 a bank of code
 *
 * Functions that need another page put it in MMU2 or MMU3, and then put the
 * block back. The 8K pages, beside those of SPO/OGE (spooge.h):
 *
 *  10           the texts and the panel as a Spectrum screen, at 0x4000
 *  18 to 23     Layer 2, one buffer
 *  32 to 36     the code block of the tape, unlocked, from 0x6000 on
 *  48 to 52     the same as it is on the tape, for the pictures
 *  96 to 101    Layer 2, the other buffer
 *  104 to 121   the painted characters (gfx/pictures.json)
 *  130 to 159   the six rooms, five pages each
 *  160 to 164   which cell has which character (data/cells.bin) */
#ifndef RUN_H
#define RUN_H

#include "trap.h"

#define BANK_RULES 12
#define BANK_FLOW 13
#define BANK_VIEW 22

#define PAGE_ZX 10
#define PAGE_L2_A 18
#define PAGE_TAPE 32            /* 0x6000 of the original */
#define PAGE_L2_B 96
#define PAGE_TILES 104
#define PAGE_ROOMS 130
#define PAGE_CELLS 160

#define TAPE_MMU2 (PAGE_TAPE + 3)
#define TAPE_MMU3 (PAGE_TAPE + 4)

/* data/rooms.bin and data/cells.bin, one after the other in the NEX */
#define ROOMS_SIZE 245760UL

/* data/cells.bin: tools/tiles.py */
#define CELLS_FIRST 0x9200
#define CELLS_LAST 0xD800
#define CELLS_LISTS (CELLS_LAST - CELLS_FIRST)
#define CELL_NONE 0xFFFF
#define CELL_ROOM 0xFFFE

extern volatile u16 ticks;      /* tenths of a millisecond */
void pace(u16 tenths);          /* the next pass starts this long after the last one */

#endif

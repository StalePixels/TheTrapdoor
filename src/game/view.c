/* The picture: 32 x 20 cells, drawn from the painted characters.
 *
 * The streams of the original give the cells of everything that shows, from the
 * back to the front. A painted character has clear pixels, so a cell of the
 * screen is a pile of them, with the room behind it. Layer 2 has two buffers.
 * A cell is drawn only when its pile is not the one that the buffer has. */
#include <string.h>
#include <arch/zxn.h>

#include "run.h"
#include "view.h"

#define CELLS 640
#define PILE_MAX 1400           /* the most that a screen has is about 700 */

typedef struct { u16 tile, below; } pile_t;
static u16 pile_free;
/* WORKAROUND(z88dk #3217): the plain form is four arrays with the names of the
 * pointers. The assembler warns about the address of an array in a bank. */
static pile_t pile_space[PILE_MAX];
static u16 cell_space[4 * CELLS];
static pile_t *piles = pile_space;
static u16 *top = cell_space;           /* the first of the pile of each cell, or 0 */
static u16 *sum = cell_space + CELLS;   /* tells one pile from another */
static u16 *shown = cell_space + 2 * CELLS;     /* the sums of what the two buffers have */
static u16 drawn;               /* cells in the streams */
/* WORKAROUND(z88dk #3217): the plain form is an array. */
static u8 room_space[2];
static u8 *room_shown = room_space;     /* the room that each buffer has */

/* The painted character of the cell at an address of the tape. */
static u16 tile_of(u16 at, u8 ch, u8 attr)
{
    u16 n = at - CELLS_FIRST, t;
    u16 *p;
    u8 i;

    ZXN_WRITE_MMU3(PAGE_CELLS + (u8)(n >> 12));
    t = ((u16 *)0x6000)[n & 0x0FFF];
    if ((t & 0x8000) && t < CELL_ROOM) {
        /* one of some characters, which are in a list */
        n = CELLS_LISTS + (t & 0x7FFF);
        ZXN_WRITE_MMU3(PAGE_CELLS + (u8)(n >> 12));
        p = (u16 *)0x6000 + (n & 0x0FFF);
        t = CELL_NONE;
        for (i = (u8)*p++; i; --i, p += 2)
            if ((u8)*p == ch && (u8)(*p >> 8) == attr) {
                t = p[1];
                break;
            }
    }
    ZXN_WRITE_MMU3(TAPE_MMU3);
    return t;
}

void cell_put(u8 x, u8 y, u8 ch, u8 attr, u8 black, u8 *from)
{
    u16 at = (u16)from | 0x8000, t, n;
    pile_t *p;

    (void)black;
    ++drawn;
    if (at < CELLS_FIRST || at >= CELLS_LAST)
        return;
    t = tile_of(at, ch, attr);
    if (t == CELL_NONE || pile_free == PILE_MAX)
        return;
    n = ((u16)y << 5) + x;
    p = &piles[pile_free];
    p->tile = t;
    p->below = t == CELL_ROOM ? 0 : top[n];
    top[n] = pile_free++;
    if (t == CELL_ROOM)
        sum[n] = 1;
    else {
        at = sum[n];
        sum[n] = (at << 3 | at >> 13) + t + 0x2F1B;
    }
}

/* The pixels of a cell come together here, 8 rows of 8. */
static u8 cell[64];

/* The first painted character. 0: no pixel of the room or of what is behind
 * shows. */
static u8 cell_first(u8 *from) __naked __z88dk_fastcall
{
    (void)from;
__asm
    ld de,_cell
    ld bc,#0x4000
f_next:
    ld a,(hl)
    ld (de),a
    and a,#0xFE                 ; 0xE2 shows the room, and hides the rest
    cp a,#0xE2
    jr z,f_clear
    inc hl
    inc de
    djnz f_next
    ld l,c
    ret
f_clear:
    ld c,#1
    inc hl
    inc de
    djnz f_next
    ld l,c
    ret
__endasm;
}

/* Puts a painted character under what is there. 0: as cell_first. */
static u8 cell_under(u8 *from) __naked __z88dk_fastcall
{
    (void)from;
__asm
    ld de,_cell
    ld bc,#0x4000
u_next:
    ld a,(de)
    cp a,#0xE3
    jr nz,u_there
    ld a,(hl)
    ld (de),a
u_there:
    and a,#0xFE
    cp a,#0xE2
    jr z,u_clear
u_full:
    inc hl
    inc de
    djnz u_next
    ld l,c
    ret
u_clear:
    ld c,#1
    jr u_full
__endasm;
}

static u8 *copy_from, *copy_to;

/* 8 rows of 8, from `cell` to Layer 2 */
static void cell_out(void) __naked
{
__asm
    ld hl,_cell
    ld de,(_copy_to)
    ld a,#8
o_row:
    ldi
    ldi
    ldi
    ldi
    ldi
    ldi
    ldi
    ldi
    ex de,hl
    ld bc,#0xF8
    add hl,bc
    ex de,hl
    dec a
    jr nz,o_row
    ret
__endasm;
}

/* the same, straight from the picture of the room */
static void room_out(void) __naked
{
__asm
    ld hl,(_copy_from)
    ld de,(_copy_to)
    ld a,#8
q_row:
    ldi
    ldi
    ldi
    ldi
    ldi
    ldi
    ldi
    ldi
    ld bc,#0xF8
    add hl,bc
    ex de,hl
    add hl,bc
    ex de,hl
    dec a
    jr nz,q_row
    ret
__endasm;
}

/* the 8 x 8 pixels of the room under what is in `cell` */
static void cell_room(u8 *from) __naked __z88dk_fastcall
{
    (void)from;
__asm
    ld de,_cell
    ld c,#8
m_row:
    ld b,#8
m_next:
    ld a,(de)
    and a,#0xFE
    cp a,#0xE2
    jr nz,m_full
    ld a,(hl)
    ld (de),a
m_full:
    inc hl
    inc de
    djnz m_next
    ld a,#0xF8
    add a,l
    ld l,a
    jr nc,m_same
    inc h
m_same:
    dec c
    jr nz,m_row
    ret
__endasm;
}

static void cell_make(u16 n, u8 room_page, u8 to_page)
{
    u16 k = top[n], t;
    u8 row = (u8)(n >> 5) >> 2, left = 1, first = 1;
    u16 at = ((n & 0x60) << 6) + (((u8)n & 0x1F) << 3);

    while (k && left) {
        t = piles[k].tile;
        k = piles[k].below;
        if (t == CELL_ROOM)
            break;
        ZXN_WRITE_MMU3(PAGE_TILES + (u8)(t >> 7));
        t = 0x6000 + ((t & 0x7F) << 6);
        if (first) {
            left = cell_first((u8 *)t);
            first = 0;
        } else
            left = cell_under((u8 *)t);
    }
    copy_to = (u8 *)0x6000 + at;
    if (first) {
        ZXN_WRITE_MMU2(room_page + row);
        ZXN_WRITE_MMU3(to_page + row);
        copy_from = (u8 *)0x4000 + at;
        room_out();
        return;
    }
    if (left) {
        ZXN_WRITE_MMU3(room_page + row);
        cell_room((u8 *)0x6000 + at);
    }
    ZXN_WRITE_MMU3(to_page + row);
    cell_out();
}

/* The hidden buffer gets the whole picture of the one that shows. */
static void buffer_copy(u8 from, u8 to)
{
    u8 n;
    for (n = 5; n; --n) {
        ZXN_WRITE_MMU2(from++);
        ZXN_WRITE_MMU3(to++);
        memcpy((u8 *)0x6000, (u8 *)0x4000, 0x2000);
    }
}

/* Draws the picture of this pass in the hidden buffer, waits for the end of the
 * pass, and shows it. */
void view_show(void)
{
    u16 n, changed = 0;
    u16 *s, *b, *was;
    u8 hidden = l2_page == PAGE_L2_A, room, page = hidden ? PAGE_L2_B : PAGE_L2_A;

    for (n = 0; n != CELLS; ++n)
        top[n] = sum[n] = 0;
    pile_free = 1;
    drawn = 0;
    pictures_draw();

    was = shown;
    if (hidden)
        was += CELLS;
    room = (u8)w_view >> 5;
    room = room == 7 ? 5 : room - 1;
    if (view_stale || room_shown[hidden] != room) {
        if (view_stale != 2 && room_shown[hidden ^ 1] == room) {
            buffer_copy(l2_page, page);
            memcpy(was, hidden ? shown : shown + CELLS, CELLS * 2);
        } else
            memset(was, 0xFF, CELLS * 2);
        if (view_stale)
            --view_stale;
    }
    room_shown[hidden] = room;
    room = PAGE_ROOMS + room * 5;
    s = sum;
    b = was;
    for (n = 0; n != CELLS; ++n, ++s, ++b)
        if (*s != *b) {
            *b = *s;
            cell_make(n, room, page);
            ++changed;
        }
    ZXN_WRITE_MMU2(TAPE_MMU2);
    ZXN_WRITE_MMU3(TAPE_MMU3);
    /* the time of a pass of the original, for as much on the screen */
    pace(1114 + drawn + (drawn >> 2) + (drawn >> 3) + changed + (changed >> 1));
    l2_page = page;
    ZXN_WRITE_REG(REG_LAYER_2_RAM_BANK, page >> 1);
}

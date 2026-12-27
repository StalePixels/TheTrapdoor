/* The Spectrum screen of the texts and the panel, and the same cells on
 * Layer 2. In main memory: it changes MMU2 and MMU3. */
#include <string.h>
#include <arch/zxn.h>

#include "spooge.h"
#include "mem/mem.h"
#include "run.h"
#include "colours.h"
#include "view.h"

u8 glyph[8];
u8 view_stale;
u8 l2_page = PAGE_L2_A;
u8 signs_on;

static const u8 shades[8][8] = { TEXT_SHADES };
static const u8 sign_ramps[5] = { SIGN_RAMPS };

#define ZX(a) (*(u8 *)(a))
#define L2 ((u8 *)0x6000)

static void windows_open(void)
{
    ZXN_WRITE_MMU2(PAGE_ZX);
}

static void windows_close(void)
{
    ZXN_WRITE_MMU2(TAPE_MMU2);
    ZXN_WRITE_MMU3(TAPE_MMU3);
}

#define ROWS_AT(at) ((u8 *)(((((at) >> 8) & 3) << 11 | 0x4000) | ((at) & 0xFF)))

static u8 pixels[64];

static void pixels_show(u8 page, u16 offset)
{
    u8 y, x, *p = pixels, *to = L2 + offset;
    ZXN_WRITE_MMU3(page);
    for (y = 8; y; --y) {
        for (x = 8; x; --x)
            *to++ = *p++;
        to += 0xF8;
    }
}

/* a cell of a sign of the title: the painted light, in the colour of the paper */
static void sign_make(u8 row, u8 col, u8 paper)
{
    static pic_t pic;
    u8 n, c, *p, *to = pixels;

    if (col >= 9)
        col -= 23;
    while (row >= 6)
        row -= 6;
    pic_get(PIC_FRONT_SIGN, &pic);
    ZXN_WRITE_MMU3(pic.page);
    p = L2 + pic.off + ((u16)(u8)(row * 9 + col) << 6);
    paper = sign_ramps[paper - 2] - C_SIGN;
    for (n = 64; n; --n) {
        c = *p++;
        *to++ = c ? c + paper : 0;
    }
}

/* the cell of an attribute address on Layer 2, from the Spectrum screen */
static void cell_show(u16 at)
{
    u8 row = (u8)((at - 0x5800) >> 5), col = (u8)at & 0x1F, a = ZX(at), b, y, x, ink, paper;
    u8 *from = ROWS_AT(at), *to = pixels;
    u16 offset = ((u16)(row & 3) << 11) + (col << 3);

    paper = a >> 3 & 7;
    if (signs_on && (col < 9 || col >= 23) && !(a & 7) && paper >= 2)
        sign_make(row, col, paper);
    else
        for (y = 0; y != 8; ++y) {
            b = *from;
            from += 0x100;
            ink = shades[a & 7][y];
            paper = shades[a >> 3 & 7][y];
            for (x = 8; x; --x) {
                *to++ = b & 0x80 ? ink : paper;
                b <<= 1;
            }
        }
    row >>= 2;
    pixels_show(PAGE_L2_A + row, offset);
    pixels_show(PAGE_L2_B + row, offset);
}

/* A letter over the picture: `glyph` in the colour of the ink, with a shadow.
 * What is beside it comes from the other buffer. */
void letter_draw(u16 at, u8 attr)
{
    u8 row = (u8)((at - 0x5800) >> 5), y, x, b, s = 0, ink, *to = pixels, *from;
    u8 page = row >> 2, other = l2_page == PAGE_L2_A ? PAGE_L2_B : PAGE_L2_A;
    u16 offset = ((u16)(row & 3) << 11) + (((u8)at & 0x1F) << 3);

    ZXN_WRITE_MMU3(other + page);
    from = L2 + offset;
    for (y = 0; y != 8; ++y) {
        b = glyph[y];
        ink = shades[attr & 7][y];
        for (x = 8; x; --x) {
            *to++ = b & 0x80 ? ink : s & 0x80 ? 0 : *from;
            ++from;
            b <<= 1;
            s <<= 1;
        }
        from += 0xF8;
        b = glyph[y];
        s = b | b >> 1 | b << 1;
    }
    pixels_show(l2_page + page, offset);
    ZXN_WRITE_MMU3(TAPE_MMU3);
}

void glyph_get(u16 font, u8 ch)
{
    u8 y, *p = P(font + ((u16)ch << 3)), *d = glyph;
    for (y = 8; y; --y)
        *d++ = *p++;
}

void glyph_draw(u16 at, u8 attr)
{
    u8 y, *d;
    windows_open();
    d = ROWS_AT(at);
    for (y = 0; y != 8; ++y) {
        *d = glyph[y];
        d += 0x100;
    }
    ZX(at) = attr;
    cell_show(at);
    windows_close();
}

void attr_fill(u16 at, u8 n, u8 attr)
{
    windows_open();
    for (; n; --n) {
        ZX(at) = attr;
        cell_show(at);
        ++at;
    }
    windows_close();
}

/* The bar is 19 cells and a bit. Its rows 1 to 6 fill from the left. */
void bar_step(u8 attr)
{
    u8 n, y, *p = (u8 *)0x51A4;
    windows_open();
    for (n = 0; n != 0x13 && *p == 0xFF; ++n)
        ++p;
    for (y = 6; y; --y) {
        *p = *p >> 1 | 0x80;
        p += 0x100;
    }
    windows_close();
    attr_fill(0x5AA4, 0x14, attr);
}

void cells_clear(void)
{
    view_stale = 2;
}

void screen_flash(u8 attr)
{
    u8 page, c = shades[attr & 7][0];
    u16 n;
    u8 *p;
    for (page = 0; page != 5; ++page) {
        ZXN_WRITE_MMU3(l2_page + page);
        p = L2;
        for (n = 0x2000; n; --n)
            *p++ = c;
    }
    ZXN_WRITE_MMU3(TAPE_MMU3);
}

/* both buffers black, before the palette of the game */
void screen_clear(void)
{
    u8 page, i;
    for (i = 0; i != 2; ++i)
        for (page = 0; page != 6; ++page) {
            ZXN_WRITE_MMU3((i ? PAGE_L2_A : PAGE_L2_B) + page);
            memset(L2, 0, 0x2000);
        }
    ZXN_WRITE_MMU3(TAPE_MMU3);
}

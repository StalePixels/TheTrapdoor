/* The pictures of the original. A picture is a stream of cells and of
 * operations (docs/tape-map.md). This reads the streams of everything that
 * shows and gives each cell to cell_put, from the back to the front. */
#include "trap.h"
#include "view.h"

static u8 px, py;               /* the cell */
static u8 ox, oy;               /* where the object starts */

static void stream(u8 *p);

static u8 *at(u8 *p) { return P(*(u16 *)p); }

static void stream(u8 *p)
{
    u8 c, d, n, a;
    u8 *q, *loop = 0;

    for (;;) {
        while ((c = *p) < 0xEE) {
            q = p++;
            a = V(0x7308);
            if (!a)
                a = *p++;
            d = *p++;
            if (px < 0x20 && py < 0x14)
                cell_put(px, py, c, a, d & 0x80, q);
            d &= 0x7F;
            if (d <= 0x20)
                ++py;
            px += d - 0x20;
        }
        ++p;
        switch (c) {
        case 0xEE:              /* n times */
            V(0x7302) = *p++;
            loop = p;
            break;
        case 0xEF:
            if (--V(0x7302))
                p = loop;
            break;
        case 0xF0:
            sound(*p++);
            break;
        case 0xF1:              /* one of n cells */
            n = rnd(*p++);
            p += n + n + n;
            break;
        case 0xF2:              /* one attribute for the cells that follow */
            V(0x7308) = *p++;
            break;
        case 0xF3:              /* the next of n pictures */
            n = *p + 1;
            if (n >= p[1])
                n = 0;
            *p = n;
            p = at(p + 2 + n + n);
            break;
        case 0xF4:              /* the font */
            V(0x7306) = *p++;
            break;
        case 0xF7:              /* as F5, each n times */
            n = *p + 1;
            *p = n;
            if (n != p[1]) {
                p += 2;
                p += *p + 1;
                break;
            }
            *p = 0;
            p += 2;
            /* FALLTHROUGH */
        case 0xF5:              /* one of n characters, for the next cell */
            n = p[(u8)(rnd(*p) + 1)];
            p += *p + 1;
            *p = n;
            break;
        case 0xF6:              /* one of n pictures */
            n = rnd(*p++);
            p = at(p + n + n);
            break;
        case 0xF8:              /* another picture instead */
            p = at(p);
            break;
        case 0xF9:              /* one of n pictures, for a time */
            q = p + 2 + (p[1] << 2);
            if (!--*q) {
                n = rnd(*p);
                p[1] = n;
                q = p + 2 + (n << 2);
                *q = rnd(q[1]) + 1;
            }
            p = at(q + 2);
            break;
        case 0xFA:              /* to another cell */
            py += p[0];
            px += p[1];
            p += 2;
            break;
        case 0xFB:              /* another picture, then go on */
            stream(at(p));
            p += 2;
            break;
        case 0xFC:              /* another picture for a full bin */
            p = OB(BERK)->f2 & 0x10 ? at(p) : p + 2;
            break;
        case 0xFD:              /* a picture for the width of what Berk carries */
            p = at(p + (V(0x72ED) << 1));
            break;
        case 0xFE:
            oy = py += p[0];
            ox = px += p[1];
            p += 2;
            break;
        default:                /* the end: back to the start of the object */
            V(0x7308) = 0;
            py = oy;
            px = ox;
            return;
        }
    }
}

/* All objects that show, the rows from the wall to the front. */
void pictures_draw(void)
{
    obj_t *o;
    u8 row, first = w_view, last = w_view >> 8;

    for (row = 0; row != 6; ++row)
        for (o = OB(FIX_FIRST); o->id != 0xFF; ++o)
            if (o->id && !(o->id & 0x80) && o->row == row && last >= o->left && o->right >= first) {
                oy = py = o->top - 0x14;
                ox = px = o->left - first;
                stream(P(o->pic));
            }
}

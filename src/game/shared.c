/* State and small functions that code in every bank uses. */
#include "trap.h"

u8 vars[0x70];
u16 cur;

/* The original's random numbers: 75 times the last one, modulo 65537, and the
 * result times n is the answer. */
u8 rnd(u8 n)
{
    u16 s = AW(0xEAE2), h, p;
    u8 a = s >> 8;

    if (n < 2)
        n = 2;
    /* 256 * s + 253 - 2 * s, in 24 bits, then folded */
    h = (u16)(s << 8) | 0xFD;
    if (h < s)
        --a;
    h -= s;
    if (h < s)
        --a;
    h -= s;
    if (h < a)
        ++h;
    h -= a;
    AW(0xEAE2) = h;
    /* the high byte of h * n, in two parts */
    p = (u16)(u8)h * n;
    h = (u16)(u8)(h >> 8) * n + (p >> 8);
    return h >> 8;
}

void sound(u8 n)
{
    if ((n & 0x80) || !V(0x7309))
        V(0x7309) = n;
}

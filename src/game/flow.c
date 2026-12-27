/* The course of a game: the menu, the orders, the lift, the texts. */
#include "trap.h"
#include "view.h"
#include "run.h"

static u16 font;

/* --- text */

/* Texts are on the tape with their places: attribute address, colour, then
 * characters. '&' starts another place, ']' ends the text. */
static void text_at(u16 p)
{
    u16 at;
    u8 c, a;
    for (;;) {
        at = AW(p);
        a = A(p + 2);
        p += 3;
        for (;;) {
            c = A(p);
            ++p;
            if (c == 0x5D)
                return;
            if (c == 0x26)
                break;
            glyph_get(font, c);
            glyph_draw(at++, a);
        }
    }
}

/* four digits, with spaces in front, into a text */
static void number_put(u16 to, u16 n)
{
    u16 ten = 1000;
    u8 i, d, seen = 0;
    for (i = 0; i != 4; ++i) {
        if (i == 3) {
            d = n;
            seen = 1;
        } else {
            d = 0;
            while (n >= ten) {
                n -= ten;
                ++d;
            }
            ten = i ? 10 : 100;
        }
        if (d)
            seen = 1;
        A(to + i) = seen ? d + 0x30 : 0x20;
    }
}

static void bonus_show(void)
{
    number_put(0xAF34, VW(0x72DB));
    font = FONT_ROM;
    text_at(0xAF31);
}

static void score_show(void)
{
    number_put(0xAF17, VW(0x72DD));
    font = FONT_ROM;
    text_at(0xAF14);
    bonus_show();
}

/* --- the speech bubbles */

#define TEXT_FONT 0xE42B
#define BUF 0xFC20              /* the text that shows. Nothing else uses the place */

/* a byte of the tape, or a variable */
static u8 byte_at(u16 a) { return a & 0x8000 ? A(a) : V(a); }

static u16 to_end(u16 p)
{
    while (A(p) != 0x5B)
        ++p;
    return p;
}

/* half a letter: thick and shaken by `shake` */
static void letter_half(u16 at, u8 e, u8 attr, u8 thick, u8 shake)
{
    u8 y, a, l, h, n;
    u8 *p = P(TEXT_FONT + ((u16)e << 3));

    if (shake == 2)
        ++p;
    else if (shake == 3)
        --p;
    for (y = 0; y != 8; ++y) {
        a = *p++;
        if (thick) {
            l = h = a;
            n = thick;
            for (;;) {
                l <<= 1;
                a |= l;
                if (!--n)
                    break;
                h >>= 1;
                a |= h;
                if (!--n)
                    break;
            }
        }
        if (!shake)
            a <<= 1;
        else if (shake == 1)
            a >>= 1;
        glyph[y] = a;
    }
    letter_draw(at, attr);
}

static void bubble_show(void)
{
    u8 step, ink, c, e, n, shake, letters;
    u16 line, at, p, q;

    for (step = 1; step != 0x97; ++step) {
        ink = step >> 3;
        if (!ink)
            ink = 1;
        if (ink > 7)
            ink = 7;
        p = BUF;
        line = 0x58C0;
        letters = 0;
        do {
            q = p;
            for (n = 0; (c = A(q)) != 0x24 && c != 0x2B && c != 0x5D; ++q)
                ++n;
            at = line + ((u8)(0x20 - n) >> 1);
            letters += n;
            for (; n; --n) {
                c = A(p);
                ++p;
                if (c == 0x2E) e = 0x14;
                else if (c == 0x2C) e = 0x16;
                else if (c == 0x21) e = 0x1A;
                else if (c == 0x27) e = 0x18;
                else if (c == 0x20) e = 0x20;
                else e = (c - 0x30) << 1;
                shake = rnd(8);
                letter_half(at, e, ink | 0x40, 7 - ink, shake);
                letter_half(at + 0x20, e + 1, ink | 0x40, 7 - ink, shake);
                ++at;
            }
            c = A(p);
            ++p;
            line += 0x60;
        } while (c != 0x5D);
        text_pace(letters);
    }
    cells_clear();
}

/* A text that depends on what has been done. Each piece has a byte that says
 * when it is taken, and '[' ends it. */
static void bubble(u16 p)
{
    u16 to;
    u8 c, n;

    for (n = 10; n; --n) {
        A(0xF958) = rnd(0x10) + 0x14;
        sound(0x0A);
        sound_play();
    }
    V(0x72F1) = 0;
    to = BUF;
    ++p;
    for (;;) {
        ++p;
        c = A(p);
        if (c == 0x60) {
            ++p;
            do {
                c = A(p);
                A(to) = c;
                ++to;
                ++p;
            } while (c != 0x24 && c != 0x5D);
            if (c == 0x5D)
                break;
            c = A(p);
            do
                p = to_end(p) + 1;
            while (A(p) != c);
        } else if (c == 0x21) {
            ++p;
            if (V(0x72C5) == A(p))
                p = to_end(p) + 1;
        } else if (c == 0x29) {
            V(0x72F1) = byte_at(AW(p + 1));
            p += 2;
        } else if (V(0x72EB) & c)
            p = to_end(p) + 1;
    }
    bubble_show();
}

static void bubble_n(u16 p, u8 n)
{
    do
        p = to_end(p) + 1;
    while (--n);
    bubble(p - 1);
}

/* --- the score */

static void count_up(void)
{
    attr_fill(0x5AB9, 6, 0x78);
    sound(2);
    sound_play();
    wait_ms(490);
    while (VW(0x72DB)) {
        --VW(0x72DB);
        ++VW(0x72DD);
        score_show();
        pace(25);
        sound(1);
        sound_play();
    }
    score_show();
}

/* the bar of the time, empty */
static void bar_clear(void)
{
    u8 n;
    V(0x72F0) = 0;
    font = 0xAD17;
    text_at(0xAD54);
    glyph_get(0xAD17, 0);
    for (n = 0; n != 0x14; ++n)
        glyph_draw(0x5AA4 + n, 2);
}

/* --- a new game */

static void copy(u16 to, u16 from, u16 n)
{
    u8 *d = P(to), *s = P(from);
    for (; n; --n)
        *d++ = *s++;
}

#define SAVED 0xFA0E
#define SAVED_VARS (SAVED + 0x1CF)

void game_keep(void)
{
    u8 n;
    copy(SAVED, OBJ_FIRST, 0x1CE);
    for (n = 0; n != 0x3A; ++n)
        A(SAVED_VARS + n) = V(0x72AE + n);
}

void game_reset(void)
{
    obj_t *o;
    u8 n;

    if (VW(0x72DD) >= VW(0x72F3)) {
        VW(0x72F3) = VW(0x72DD);
        number_put(0xF516, VW(0x72DD));
    }
    number_put(0xF504, VW(0x72DD));

    copy(OBJ_FIRST, SAVED, 0x1CE);
    o = OB(0x8D7D);
    o->top = 0x1D;
    o->bot = 0x23;
    o = OB(0x8E87);
    for (n = 0; n != 6; ++n, ++o)
        o->id = A(0xEDC9 + n);
    AW(0x9177) = 0xA809;
    for (n = 0; n != 0x3A; ++n)
        V(0x72AE + n) = A(SAVED_VARS + n);
}

/* the panel */
void game_screen(void)
{
    u8 n;
    signs_on = 0;
    V(0x72F2) = 0x64;
    cells_clear();
    glyph_get(0xAD17, v_learner ? 4 : 5);
    for (n = 0; n != 0x80; ++n)
        glyph_draw(0x5A80 + n, v_learner ? 0x7A : 0x68);
    score_show();
}

/* --- the orders */

/* one of n that has not been taken */
static u8 pick(u16 list, u8 n)
{
    u16 p;
    u8 a;
    AW(0xACE2) = list;
    A(0xAD03) = n;
    for (;;) {
        p = list + rnd(n);
        for (a = n; a; --a) {
            if (!(A(p) & 0x80)) {
                a = A(p);
                A(p) = a | 0x80;
                return a;
            }
            ++p;
            if (A(p) & 0x40)
                p = list;
        }
        for (a = n, p = list; a; --a, ++p)
            A(p) &= 0x7F;
    }
}

u8 game_end(void)
{
    bubble(v_learner ? 0xDDD5 : 0xDDF7);
    bubble_n(0xDF0D, v_last & 0x10 ? 6 : v_last & 0x20 ? 7 : v_done + 1);
    tune_wait(1, 0);
    return 1;
}

static void order_give(u8 n)
{
    v_order = n;
    bubble_n(0xDE63, n);
    bar_clear();
    V(0x72DB) = 0xA0;
    score_show();
}

/* The next order. 1: there is none, the game has ended. */
static u8 order_next(void)
{
    u8 n, a;
    u8 *p = &V(0x72C9);

    if (!(v_last & 1)) {
        if (!V(0x72C8)) {
            V(0x72C8) = 1;
            *p |= 0x80;
            order_give(1);
            return 0;
        }
        p += rnd(4);
        for (n = 4; n; --n) {
            if (!(*p & 0x80)) {
                a = *p;
                *p = a | 0x80;
                order_give(a);
                return 0;
            }
            ++p;
            if (*p & 0x40)
                p = &V(0x72C9);
        }
        if (v_done >= 4 && !v_learner) {
            obj_t *o = OB(0x8F75);
            for (n = 3; n; --n, ++o) {
                o->id = 0x12;
                o->f1 = 0x1B;
                o->pic = 0xA082;
            }
            order_give(5);
            return 0;
        }
    }
    count_up();
    wait_ms(490);
    if (v_last & 0x20) {
        V(0x72DB) = 0xC8;
        score_show();
        count_up();
    }
    return game_end();
}

u8 order_pass(void)
{
    u8 a, b;

    if (!v_helper && !(v_world & 2)) {
        if (!V(0x72C8))
            v_helper = 1;
        else if (v_order == 5)
            v_helper = 5;
        else if (v_order)
            v_helper = pick(0xAB71, 4);
    }
    if (V(0x72F2)) {
        --V(0x72F2);
        return 0;
    }
    if (!v_order)
        return order_next();
    if (V(0x72CE) || --V(0x72C6))
        return 0;
    V(0x72C6) = v_learner ? 0x14 : 0x0F;
    a = ++V(0x72F0);
    if (a >= 0xA0) {
        /* too late */
        sound(0x0B);
        sound_play();
        if (v_order == 5 || !v_learner)
            return game_end();
        v_order = 0;
        if (v_helper == 1)
            v_helper = 0;
        bubble(0xDDB4);
        bar_clear();
        count_up();
        V(0x72F2) = 0x46;
        return 0;
    }
    if (a >= 0x9C)
        b = 0xC7;
    else
        for (b = 0x40; ; a -= 0x17) {
            ++b;
            if (a < 0x17)
                break;
        }
    bar_step(b);
    if (VW(0x72DB)) {
        --VW(0x72DB);
        bonus_show();
    }
    return 0;
}

/* --- the lift */

static void order_judge(void)
{
    u16 p;
    if (v_order == 5) {
        bubble(v_last & 0x80 ? 0xDFF9 : 0xDFE3);
        return;
    }
    p = 0xE24E + ((v_order - 1) << 2);
    V(0x72EB) = byte_at(AW(p));
    bubble(AW(p + 2));
}

void lift_pass(void)
{
    obj_t *lift = OB(0x8D7D), *o;
    u8 a = V(0x72CE), n, d;

    if (!a)
        return;
    o = OB(lift->link);
    if (a == 0x1C) {
        V(0x72CE) = 0;
        if (o->id >= 0x14 && (o->f1 & 0x40)) {
            o->f1 &= ~0x40;
            o->row += 2;
            o->top += 2;
            o->bot += 2;
            v_world &= ~8;
        }
        OB(0x8D8B)->pic = 0xA827;
        return;
    }
    V(0x72CE) = ++a;
    if (a != 0x0F) {
        sound(0x0C);
        d = a < 0x0F ? 0xFF : 1;
        lift->top += d;
        lift->bot += d;
        if (o->f1 & 0x40) {
            o->top += d;
            o->bot += d;
        }
        return;
    }
    if (!v_order)
        return;
    if (v_order == 5) {
        o = lift;
        if (v_last & 0x40)
            return;
        if (v_last & 0x80) {
            v_last |= 0x40;
            OB(0x907F)->id = 0x17;
            OB(0x907F)->f1 |= 0x40;
            lift->link = 0x907F;
        }
    } else {
        if (!(o->f1 & 0x40))
            return;
        V(0x72C5) = o->id;
    }
    order_judge();
    if (!V(0x72F1))
        return;
    v_world &= ~8;
    if (v_order == 1) {
        obj_t *w = OB(0x8F9F);
        v_helper = 0;
        for (n = 3; n; --n, ++w) {
            w->id = 0;
            w->f1 &= ~0x20;
        }
    }
    o->id = 0;
    v_order = 0;
    ++v_done;
    count_up();
    bar_clear();
    V(0x72F2) = 0x50;
    do {
        VW(0x72DB) = v_learner ? 0x19 : 0x32;
        score_show();
        count_up();
    } while (--V(0x72F1));
}

/* After four orders everything has to go. */
void last_order_look(void)
{
    obj_t *o;
    if (v_order != 5 || (v_last & 0x80))
        return;
    for (o = OB(OBJ_FIRST); ; ++o) {
        if (o->id == 0x37) {
            v_last |= 0x80;
            return;
        }
        if (o->id && o->id != 1 && !(o->id & 0x80))
            return;
    }
}

/* --- the skull's advice, in the panel */

#define HINT_ON A(0xD7CD)
#define HINT_TEXT AW(0xD7CE)
#define HINT_AT AW(0xD7D0)
#define HINT_TIME A(0xD7D2)
#define SKULL_PIC AW(0x8EF3)

static void hint_clear(void) { attr_fill(0x5AC1, 0x17, 0); }

static u16 hint_next(u16 p)
{
    while (A(p) != 0x5B && A(p) != 0x26)
        ++p;
    return p + 1;
}

/* one letter */
static void hint_letter(void)
{
    u16 p = HINT_TEXT;
    u8 y, c;
    glyph_get(FONT_ROM, A(p));
    for (y = 0; y != 8; ++y)
        glyph[y] |= glyph[y] >> 1;
    glyph_draw(HINT_AT, 0x47);
    SKULL_PIC = 0x9C8A;
    ++p;
    HINT_TEXT = p;
    ++HINT_AT;
    c = A(p);
    if (c == 0x5B || c == 0x26) {
        HINT_ON &= ~1;
        SKULL_PIC = 0x9C9E;
        if (V(0x72C7)) {
            V(0x72C7) = 0xFE;
            HINT_TIME = 0x2F;
        }
    }
}

static void hint_say(u16 p)
{
    u16 q;
    u8 n = 0;
    for (q = p; A(q) != 0x5B && A(q) != 0x26; ++q)
        ++n;
    n = n > 0x17 ? 0 : (u8)(0x17 - n) >> 1;
    HINT_TEXT = p;
    HINT_AT = 0x5AC1 + n;
    hint_letter();
}

static void hint_nth(u16 p, u8 n)
{
    for (; n; --n)
        p = hint_next(p);
    hint_say(p);
}

/* how far the player is with the order */
static u8 hint_step(void)
{
    u8 a, w = v_world & 0x80;
    switch (v_order) {
    case 1:
        if (A(0x9001)) return 1;
        a = V(0x72BD);
        if (!a) return OB(0x902B)->left < 0x5E ? 2 : 3;
        return a == 3 ? 5 : 4;
    case 2:
        if (w && v_helper != 2) return 1;
        if (OB(0x9055)->id && OB(0x9055)->left < 0x5E) return 2;
        a = V(0x72C0);
        if (!a && !w) return 3;
        if (!a) return 4;
        if (V(0x72BF) != a) return 5;
        return a != 4 ? 6 : 7;
    case 3:
        a = V(0x72B6);
        if (w && v_helper != 3) return 1;
        if (OB(0x9063)->left < 0x5E) return 3;
        if (!(a & 2)) return 4;
        if (a & 4) return 5;
        if (w && !(a & 0x40)) return 7;
        if (!(a & 0x40)) return 8;
        if (!(a & 1)) return 9;
        return a & 0x10 ? 11 : 10;
    case 4:
        a = V(0x72B9);
        if (V(0x72C1) == 3) return 1;
        if (!(a & 2)) return 2;
        if (!(a & 0x10)) return 3;
        if (!w) return 4;
        if (v_helper != 4) return 5;
        return a & 4 ? 6 : 7;
    }
    return v_last & 0x80 ? 2 : 1;
}

static void hint_new(void)
{
    u16 p;
    u8 n = hint_step(), c;

    if (!v_order) {
        hint_nth(0xDA66, rnd(6) + 1);
        return;
    }
    p = AW(0xD965 + (v_order << 1));
    do
        while (A(hint_next(p) - 1) == 0x26)
            p = hint_next(p);
    while (p = hint_next(p), --n);
    /* Each text has a count of how often it has to wait. */
    for (;;) {
        c = A(p);
        if (!c) {
            A(p) = rnd(3) + 1;
            hint_say(p + 1);
            return;
        }
        A(p) = c - 1;
        p = hint_next(p);
        if (A(p - 1) != 0x26)
            break;
    }
    hint_nth(0xDD1C, rnd(4) + 1);
}

/* The skull talks when Berk holds it. The original takes the bit from another
 * byte than it means to, so it also talks, or not, in some other states: a bit
 * for each value of the top three bits of f1. */
static u8 skull_talks(void)
{
    obj_t *o = OB(OBJ_FIRST);
    return (o->id & 0x80 ? 0xA3 : 0xA6) >> (o->f1 >> 5) & 1;
}

void hints_pass(void)
{
    u8 w = V(0x72C7), e;

    if (w == 0xFF)
        return;
    ++HINT_TIME;
    if (w) {
        if (HINT_TIME < 0x32) {
            if (HINT_ON & 1)
                hint_letter();
            else if (w != 0xFE) {
                HINT_ON |= 1;
                hint_clear();
                e = w;
                hint_nth(0xDD54, e);
            }
            return;
        }
    } else if (skull_talks()) {
        if (HINT_ON & 1) {
            hint_letter();
            return;
        }
        if (HINT_TIME < 0x32) {
            if (HINT_TIME == 6) {
                HINT_ON |= 1;
                hint_clear();
                hint_new();
            }
            return;
        }
    }
    HINT_TIME = 0;
    HINT_ON = 0;
    V(0x72C7) = 0xFF;
    SKULL_PIC = 0x9C9E;
    hint_clear();
}

/* --- the menu */

static void middle_clear(void)
{
    u8 r;
    for (r = 0; r != 0x18; ++r)
        attr_fill(0x5809 + ((u16)r << 5), 0x0E, 0);
}

/* the eight signs, each in a colour that its neighbour does not have */
static void signs_colour(void)
{
    u16 at;
    u8 n, r, a;
    for (n = 0; n != 8; ++n) {
        a = 5;
        do
            a = rnd(a);
        while (a == A(0xF740));
        A(0xF740) = a;
        a = (a + 2) << 3;
        at = AW(0xF6C6 + (n << 1));
        for (r = 6; r; --r) {
            attr_fill(at, 9, a);
            at += 0x20;
        }
    }
}

static void signs_draw(void)
{
    u16 at;
    u8 n, r, c, ch;
    for (n = 0; n != 8; ++n) {
        at = AW(0xF6C6 + (n << 1));
        ch = 1;
        for (r = 6; r; --r) {
            for (c = 9; c; --c) {
                glyph_get(0xF741, ch++);
                glyph_draw(at++, 0);
            }
            at += 0x17;
        }
    }
    signs_colour();
}

static void keys_show(u8 attr, u8 n)
{
    u16 at = 0x590C, p = 0xF5FB;
    for (; n; --n) {
        glyph_get(FONT_ROM, A(p));
        ++p;
        glyph_draw(at, attr);
        at += 0x40;
    }
    signs_colour();
}

static void key_up_wait(void) { tune_wait(0, 1); }

#define JOYSTICK A(0xF602)

static void keys_define(void)
{
    u16 at = 0x590C, p, q;
    u8 n, k, i;

    JOYSTICK = 0;
    p = 0xF5FB;
    for (n = 7; n; --n, ++p)
        A(p) = 0x3F;
    keys_show(0xC7, 7);
    key_up_wait();
    p = 0xF5FB;
    for (n = 7; n; --n) {
        do {
            tune_wait(0, 0);
            k = key_get();
            q = 0xF5FB;
            for (i = 7; k && i; --i, ++q)
                if (k == A(q))
                    k = 0;
        } while (!k);
        A(p) = k;
        ++p;
        signs_colour();
        glyph_get(FONT_ROM, k);
        glyph_draw(at, 0x4F);
        at += 0x40;
    }
}

static void menu(void)
{
    u8 k;
    font = FONT_ROM;
    text_at(0xF474);
    if (!JOYSTICK) {
        keys_show(0x68, 7);
        key_up_wait();
    }
    for (;;) {
        tune_wait(0, 0);
        k = key_get();
        if (k == 'C')
            return;
        if (k == 'J') {
            JOYSTICK = 1;
            keys_show(0, 5);
            continue;
        }
        if (k == 'R')
            keys_define();
        else if (k == 'K')
            JOYSTICK = 0;
        else
            continue;
        keys_show(0xC7, 7);
        keys_show(0x68, 7);
        key_up_wait();
    }
}

void front_run(void)
{
    u8 k;
    signs_on = 1;
    middle_clear();
    signs_draw();
    menu();
    middle_clear();
    signs_colour();
    font = FONT_ROM;
    text_at(0xF407);
    v_learner = 0;
    for (;;) {
        tune_wait(0, 0);
        k = key_get();
        if (k == 'S')
            return;
        if (k == 'L') {
            v_learner = 1;
            return;
        }
    }
}

void game_over(void)
{
    bubble(0xDFBB);
    game_end();
}

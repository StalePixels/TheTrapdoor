/* What moves: the scripts, Berk, the things that he uses, and the creatures.
 * Numbers above 0x7000 are addresses of the original (docs/tape-map.md). */
#include "trap.h"

static obj_t *ix;               /* the object that the code works on */
static obj_t *iy;
static u16 hl;                  /* the place in its script */

static void ops(void);

/* The script goes on with the next entry, or at another place. */
static void next(void) { hl += 2; ops(); }
static void go(u16 at) { hl = at; ops(); }

#define CARRY (ix->f3 & 0x10)
#define HELD OB(w_held)

static void move_x(obj_t *o, u8 d) { o->left += d; o->right += d; }
static void move_y(obj_t *o, u8 d) { o->top += d; o->bot += d; }
#define UP(o) move_y(o, 0xFF)
#define DOWN(o) move_y(o, 1)
#define LEFT(o) move_x(o, 0xFF)
#define RIGHT(o) move_x(o, 1)

static void copy10(u16 to, u16 from)
{
    u8 n, *d = P(to), *s = P(from);
    for (n = 10; n; --n)
        *d++ = *s++;
}

/* --- what is where. Each search leaves the object in w_found and returns its
 * id, or NONE. */

static u8 found(obj_t *o)
{
    w_found = (u16)((u8 *)o - P(0x8000)) | 0x8000;
    return o->id;
}

/* something in the way, one row back (c = 1) or in the same row (c = 0) */
static u8 block_at(u16 from, u8 c)
{
    obj_t *o;
    for (o = OB(from); o->id != 0xFF; --o) {
        if (!o->id || (o->id & 0x80) || o->id == ix->id)
            continue;
        if ((o->f1 & 0x22) != 2)
            continue;
        if ((u8)(o->row + c) != ix->row)
            continue;
        if (ix->bot < o->top || o->bot < ix->top || ix->right < o->left || o->right < ix->left)
            continue;
        return found(o);
    }
    return NONE;
}
#define behind_big() block_at(0x90A9, 0)
#define behind() block_at(0x908D, 1)
#define inside() block_at(0x908D, 0)

/* something below: any = 1 takes what is inside another thing too */
static u8 below(u8 any, u8 c)
{
    obj_t *o;
    for (o = OB(FIX_FIRST); o->id != 0xFF; ++o) {
        if (!o->id || (o->id & 0x80) || o->id == ix->id)
            continue;
        if (!(o->f1 & 1) || (!any && (o->f1 & 0x20)))
            continue;
        if ((u8)(o->row - c) != ix->row)
            continue;
        if (ix->bot < o->top || o->bot < ix->top || ix->right < o->left || o->right < ix->left)
            continue;
        return found(o);
    }
    return NONE;
}
#define floor_any() below(1, 0)
#define floor_here() below(0, 0)
#define floor_front() below(0, 1)

/* something that touches the left or the right side */
static u8 side(u8 right, u8 c)
{
    obj_t *o;
    for (o = OB(FIX_FIRST); o->id != 0xFF; ++o) {
        if (!o->id || (o->id & 0x80) || o->id == ix->id)
            continue;
        if ((o->f1 & 0x24) != 4)
            continue;
        if (o->id != 0x33 && (u8)(o->row - c) != ix->row)
            continue;
        if (ix->bot < o->top || o->bot < ix->top)
            continue;
        if (right ? (u8)(ix->right + 1) != o->left : (u8)(ix->left - 1) != o->right)
            continue;
        return found(o);
    }
    return NONE;
}
#define left_wall(c) side(0, c)
#define right_wall(c) side(1, c)

/* Is Berk in front of the thing? 0: yes, 1: it is to the right, 2: to the left */
static u8 in_front(void)
{
    u8 a;
    iy = OB(w_found);
    a = ((u8)(iy->right - iy->left) >> 1) + iy->left - 2;
    if (a == ix->left) {
        ix->f3 &= ~4;
        return 0;
    }
    return a < ix->left ? 1 : 2;
}

/* --- the trap door */

static void door_set(u16 from)
{
    u8 n;
    obj_t *o = OB(0x8E87);
    for (n = 0; n != 6; ++n, ++o)
        o->id = A(from + n);
}

static void door_close(void)
{
    if (v_world & 0x10)
        return;
    v_world &= ~2;
    sound(6);
    AW(0x9177) = 0xA809;
    door_set(0xEDC9);
}

/* What stands on the door flies away when it opens. 0: something holds it. */
static u8 door_load(void)
{
    obj_t *o;
    u8 n;
    for (o = OB(OBJ_FIRST); o->id != 0x32; ++o) {
        if (!o->id || o->id >= 0x21 || o->row == 5 || o->row < 2 || (o->f1 & 0x80))
            continue;
        if (o->right < 0x6C || o->left >= 0x74)
            continue;
        if (o->left < 0x72) {
            if (o->id >= 0x14) {
                for (o = OB(OBJ_FIRST); o->id != 0x32; ++o)
                    if (o->f2 & 1) {
                        o->f2 &= ~1;
                        o->f3 &= 0x3F;
                        if (o->id == 1)
                            V(0x72C7) = 5;
                    }
                v_world &= ~4;
                return 0;
            }
            if (o->id == 1)
                V(0x72C7) = 7;
        } else if (o->left == 0x72)
            o->f3 |= 0x40;
        else
            o->f3 |= 0x80;
        o->f2 |= 1;
    }
    for (o = OB(OBJ_FIRST); o->id != 0x32; ++o)
        if (o->f2 & 1) {
            n = o->f3;
            o->f3 = n & 0x3F;
            if (n & 0xC0) {
                o->f2 &= ~1;
                move_x(o, n & 0x40 ? 2 : 1);
            } else {
                n = rnd(4) + 4;
                move_y(o, -n);
            }
        }
    v_world |= 4;
    return 1;
}

static void door_open(void)
{
    if (!door_load() || (v_world & 0x10))
        return;
    v_world |= 2;
    sound(5);
    AW(0x9177) = 0xA7FA;
    door_set(0xEDC3);
}

/* --- Berk is hurt: a flash, and he is somewhere else */
static void hurt(void)
{
    obj_t *b = OB(BERK);
    u8 c, r;

    V(0x730A) = 4;
    flash(0x7F);
    c = b->left >> 5;
    do
        r = rnd(5) + 1;
    while (r == c);
    b->left = rnd(0x14) + 2 + (r << 5);
    b->right = b->left + 5;
    if (r != 3)
        r = rnd(3) + 1;
    ++r;
    b->row = r;
    b->top = r + 0x1D;
    b->bot = r + 0x23;
    b->x9 = 0;
    b->f3 |= 1;
    w_berk = b->f3 & 0x10 ? 0xBBBD : 0xBBBF;
}

/* --- Berk */

static void size_up(void)
{
    u8 w, h;
    iy = HELD;
    w = iy->right - iy->left;
    h = iy->bot - iy->top;
    V(0x72ED) = w;
    V(0x72EE) = h;
    iy->top = ix->top + 2 - (h >> 1);
    iy->bot = iy->top + h;
}

static u8 push_left(void)
{
    obj_t *me;
    u8 ok = 0;
    if (!(OB(w_found)->f1 & 8))
        return 0;
    me = ix;
    ix = OB(w_found);
    if (ix->left >= 0x49)
        if (left_wall(0) == NONE || push_left()) {
            ix->x9 = 0x82;
            ok = 1;
        }
    ix = me;
    return ok;
}

static u8 push_right(void)
{
    obj_t *me;
    u8 r, ok = 0;
    if (!(OB(w_found)->f1 & 8))
        return 0;
    me = ix;
    ix = OB(w_found);
    if (ix->right < 0xB4) {
        r = right_wall(0);
        if (r == 0x41) {
            ix->row = 3;
            ix->f2 |= 0x10;
            v_world |= 0x40;
            ix->x9 = 0x81;
        } else if (r == NONE || push_right()) {
            ix->x9 = 0x81;
            ok = 1;
        }
    }
    ix = me;
    return ok;
}

/* an eyeball, from a plant */
static void eyeball_make(u8 up)
{
    iy = OB(0x8F4B);
    while (iy->id)
        ++iy;
    iy->id = 0x0E;
    iy->top = ix->top - up;
    iy->bot = iy->top + 2;
    iy->left = ix->left;
    iy->right = iy->left + 2;
    iy->row = ix->row;
    iy->pic = 0xA11B;
}

static void berk_stand(void)
{
    ix->f3 &= ~8;
    if (ix->f3 & 2) {
        if (ix->f3 & 4)
            ix->f3 &= ~4;
        else {
            if (ix->x9 & 8)
                go(0xB9CD);
            else
                next();
            return;
        }
    }
    go(0xB9AD);
}

static void turn_left(void)
{
    if (ix->x9 & 2) {
        next();
        return;
    }
    ix->f3 |= 4;
    go(0xBA83);
}

static void turn_right(void)
{
    if (ix->x9 & 1) {
        next();
        return;
    }
    ix->f3 |= 4;
    go(0xBA77);
}

/* 1: Berk is in front of the thing; if not, he goes there */
static u8 face(void)
{
    u8 r = in_front();
    if (!r)
        return 1;
    if (r == 1)
        turn_left();
    else
        turn_right();
    return 0;
}

static void door_way(u16 from, u8 view)
{
    u8 n, *d = P(BERK) + 4, *s = P(from);
    w_view = ((u16)(u8)(view + 0x1F) << 8) | view;
    for (n = 5; n; --n)
        *d++ = *s++;
    if (CARRY)
        size_up();
    berk_stand();
}

static void push_found(obj_t *o)
{
    ix->link = (u16)((u8 *)o - P(0x8000)) | 0x8000;
    ix->f3 |= 8;
}

static void berk_up(void)
{
    obj_t *me, *o;
    u8 r, b;

    if (!(ix->f3 & 2)) {
        go(0xB9C5);
        return;
    }
    --ix->top;
    r = behind_big();
    ++ix->top;
    if (r != NONE && r >= 0x64) {
        b = in_front();
        if (b) {
            if (b == 1)
                turn_left();
            else
                turn_right();
            return;
        }
        if (iy->id == 0x66) {
            door_way(0xB63D, 0xA0);
            return;
        }
        r = NONE;
    }
    if (r == NONE) {
        if (ix->x9 & 8)
            next();
        else
            go(0xBA8F);
        return;
    }
    if (r == 0x41) {
        if (face())
            go(0xBB4F);
        return;
    }
    if (r < 0x32 && r >= 0x1E) {
        hurt();
        hl = cur = w_berk;
        return;
    }
    iy = OB(w_found);
    if (CARRY) {
        if (!(iy->f2 & 4) || (iy->id == 0x15 && HELD->id != 4)) {
            go(0xB9CD);
            return;
        }
        if (!face())
            return;
        b = iy->top - 1;
        V(0x72E9) = b;
        go(b < ix->top ? 0xBA4D : 0xBA5B);
        return;
    }
    if (iy->id == 0x0F || (iy->f1 & 0x10)) {
        /* take it */
        if (!face())
            return;
        b = ix->bot - 1;
        iy = OB(w_found);
        if (iy->id == 0x0F) {
            if (iy->x9 != 7) {
                go(0xB9CD);
                return;
            }
            iy->x9 = 0x0B;
            iy->pic = 0xA0B5;
            me = ix;
            ix = iy;
            eyeball_make(6);
            ix = me;
        }
        w_held = (u16)((u8 *)iy - P(0x8000)) | 0x8000;
        if (iy->f1 & 0x40) {
            iy->f1 &= ~0x40;
            v_world &= ~8;
        }
        if (iy->bot < ix->top)
            go(0xB9F9);
        else if (iy->bot == b)
            go(0xB9EB);
        else
            go(0xBA07);
        return;
    }
    if (iy->f1 & 8) {
        /* push it back */
        if (!face())
            return;
        o = OB(w_found);
        b = 0;
        if (o->row == 1) {
            AW(0x8D89) = w_found;
            o->f1 |= 0x40;
            v_world |= 8;
            b = 1;
        } else if (o->row) {
            me = ix;
            ix = o;
            r = behind();
            if (r == NONE || r == 0x3D)
                b = 1;
            else if (r == 0x68 && !(v_world & 8) && o->left >= 0x98 && o->right <= 0x9D)
                b = 1;
            ix = me;
        }
        if (b) {
            push_found(o);
            ix->f3 &= ~4;
            go(0xBABB);
            return;
        }
    }
    go(0xB9CD);
}

static void berk_down(void)
{
    obj_t *me, *o;
    u8 r, b;

    if (ix->f3 & 2) {
        go(0xB9A5);
        return;
    }
    r = floor_front();
    if (r != NONE && r >= 0x64) {
        b = in_front();
        if (b) {
            if (b == 1)
                turn_left();
            else
                turn_right();
            return;
        }
        if (iy->id == 0x65) {
            door_way(0xB79C, 0xE0);
            return;
        }
        r = NONE;
    } else if (r == 0x41) {
        if (face())
            go(0xBB5D);
        return;
    } else if (r != NONE) {
        if (r >= 0x32) {
            berk_stand();
            return;
        }
        if (r >= 0x1E) {
            hurt();
            hl = cur = w_berk;
            return;
        }
        if (CARRY) {
            berk_stand();
            return;
        }
        o = OB(w_found);
        if (o->f1 & 0x10) {
            if (ix->bot != 0x1B && ix->bot < 0x23) {
                next();
                return;
            }
            if (!face())
                return;
            w_held = w_found;
            go(0xBA1F);
            return;
        }
        if (!(o->f1 & 8)) {
            berk_stand();
            return;
        }
        if (!face())
            return;
        o = OB(w_found);
        b = 0;
        if (o->row < 4) {
            me = ix;
            ix = o;
            b = floor_front() == NONE;
            ix = me;
        }
        if (!b) {
            berk_stand();
            return;
        }
        push_found(o);
    }
    if (ix->x9 & 4)
        next();
    else
        go(0xBAA5);
}

static void berk_left(void)
{
    u8 r;
    ix->f3 &= ~2;
    if (!ix->row && ix->bot != 0x1B) {
        next();
        return;
    }
    r = left_wall(1);
    if (r != NONE) {
        if (r == 0x39) {
            if (CARRY)
                berk_stand();
            else
                go(v_world & 2 ? 0xBB41 : 0xBB33);
            return;
        }
        if (r == 0x40) {
            if (ix->x9 & 2) {
                door_close();
                next();
            } else
                berk_stand();
            return;
        }
        if (r >= 0x32) {
            berk_stand();
            return;
        }
        if (!CARRY && !(OB(w_found)->f1 & 0x10)) {
            if (!(ix->f3 & 8) && (ix->x9 & 2)) {
                next();
                return;
            }
            if (!push_left()) {
                berk_stand();
                return;
            }
            ix->f3 |= 8;
            go(0xBB01);
            return;
        }
    }
    if (ix->x9 & 2)
        next();
    else
        go(0xBA83);
}

static void berk_right(void)
{
    u8 r;
    ix->f3 &= ~2;
    if (!ix->row && ix->bot != 0x1B) {
        next();
        return;
    }
    r = right_wall(1);
    if (r != NONE) {
        if (r == 0x41) {
            go(0xBB7B);
            return;
        }
        if (r == 0x38 || r == 0x3B) {
            if (CARRY || (r == 0x38 ? V(0x72CE) : V(0x72BA) & 8))
                berk_stand();
            else
                go(r == 0x38 ? 0xBB11 : 0xBB21);
            return;
        }
        if (r >= 0x32) {
            berk_stand();
            return;
        }
        if (!CARRY && !(OB(w_found)->f1 & 0x10)) {
            if (!(ix->f3 & 8) && (ix->x9 & 1)) {
                next();
                return;
            }
            if (!push_right()) {
                berk_stand();
                return;
            }
            ix->f3 |= 8;
            go(0xBAF1);
            return;
        }
    }
    if (ix->x9 & 1)
        next();
    else
        go(0xBA77);
}

static void berk_drop(void)
{
    obj_t *me;
    u8 r, b = ix->bot;

    if (!CARRY || (b != 0x1B && b < 0x23)) {
        berk_stand();
        return;
    }
    me = ix;
    ix = HELD;
    if (me->f3 & 2) {
        r = inside();
        ix = me;
        if (r != NONE) {
            if (r != 0x3D || (v_world & 8)) {
                go(0xB9A5);
                return;
            }
            v_world |= 8;
            iy = HELD;
            iy->f1 |= 0x40;
            AW(0x8D89) = w_held;
            if (iy->id == 1)
                V(0x72C7) = 8;
        }
        go(0xBA3F);
        return;
    }
    r = floor_here();
    ix = me;
    if (b == 0x1B) {
        if (r == 0x35)
            berk_stand();
        else
            go(0xBA67);
        return;
    }
    if (r != NONE && r < 0x32)
        berk_stand();
    else
        go(0xBA31);
}

static void berk_tip(void)
{
    obj_t *me;
    u8 r;

    if (CARRY) {
        if (ix->f3 & 2) {
            go(0xB9A5);
            return;
        }
        me = ix;
        ix = HELD;
        r = 0;
        if (ix->f2 & 0x42)
            r = floor_here();
        ix = me;
        if (r == NONE) {
            go(0xBBA1);
            return;
        }
    }
    berk_stand();
}

static void berk(void)
{
    u8 k;
    ix = OB(BERK);
    V(0x7305) = ix->row;
    V(0x7303) = ix->left;
    V(0x7304) = ix->right;
    hl = cur = w_berk;
    if (ix->f3 & 1)
        next();
    else if (CARRY && (HELD->f2 & 8))
        go(0xBA31);
    else {
        k = KEY_MASK;
        if (k & 1)
            berk_right();
        else if (k & 2)
            berk_left();
        else if (k & 4)
            berk_down();
        else if (k & 8)
            berk_up();
        else if (k & 0x10)
            berk_drop();
        else if (k & 0x20)
            berk_tip();
        else
            berk_stand();
    }
    w_berk = cur;
}

/* --- the weight over the bench */

static void weight_go(void)
{
    A(0xB01D) = ix->bot;
    V(0x72BA) = 0;
    V(0x72BB) = 1;
    AW(0x91AF) = 0xA827;
}

/* what lies under it */
static obj_t *under(void)
{
    obj_t *o;
    for (o = OB(OBJ_FIRST); o->id != 0x32; ++o) {
        if (o->id > 0x32 || !o->id)
            continue;
        if (o->row != 3 || o->left < 0xAB || o->right > 0xB1 || (o->f1 & 0x20))
            continue;
        return o;
    }
    return 0;
}

static void trap_reset(void)
{
    v_helper = 0;
    v_world &= ~0x80;
    cur = VW(0x72D1) = 0xC2E8;
    copy10(0x90A9, 0xC62B);
}

static void weight_pass(void)
{
    u8 n, a;

    ix = OB(0x908D);
    if (V(0x72BA) & 2) {
        V(0x72BA) &= ~2;
        AW(0x9097) = 0x9E61;
        return;
    }
    n = V(0x72BB);
    if (!n) {
        if (ix->bot >= 0x1E || V(0x7303) < 0xA0 || V(0x7303) >= 0xE0)
            return;
        iy = under();
        if (iy && (u8)(iy->top - 2) >= ix->bot)
            weight_go();
        return;
    }
    ++V(0x72BB);
    for (; n; --n) {
        DOWN(ix);
        if (ix->bot == 0x25) {
            sound(0x8E);
            V(0x72BB) = 0;
            AW(0x91AF) = 0xA827;
            if (!(V(0x72BA) & 4))
                return;
            V(0x72BA) = (V(0x72BA) & ~4) | 2;
            if (A(0xAFDB) == 0x20) {
                trap_reset();
                AW(0x9097) = 0x9E40;
            } else
                AW(0x9097) = 0x9E48;
            while ((iy = under()) != 0) {
                if (iy->id == 0x1F) {
                    hurt();
                    return;
                }
                iy->id = 0;
            }
            return;
        }
        if (V(0x72BA) & 4) {
            iy = OB(AW(0xAFD9));
            if (ix->bot >= (u8)(((u8)(iy->bot - iy->top) >> 1) + iy->top))
                iy->id = 0;
            continue;
        }
        iy = under();
        if (!iy || (u8)(ix->bot + 1) != iy->top)
            continue;
        AW(0xAFD9) = (u16)((u8 *)iy - P(0x8000)) | 0x8000;
        a = iy->top;
        if (a == iy->bot)
            iy->id = 0;
        else {
            a = iy->id;
            A(0xAFDB) = a;
            if (a == 0x16 || a == 0x18 || a == 0x17) {
                if (a == 0x17 && A(0xB01D) <= 0x1C) {
                    if (A(0xB01D) == 0x1C) {
                        AW(0x9089) = 0x9F06;
                        v_last |= 0x20;
                    } else {
                        move_y(ix, 3);
                        iy->top += 3;
                        iy->id = 0x18;
                        AW(0x9089) = 0x9F55;
                        v_last |= 0x10;
                    }
                    v_last |= 1;
                    v_order = 0;
                }
                sound(0x8E);
                V(0x72BB) = 0;
                return;
            }
        }
        if (a == 0x1F) {
            hurt();
            A(0xAFDB) = 0;
            V(0x72BA) &= ~4;
        } else
            V(0x72BA) |= 4;
    }
}

/* --- what flies and falls */

static u8 fly(void)
{
    u8 w;
    if (floor_here() == 0x21) {
        V(0x72B5) |= 2;
        return 0;
    }
    UP(ix);
    if (ix->bot >= 0x0C) {
        v_world |= 4;
        return 1;
    }
    ix->row = 3;
    w = ix->right - ix->left;
    ix->left = 0x6D;
    ix->right = 0x6D + w;
    return 0;
}

static void thrown_pass(void)
{
    if (!(v_world & 4))
        return;
    v_world &= ~4;
    for (ix = OB(FIX_FIRST); ix->id != 0xFF; ++ix)
        if ((ix->f2 & 1) && (!fly() || !fly() || !fly())) {
            ix->f2 &= ~1;
            ix->f1 |= 0x80;
            v_world |= 1;
        }
}

static void slide_pass(void)
{
    if (!(v_world & 0x40))
        return;
    v_world &= ~0x40;
    for (ix = OB(FIX_FIRST); ix->id != 0xFF; ++ix)
        if (ix->f2 & 0x10) {
            if (ix->left < 0x6D) {
                RIGHT(ix);
                v_world |= 0x40;
            } else {
                ix->f2 = (ix->f2 & ~0x10) | 0x20;
                v_world |= 1;
            }
            return;
        }
}

static void egg_in_pan(void)
{
    OB(0x9055)->f2 |= 0x80;
    V(0x72B5) = (V(0x72B5) & ~0x30) | 0x80;
    if (++V(0x72BF) == 4)
        V(0x72B5) |= 0x40;
    AW(0x905F) = 0x9E07;
}

static void slimy_in_pot(void)
{
    V(0x72B6) = (V(0x72B6) & ~0x34) | 0x80;
    if (++V(0x72BE) == 4)
        V(0x72B6) |= 0x40;
    AW(0x906D) = 0x9F9D;
}

/* It lands in the thing below: 0, it does not; 1, it is gone; 2, it is in it. */
static u8 land_in(void)
{
    u8 h, t;
    iy = OB(w_found);
    if (!(iy->f2 & 2) || ix->left < iy->left || iy->right < ix->right)
        return 0;
    if (iy->id == 4) {
        if (ix->id != 6)
            return 0;
        egg_in_pan();
        ix->id = 0;
        return 1;
    }
    h = ix->bot - ix->top;
    if (h && (u8)(iy->bot - iy->top) < h)
        return 0;
    t = iy->id;
    if (t == 0x0F) {
        if (ix->id != 0x0D)
            return 0;
        ix->id = 0;
        iy->f2 &= ~2;
        ++iy->x9;
        LINK_LO(iy) = 0x32;
        V(0x72B9) |= 0x0A;
        return 1;
    }
    if (t == 0x14 && ix->id == 9)
        slimy_in_pot();
    else {
        if (t != 5 && ix->id == 9)
            return 0;
        if (t == 8 && ix->id == 0x0B) {
            V(0x72B8) |= 0x80;
            if (++V(0x72BD) == 3)
                V(0x72B8) |= 0x40;
        } else {
            if (t == 8)
                t = ix->id;
            if (t == 0x16) {
                if (ix->id != 0x0E)
                    return 0;
                V(0x72B9) |= 0x90;
                if (++V(0x72C2) >= 3)
                    V(0x72B9) |= 0x40;
            } else if (ix->id == 1)
                V(0x72C7) = 3;
        }
    }
    return 2;
}

/* one step down; 1: it has landed */
static u8 fall(void)
{
    u8 r = floor_any(), a, h;
    if (r != NONE) {
        if (r == 0x41 && ix->right < 0x73) {
            if (ix->left == 0x6B) {
                UP(ix);
                RIGHT(ix);
            }
            ix->f2 |= 0x20;
            v_world |= 1;
            if (ix->id == 1)
                V(0x72C7) = 6;
            return 1;
        }
        r = land_in();
        if (r) {
            if (r == 2) {
                ix->f1 |= 0x20;
                ix->link = (u16)((u8 *)iy - P(0x8000)) | 0x8000;
                ix->id |= 0x80;
            }
            ix->f1 &= ~0x80;
            sound(0x84);
            return 1;
        }
    }
    a = ix->row + 0x22;
    if (a >= ix->bot) {
        DOWN(ix);
        v_world |= 1;
        return 0;
    }
    h = ix->bot - ix->top;
    ix->bot = a;
    ix->top = a - h;
    ix->f1 &= ~0x80;
    if (ix->id == 6) {
        V(0x72B5) |= 8;
        AW(0x8FE1) = 0x9DC0;
    } else if (ix->id == 1)
        V(0x72C7) = 2;
    else if (ix->id == 9)
        V(0x72B6) |= 4;
    sound(0x87);
    return 1;
}

static void fall_pass(void)
{
    if (!(v_world & 1))
        return;
    v_world &= ~1;
    for (ix = OB(OBJ_FIRST); ix->id != 0x32; ++ix) {
        if (ix->f2 & 0x20) {
            if (ix->top >= 0x28) {
                ix->id = 0;
                ix->f1 &= ~0x80;
                ix->f2 &= ~0x20;
            } else {
                move_y(ix, 2);
                v_world |= 1;
            }
        } else if (ix->f1 & 0x80) {
            if (!fall())
                fall();
        }
    }
}

/* --- the ghost, for learners never */

static void ghost_turn(void)
{
    u8 c, a;
    A(0xBBDF) = rnd(10) + 5;
    c = (rnd(2) + 1) << 2;
    a = rnd(4) + 1;
    if (a >= 3)
        c |= ix->left < V(0x7303) ? 1 : 2;
    ix->x9 = c;
}

/* not 0: Berk is not there */
static u8 ghost_away(void)
{
    u8 a = V(0x7304) - 1;
    if (a < ix->left)
        return a;
    a = V(0x7303);
    if (a >= ix->right)
        return a;
    a = ix->bot;
    iy = OB(BERK);
    if (a < iy->top)
        return a;
    a = ix->top + 2;
    if (a >= iy->bot)
        return a;
    return V(0x7305) ? 0 : 1;
}

static void ghost_move(void)
{
    u8 a;
    if (!ghost_away()) {
        iy = OB(BERK);
        iy->f3 |= 1;
        if ((iy->f3 & 0x10) && (HELD->f2 & 0x80)) {
            HELD->id = 0;
            w_berk = 0xBA35;
            go(0xBC0E);
        } else
            go(0xBBFC);
        return;
    }
    if (rnd(10) >= 3) {
        if (A(0xBBDF))
            --A(0xBBDF);
        else
            ghost_turn();
        a = ix->x9;
        if (a & 1) {
            if (ix->right >= 0xFC)
                ghost_turn();
            else
                RIGHT(ix);
        }
        if (a & 2) {
            if (ix->left < 0x22)
                ghost_turn();
            else
                LEFT(ix);
        }
        if (a & 4) {
            if (ix->bot >= 0x24)
                ghost_turn();
            else
                DOWN(ix);
        }
        if (a & 8) {
            if (ix->top < 0x14)
                ghost_turn();
            else
                UP(ix);
        }
    }
    next();
}

static void ghost_pass(void)
{
    if (v_learner)
        return;
    ix = OB(0x9001);
    if (ix->id == 0x22) {
        hl = cur = VW(0x72D9);
        next();
        VW(0x72D9) = cur;
    } else if ((v_world & 2) && !rnd(0x3C)) {
        sound(0x88);
        v_world |= 0x10;
        VW(0x72D9) = 0xBBE0;
        ix->id = 0x22;
    }
}

/* --- the creatures that come out of the trap door */

static void stove_pass(void)
{
    u8 e = V(0x72BF), a;
    ix = OB(0x9055);
    if (!ix->id || !e)
        return;
    a = V(0x72C4);
    if (ix->left == 0x84 && ix->top == 0x20) {
        if (a == 0xFF)
            return;
        V(0x72C4) = ++a;
        if (a == 0x32) {
            V(0x72B5) |= 0x30;
            ix->pic = 0x9DE3;
        } else if (a >= 0xC8) {
            ix->f2 |= 8;
            ix->pic = 0x9DD8;
        }
    } else {
        if (!a)
            return;
        V(0x72C4) = --a;
        if (a == 0xC8) {
            ix->f2 &= ~8;
            ix->pic = 0x9DE3;
        } else if (a == 0x32) {
            V(0x72B5) &= ~0x20;
            ix->pic = 0x9E07;
        }
    }
}

static void away(u16 script)
{
    ix->id |= 0x80;
    v_helper = 0;
    cur = script;
}

static void bird_gone(void)
{
    v_world &= ~0x80;
    away(0xBE6D);
}

static void bird_run(void)
{
    if (V(0x72AE) != 2 && (V(0x72B5) & 2))
        V(0x72B5) |= 4;
    if (V(0x72B5) & 8) {
        V(0x72B5) &= ~8;
        AW(0x8FE1) = 0x9DB3;
        OB(0x8FD7)->id |= 0x80;
    }
    ix = OB(0x8FE5);
    hl = cur;
    if (!(v_world & 0x80)) {
        if (ix->id & 0x80) {
            if (v_world & 2) {
                ix->id &= 0x7F;
                next();
            }
            return;
        }
        if (!(v_world & 2)) {
            bird_gone();
            return;
        }
    }
    if (!(V(0x72B5) & 2)) {
        next();
        return;
    }
    V(0x72B5) &= ~2;
    if (V(0x72B5) & 4) {
        go(0xBEC1);
        return;
    }
    A(0xBE9B) = rnd(0x18) + 0x16;
    go(0xBE91);
}

static void bird_pass(void)
{
    stove_pass();
    if (v_helper != 2)
        return;
    cur = VW(0x72D5);
    bird_run();
    VW(0x72D5) = cur;
}

static void slimy_look(obj_t *o)
{
    if (o->left < 0xE0) {
        o->id &= 0x7F;
        V(0x72B6) |= 4;
    } else if (!rnd(10))
        o->id |= 0x80;
}

/* the slimies that walk about in the cellar: only their eyes show */
static void slimies_pass(void)
{
    obj_t *o = OB(0x8F13);
    u8 n, a, l;
    for (n = 4; n; --n, ++o) {
        if ((o->f1 & 0xE0) || o->bot < 0x22)
            continue;
        if (!(o->id & 0x80))
            slimy_look(o);
        a = rnd(0x15);
        l = o->left;
        if (!a)
            o->id &= 0x7F;
        else if (a < 6) {
            if (l >= 0xE4)
                LEFT(o);
            else if (l < 0xE0) {
                if (l < 0x43)
                    RIGHT(o);
                else
                    LEFT(o);
            }
        } else if (a < 0x0B) {
            if (l >= 0xE0) {
                if (l < 0xFB)
                    RIGHT(o);
            } else if (l >= 0xBB)
                LEFT(o);
            else
                RIGHT(o);
        } else if (a < 0x10) {
            if (o->row != 1) {
                UP(o);
                --o->row;
            }
        } else if (o->row != 5) {
            DOWN(o);
            ++o->row;
        }
    }
}

static void fire_pass(void)
{
    slimies_pass();
    if (V(0x72C3) && !--A(0xC2E5)) {
        A(0xC2E5) = 4;
        if (--V(0x72C3) < 0x0A) {
            AW(0x906D) = 0x9F9D;
            V(0x72B6) &= ~0x20;
        }
    }
    if (v_helper != 3)
        return;
    hl = cur = VW(0x72D1);
    ix = OB(0x90A9);
    if (v_world & 0x80)
        next();
    else if (ix->id) {
        if (v_world & 2)
            next();
        else
            trap_reset();
    } else if (v_world & 2) {
        ix->id = 0x20;
        next();
    }
    VW(0x72D1) = cur;
}

static void plants_pass(void)
{
    u8 n, a, t;
    if (!(V(0x72B9) & 8))
        return;
    V(0x72B9) &= ~8;
    ix = OB(0x8F75);
    for (n = 3; n; --n, ++ix) {
        a = ix->x9;
        if (!a || a >= 0x0B)
            continue;
        if (LINK_LO(ix))
            --LINK_LO(ix);
        else {
            if (a >= 0x0A) {
                eyeball_make(0x0C);
                iy->f1 |= 0x80;
                ++iy->row;
                v_world |= 1;
                a = 0x0A;
            }
            ix->x9 = ++a;
            ix->pic = AW(0xCEC9 + (a << 1));
            if (a == 7)
                t = 5;
            else {
                t = a << 3;
                t += rnd(t);
            }
            LINK_LO(ix) = t;
            sound(0x0F);
        }
        V(0x72B9) |= 8;
    }
}

static void crusher_pass(void)
{
    plants_pass();
    if (v_helper != 4)
        return;
    hl = cur = VW(0x72D7);
    ix = OB(0x8FF3);
    if (v_world & 0x80)
        next();
    else if (ix->id & 0x80) {
        if (v_world & 2) {
            ix->id &= 0x7F;
            next();
        }
    } else if (v_world & 2)
        next();
    else
        away(0xCA23);
    VW(0x72D7) = cur;
}

/* --- the worms, and Drutt, who eats them */

static void worm_new(void)
{
    u16 p;
    u8 a;
    if ((v_world & 2) || rnd(10))
        return;
    ix->f3 |= 0x20;
    p = 0xD506 + rnd(3) * 6;
    a = A(p);
    if (a)
        a = rnd(a);
    a += A(p + 1);
    ix->left = ix->right = a;
    ix->top = ix->bot = A(p + 2);
    ix->row = A(p + 3);
    go(AW(p + 4));
}

static void worm(void)
{
    u8 a = ix->id;
    hl = cur;
    if (a & 0x80)
        return;
    if (!a) {
        if (!(ix->f3 & 0x20))
            worm_new();
        else if (v_world & 2) {
            ix->id = 0x0A;
            ix->f3 &= ~0x20;
        }
        return;
    }
    if (a != 0x0B) {
        if (v_world & 2)
            next();
        else
            ix->id = 0;
        return;
    }
    if (ix->f1 & 0x40)
        go(0xD3C8);
    else if (ix->f1 & 0xA0) {
        V(0x72BC) = 0;
        go(0xD416);
    } else if (ix->bot < 0x23)
        go(0xD3C8);
    else {
        a = V(0x72BC);
        if (a & 0x80)
            next();
        else if (a) {
            --V(0x72BC);
            next();
        } else {
            V(0x72BC) = rnd(6) + 0x84;
            go(0xD3CE);
        }
    }
}

static void drutt_pass(void)
{
    u8 n, *s;
    ix = OB(0x8F9F);
    s = &V(0x72DF);
    for (n = 3; n; --n, ++ix, s += 3) {
        cur = s[0] | (u16)s[1] << 8;
        V(0x72BC) = s[2];
        worm();
        s[0] = cur;
        s[1] = cur >> 8;
        s[2] = V(0x72BC);
    }
    ix = OB(0x8FC9);
    hl = cur = VW(0x72D3);
    if (ix->id == 0x0C) {
        if (!(ix->f1 & 0x80) && !(ix->f2 & 1))
            next();
        else
            go(0xCF44);
    } else if (ix->x9 & 1) {
        if (v_world & 2) {
            copy10(0x8FC9, 0xD036);
            go(0xCF88);
        }
    } else if (!(v_world & 2) && !rnd(0x3C))
        ix->x9 |= 1;
    VW(0x72D3) = cur;
}

/* --- the operations of the scripts. Each ends with next() or go(). */

static u8 carry_place(void)
{
    u8 w = V(0x72ED);
    iy = HELD;
    iy->left = V(0x7303) + (w >> 1 ? 1 : 2);
    iy->right = iy->left + w;
    return ix->row;
}

static void carry_side(u8 left)
{
    iy = HELD;
    iy->left = left;
    iy->right = left + V(0x72ED);
    iy->row = ix->row;
}

/* the things that Berk pushes go with him */
static void push_all(u8 way)
{
    obj_t *o;
    A(0xEFB0) = way;
    for (o = OB(OBJ_FIRST); o->id != 0x32; ++o)
        if (o->x9 == way) {
            o->x9 = 0;
            move_x(o, way == 0x82 ? 0xFF : 1);
            sound(0x10);
        }
}

static void op_side(u8 way)
{
    u8 d = way == 0x82 ? 0xFF : 1;
    move_x(ix, d);
    if (CARRY)
        move_x(HELD, d);
    else if (ix->f3 & 8)
        push_all(way);
    next();
}

/* What Berk pushed. When there is nothing any more, an object that nobody
 * sees moves. */
#define NOBODY 0xFCF0
static obj_t *pushed(void)
{
    u16 l = OB(BERK)->link;
    if (!l)
        l = NOBODY;
    return OB(l);
}

static void push_end(void)
{
    OB(BERK)->link = 0;
    sound(0x10);
    next();
}

static void op_back(void)
{
    u8 a;
    if (ix->bot == 0x1B) {
        go(0xB9CD);
        return;
    }
    a = ix->row;
    if (a)
        --ix->row;
    UP(ix);
    if (CARRY || (ix->f3 & 8)) {
        iy = CARRY ? HELD : pushed();
        if (a)
            --iy->row;
        UP(iy);
        if (!CARRY) {
            ix->f3 &= ~8;
            push_end();
            return;
        }
    }
    next();
}

static void op_front(void)
{
    u8 a;
    if (ix->row == 4) {
        go(0xB9AD);
        return;
    }
    a = ix->bot;
    if (a >= 0x23)
        ++ix->row;
    DOWN(ix);
    if (CARRY) {
        iy = HELD;
        if (a >= 0x23)
            ++iy->row;
        DOWN(iy);
    } else if (ix->f3 & 8) {
        ix->f3 &= ~8;
        iy = pushed();
        DOWN(iy);
        ++iy->row;
        push_end();
        return;
    }
    next();
}

static void op_lift(void)
{
    ix->f3 |= 0x10;
    iy = HELD;
    if (iy->id == 1)
        V(0x72C7) = 0;
    if (iy->id == 9)
        V(0x72B6) |= 2;
    iy->id &= 0x7F;
    iy->f1 |= 0x20;
    size_up();
    next();
}

static void op_put(void)
{
    u8 a = V(0x72E9);
    ix->f3 &= ~0x10;
    if (!a)
        a = ix->bot - 1;
    iy = HELD;
    iy->f1 &= ~0x20;
    iy->bot = a;
    iy->top = a - V(0x72EE);
    V(0x72E9) = 0;
    next();
}

static void op_let_go(void)
{
    ix->f3 &= ~0x10;
    iy = HELD;
    iy->f1 &= ~0x20;
    if (iy->id) {
        iy->f1 |= 0x80;
        v_world |= 1;
    }
    next();
}

static void op_dive(void)
{
    ix->f2 |= 0x20;
    if (CARRY)
        op_let_go();
    else {
        v_world |= 1;
        next();
    }
}

/* the lever of the weight */
static void op_lever(void)
{
    if (V(0x72BB)) {
        next();
        return;
    }
    sound(0x0C);
    iy = OB(0x908D);
    UP(iy);
    if (iy->bot == 0x16) {
        weight_go();
        V(0x72BA) = 0;
    } else
        V(0x72BA) ^= 1;
    AW(0x91AF) = V(0x72BA) & 1 ? 0xA818 : 0xA827;
    next();
}

/* what Berk holds gets another picture: way 0 half tipped, 1 empty, 2 upright */
static u8 tip_pic(u8 way)
{
    u16 to, p5, p8, p10, p3;
    u8 id = HELD->id;
    if (way == 0) {
        p5 = p8 = 0x9D7E; p10 = 0xA14E; p3 = 0x9D2D;
    } else if (way == 1) {
        p5 = 0x9D8D; p8 = 0x9DA2; p10 = 0xA15B; p3 = 0x9D4B;
    } else {
        p5 = 0x9D69; p8 = 0x9DA2; p10 = 0xA13F; p3 = 0x9D0F;
    }
    to = 0;
    if (id == 5) { to = 0x9043; p3 = p5; }
    else if (id == 0x10) { to = 0x9027; p3 = p10; }
    else if (id == 3) to = 0x9051;
    else if (id == 8 || way == 2) { to = 0x9035; p3 = p8; }
    if (!to)
        return 0;
    AW(to) = p3;
    return 1;
}

static void op_pour(void)
{
    obj_t *me, *o;
    u8 w, h, a;
    if (!tip_pic(1)) {
        next();
        return;
    }
    me = HELD;
    me->f2 = 0x40;
    if (V(0x72EC)) {
        --V(0x72EC);
        go(0xBBA9);
        return;
    }
    V(0x72E8) = me->row;
    for (o = OB(OBJ_FIRST); o->id != 0x32; ++o)
        if ((o->id & 0x80) && o->link == w_held)
            break;
    if (o->id == 0x32) {
        next();
        return;
    }
    o->id &= 0x7F;
    o->f1 = (o->f1 & ~0x20) | 0x80;
    w = o->right - o->left;
    h = o->bot - o->top;
    o->left = me->left;
    o->right = o->left + w;
    o->top = me->top;
    o->bot = o->top + h;
    a = me->row;
    if (a == 1)
        ++a;
    o->row = a;
    V(0x72EC) = rnd(2) + 1;
    v_world |= 1;
    if (o->id == 0x0B && me->id == 8) {
        --V(0x72BD);
        V(0x72B8) &= ~0x40;
    }
    go(0xBBA9);
}

/* the bird */
static void op_bird_down(void)
{
    u8 a = ix->top - 1;
    if (a == 0x15) {
        go(V(0x72B5) & 4 ? 0xBEB9 : 0xBE81);
        return;
    }
    if (a == 0x1B)
        v_world &= ~0x10;
    UP(ix);
    next();
}

static void op_bird_out(void)
{
    u8 a;
    if (!(v_world & 2)) {
        go(0xBE79);
        return;
    }
    a = ix->top + 1;
    if (a == 0x27) {
        v_world &= ~0x10;
        V(0x72F2) = 0x28;
        V(0x72B5) &= ~4;
        bird_gone();
        return;
    }
    if (a == 0x1B)
        v_world |= 0x10;
    DOWN(ix);
    next();
}

static void op_bird_left(void)
{
    u8 a = ix->left;
    if ((V(0x72B5) & 4) && a == 0x6E)
        go(0xBEB9);
    else if (a < 0x63)
        go(0xBE89);
    else {
        LEFT(ix);
        next();
    }
}

static void op_bird_lay(void)
{
    obj_t *o = OB(0x8FD7);
    o->id = 6;
    o->row = ix->row;
    o->left = ix->left + 1;
    o->right = ix->left + 2;
    o->top = ix->bot + 1;
    o->bot = ix->bot + 2;
    o->f1 |= 0x80;
    v_world |= 1;
    if (++V(0x72C0) == 4)
        V(0x72B5) |= 4;
    next();
}

/* the fire creature */
static u8 fire_think(u8 n)
{
    A(0xC2E4) = rnd(n) + 2;
    ix->f3 |= 1;
    return rnd(2);
}

static void fire_hit(void) { hurt(); next(); }
static void fire_step(void) { sound(0x12); next(); }

static void fire_turn_x(void) { go(fire_think(0x10) ? 0xC326 : 0xC31C); }

static void fire_turn_y(u8 what)
{
    if (what == 0x1F)
        fire_hit();
    else
        go(fire_think(6) ? 0xC33A : 0xC330);
}

static void fire_down_step(void)
{
    DOWN(ix);
    ++ix->row;
    fire_step();
}

static void fire_down(void)
{
    u8 r;
    if (ix->row == 4)
        fire_turn_x();
    else if (!(ix->x9 & 4))
        go(0xC330);
    else if ((r = floor_front()) == NONE)
        fire_down_step();
    else if (r == 0x1F)
        fire_hit();
    else
        fire_turn_x();
}

static void fire_up(void)
{
    u8 r;
    if (ix->row == 2)
        fire_turn_x();
    else if (!(ix->x9 & 8))
        go(0xC33A);
    else if ((r = behind_big()) == NONE) {
        UP(ix);
        --ix->row;
        fire_step();
    } else if (r == 0x1F)
        fire_hit();
    else
        fire_turn_x();
}

static void fire_right(void)
{
    u8 c, b, r;
    if (V(0x7305) == ix->row && ix->row) {
        c = ix->right + 3;
        b = c + 4;
        AW(0xC2E6) = (u16)b << 8 | c;
        if (V(0x7303) < b && V(0x7303) >= c) {
            go(0xC35E);
            return;
        }
    }
    r = ix->right;
    if (r < 0xB6) {
        if (!(ix->x9 & 1)) {
            go(0xC31C);
            return;
        }
        r = right_wall(1);
        if (r == NONE) {
            RIGHT(ix);
            fire_step();
            return;
        }
    }
    fire_turn_y(r);
}

static void fire_left(void)
{
    u8 c, b, r;
    if (V(0x7305) == ix->row && ix->row) {
        c = ix->left - 3;
        b = c - 3;
        AW(0xC2E6) = (u16)b << 8 | c;
        if (V(0x7304) >= b && V(0x7304) < c) {
            go(0xC344);
            return;
        }
    }
    r = ix->left;
    if (r >= 0x49) {
        if (!(ix->x9 & 2)) {
            go(0xC326);
            return;
        }
        r = left_wall(1);
        if (r == NONE) {
            LEFT(ix);
            fire_step();
            return;
        }
    }
    fire_turn_y(r);
}

static void op_fire_walk(void)
{
    u8 a = A(0xC2E4), r = V(0x7305);
    if ((ix->f3 & 1) && a) {
        A(0xC2E4) = a - 1;
        a = ix->x9;
        if (a & 1) { fire_right(); return; }
        if (a & 2) { fire_left(); return; }
        if (a & 4) { fire_down(); return; }
        if (a & 8) { fire_up(); return; }
    }
    ix->f3 &= ~1;
    if (r == ix->row) {
        if (ix->right < V(0x7303))
            fire_right();
        else if (V(0x7304) < ix->left)
            fire_left();
        else
            fire_hit();
    } else if (r < ix->row)
        fire_up();
    else
        fire_down();
}

/* the flame, to the right or to the left */
static void op_flame(u8 left)
{
    /* What the original compares with when Berk is in another row is the
     * address of its own routine. */
    u8 c = left ? 0x82 : 0x68, b = 0xC5, a;
    if (V(0x7305) == ix->row) {
        c = A(0xC2E6);
        b = A(0xC2E7);
        if (left ? V(0x7304) >= b && V(0x7303) < c : V(0x7303) < b && V(0x7304) >= c) {
            fire_hit();
            return;
        }
    }
    iy = OB(0x9063);
    if (left) {
        a = iy->right;
        if (a < b || a >= c) {
            next();
            return;
        }
    } else {
        a = iy->left;
        if (ix->row != iy->row || a >= b || a < c) {
            next();
            return;
        }
    }
    if (V(0x72B6) & 0x80) {
        V(0x72B6) |= 0x30;
        AW(0x906D) = 0x9F75;
        a = V(0x72C3) + 0x32;
        if (a >= 0x32)
            V(0x72C3) = a;
    }
    next();
}

/* the crusher, which jumps into the vat */
static void crusher_hop(u8 a)
{
    u8 c;
    for (;;) {
        c = ix->x9;
        LINK_LO(ix) = c & 0x80 ? a - 1 : a + 1;
        move_x(ix, c);
        v_world &= ~0x10;
        if (ix->left != 0x6C)
            break;
        v_world |= 0x10;
        if (v_world & 2) {
            go(0xCA9B);
            return;
        }
        iy = OB(0x9071);
        if (ix->left != iy->left || iy->row != 3)
            break;
        a = iy->row;
    }
    next();
}

static void op_crusher_hop(void)
{
    u8 a = LINK_HI(ix);
    if (a & 0x10)
        LINK_HI(ix) = a & ~0x10;
    else if (a & 4) {
        next();
        return;
    }
    a = LINK_LO(ix);
    if (a == 0x0B || !a)
        ix->x9 = -ix->x9;
    crusher_hop(a);
}

static void op_crusher_start(void)
{
    u8 c;
    LINK_LO(ix) = 4;
    c = rnd(5) + 6;
    if (rnd(2))
        c = -c;
    ix->x9 = c;
    v_world &= ~0x10;
    next();
}

static void op_crusher_squash(void)
{
    u8 a;
    obj_t *vat;
    if (!V(0x72C2)) {
        LINK_HI(ix) &= ~4;
        next();
        return;
    }
    --V(0x72C2);
    vat = OB(0x9071);
    AW(0x907B) = 0xA166;
    LINK_HI(ix) |= 8;
    a = vat->right + 1;
    iy = OB(0x900F);
    if (a != iy->left || vat->row != iy->row) {
        V(0x72B9) |= 4;
        LINK_HI(ix) = (LINK_HI(ix) | 0x10) & ~4;
    } else {
        sound(0x91);
        iy->f2 = 0x80;
        V(0x72B9) &= ~4;
        ++V(0x72C1);
        ++iy->x9;
        AW(0x9019) = AW(0xCC4B + (iy->x9 << 1));
    }
    next();
}

static void op_crusher_land(void)
{
    sound(0x8E);
    if ((V(0x7305) == ix->row || (u8)(V(0x7305) + 1) == ix->row) && V(0x7304) >= ix->left &&
        ix->right >= V(0x7303))
        hurt();
    next();
}

/* the worms */
static void op_worm_turn(void)
{
    u8 r, a;
    do {
        r = rnd(4);
        a = 1 << r;
    } while (a == ix->x9);
    ix->x9 = a;
    V(0x72BC) = rnd(a & 3 ? 0x1E : 2) + 1;
    go(AW(0xD562 + (r << 1)));
}

static void op_worm_wait(void)
{
    u8 a = V(0x72BC), d;
    if (a == 0x80) {
        go(0xD3D6);
        return;
    }
    V(0x72BC) = a - 1;
    iy = OB(0x8FC9);
    if (iy->id && !(iy->f1 & 0x20)) {
        a = iy->left + 1;
        d = a - ix->left;
        if (a < ix->left ? (u8)-d < 0x0A : d < 0x0A) {
            V(0x72BC) = rnd(0x32) + 0x0A;
            go(a < ix->left ? 0xD406 : 0xD40E);
            return;
        }
    }
    next();
}

static void op_worm_x(u8 right)
{
    u8 r = side(right, 0);
    if (r == NONE || r < 0x32) {
        move_x(ix, right ? 1 : 0xFF);
        next();
        return;
    }
    ix->x9 |= right ? 1 : 2;
    go(0xD3D6);
}

/* Drutt */
static void op_drutt_look(void)
{
    u8 n, d = 0, e = 0xFF, a;
    iy = OB(0x8F9F);
    for (n = 3; n; --n, ++iy) {
        if (iy->id != 0x0B || (iy->f1 & 0x80) || iy->top < 0x1D)
            continue;
        d = ix->left - iy->left;
        a = ix->left < iy->left ? -d : d;
        if (a >= 0x28 || a >= e)
            continue;
        e = a;
        AW(0xCF35) = (u16)((u8 *)iy - P(0x8000)) | 0x8000;
    }
    if (e > 0x28) {
        if (rnd(5))
            go(AW(0xD11C + (rnd(4) << 1)));
        else
            go(ix->left < 0x70 ? 0xCF54 : 0xCFAA);
        return;
    }
    iy = OB(AW(0xCF35));
    if (ix->row == iy->row) {
        if (!e) {
            if (ix->top == iy->top) {
                iy->id = 0;
                go(0xCFFE);
            } else {
                ix->x9 |= 0x40;
                go(0xCFBC);
            }
            return;
        }
    } else
        ix->x9 |= ix->row < iy->row ? 4 : 8;
    if (d & 0x80)
        go(rnd(2) ? 0xCF54 : 0xCF76);
    else
        go(rnd(2) ? 0xCF88 : 0xCFAA);
}

static void op_drutt_row(void)
{
    u8 r;
    if (ix->x9 & 4) {
        ix->x9 &= ~4;
        if (ix->row != 5 && floor_front() == NONE && floor_here() != 0x1F) {
            hl += 8;
            ++ix->row;
        }
    } else if (ix->x9 & 8) {
        ix->x9 &= ~8;
        if (ix->row != 1 && inside() == NONE) {
            r = behind();
            if (r != 0x1F) {
                hl += 4;
                --ix->row;
            }
        }
    }
    next();
}

static void op_drutt_hop(u8 right, u8 down)
{
    u8 r = side(right, 0);
    if (r == NONE || r < 0x32)
        move_x(ix, right ? 1 : 0xFF);
    move_y(ix, down ? 1 : 0xFF);
    next();
}

static void op_drutt_eat(void)
{
    obj_t *o;
    if (!(ix->x9 & 0x40)) {
        next();
        return;
    }
    ix->x9 &= ~0x40;
    o = OB(AW(0xCF35));
    o->id = 0;
    if (o->f1 & 0x20) {
        OB(BERK)->f3 |= 1;
        w_berk = 0xBA35;
    }
    sound(0x11);
    go(0xCFF4);
}

static void ops_low(u8 op)
{
    u8 a;
    switch (op) {
    case 1: go(AW(hl + 2)); return;
    case 2: op_side(0x82); return;
    case 3: op_side(0x81); return;
    case 4: op_back(); return;
    case 5: op_front(); return;
    case 6: ix->f3 |= 2; break;
    case 7: ix->f3 &= ~2; break;
    case 8: ix->f3 |= 1; break;
    case 9: ix->f3 &= ~1; break;
    case 10: ix->x9 = 0; break;
    case 11: ix->x9 = 2; break;
    case 12: ix->x9 = 1; break;
    case 13: ix->x9 = 8; break;
    case 14: ix->x9 = 4; break;
    case 15: op_lift(); return;
    case 16:
    case 17:
        if (CARRY) {
            a = carry_place();
            iy->row = op == 16 ? a + 1 : a;
        }
        break;
    case 18:
        if (CARRY)
            carry_side(ix->left - ((u8)(V(0x72ED) + 1) >> 1));
        break;
    case 19:
        if (CARRY)
            carry_side(ix->left + 4 - (V(0x72ED) >> 1));
        break;
    case 20: op_put(); return;
    case 21:
        hl += 2;
        if (CARRY) {
            go(AW(hl));
            return;
        }
        break;
    case 22:
        OB(0x8D8B)->pic = 0xA818;
        V(0x72CE) = 1;
        break;
    case 23:
        iy = HELD;
        move_y(iy, 0xFE);
        ++iy->row;
        break;
    case 24: op_let_go(); return;
    case 26: door_open(); break;
    case 27: op_lever(); return;
    case 28: door_close(); break;
    case 29: op_dive(); return;
    case 30: tip_pic(0); break;
    case 31: op_pour(); return;
    case 32: HELD->f2 = 2; tip_pic(2); break;
    case 33:
        V(0x7301) = A(hl + 2);
        hl += 4;
        VW(0x72FD) = hl;
        ops();
        return;
    case 34:
        if (--V(0x7301)) {
            go(VW(0x72FD));
            return;
        }
        break;
    }
    next();
}

static void ops_high(u8 op)
{
    switch (op) {
    case 36: op_bird_down(); return;
    case 37:
        if (ix->right >= 0x98) {
            go(0xBE81);
            return;
        }
        RIGHT(ix);
        break;
    case 38: op_bird_left(); return;
    case 39: op_bird_lay(); return;
    case 40:
        v_world |= 0x90;
        if (V(0x72C0) == 4)
            V(0x72B5) |= 4;
        break;
    case 41: op_bird_out(); return;
    case 42:
    case 78: v_world |= 0x90; break;
    case 43: op_fire_walk(); return;
    case 44: UP(ix); fire_step(); return;
    case 45: v_world &= ~0x10; fire_down_step(); return;
    case 46: op_flame(1); return;
    case 47: op_flame(0); return;
    case 48: sound(0x14); break;
    case 49: move_y(ix, 0xFE); break;
    case 50: v_world &= ~0x10; ix->row = 5; break;
    case 51:
        flash(0x36);
        AW(0xBBF4) = 0xBDC3;
        copy10(0x9001, 0xBC5A);
        return;
    case 52: ghost_move(); return;
    case 53: hurt(); break;
    case 54: op_worm_wait(); return;
    case 55: op_worm_turn(); return;
    case 56: op_worm_x(1); return;
    case 57: op_worm_x(0); return;
    case 58:
        if (ix->row == 1 || behind() != NONE) {
            ix->x9 |= 8;
            go(0xD3D6);
            return;
        }
        UP(ix);
        --ix->row;
        break;
    case 59:
        if (ix->row == 5 || floor_front() != NONE) {
            ix->x9 |= 4;
            go(0xD3D6);
            return;
        }
        DOWN(ix);
        ++ix->row;
        break;
    case 60: ix->x9 |= 4; ix->row += 2; break;
    case 61: ix->id = 0x0B; break;
    case 62: op_drutt_look(); return;
    case 63: op_drutt_hop(0, 0); return;
    case 64: op_drutt_hop(1, 0); return;
    case 65: op_drutt_hop(0, 1); return;
    case 66: op_drutt_hop(1, 1); return;
    case 67: op_drutt_row(); return;
    case 68: DOWN(ix); break;
    case 69: UP(ix); break;
    case 70: op_drutt_eat(); return;
    case 71: sound(0x11); break;
    case 72:
        iy = OB(0x9071);
        if (ix->left == iy->left && ix->row == iy->row) {
            LINK_HI(ix) |= 4;
            go(0xCA79);
            return;
        }
        break;
    case 73:
        move_y(ix, 0xFC);
        if (LINK_HI(ix) & 8) {
            LINK_HI(ix) &= ~8;
            AW(0x907B) = 0xA18B;
        }
        break;
    case 74: move_y(ix, 4); break;
    case 75: op_crusher_hop(); return;
    case 76: op_crusher_land(); return;
    case 77: op_crusher_squash(); return;
    case 79: op_crusher_start(); return;
    case 80:
        v_world &= ~0x90;
        V(0x72F2) = 0x28;
        away(0xCA23);
        return;
    }
    next();
}

/* From hl on: operations, up to a picture for this pass. */
static void ops(void)
{
    u8 *p = P(hl);
    if (p[1]) {
        cur = hl;
        ix->pic = *(u16 *)p;
    } else if (p[0] < 36)
        ops_low(p[0]);
    else
        ops_high(p[0]);
}

/* --- a pass */

/* The view follows Berk, a screen at a time. */
void view_follow(void)
{
    obj_t *b = OB(BERK);
    u8 e, a;
    if (V(0x730A)) {
        --V(0x730A);
        return;
    }
    for (;;) {
        e = w_view;
        a = b->left + 2;
        if (a < e) {
            if (e == 0x20) {
                b->left += 0xA0;
                b->right = b->left + 5;
            } else {
                w_view -= 0x2020;
            }
        } else if ((u8)(w_view >> 8) < a) {
            if (e == 0xA0) {
                b->left -= 0xA0;
                b->right = b->left + 5;
            } else {
                e += 0x20;
                w_view = ((u16)(u8)(e + 0x20) << 8) | e;
            }
        } else
            return;
    }
}

void creatures_pass(void)
{
    berk();
    bird_pass();
    fire_pass();
    crusher_pass();
    ghost_pass();
    drutt_pass();
}

void things_pass(void)
{
    weight_pass();
    fall_pass();
    thrown_pass();
    slide_pass();
}

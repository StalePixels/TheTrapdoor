/* The beeper, the time, and the keys. A sound holds the game up, as it does in
 * the original, and it is made at 3.5 MHz, so that the loops keep their pitch.
 * In main memory. */
#include <arch/zxn.h>
#include <intrinsic.h>
#include <z80.h>

#include "irq/irq.h"
#include "run.h"
#include "view.h"

volatile u16 ticks;
static u16 due;

static void slow(void)
{
    intrinsic_di();
    ZXN_NEXTREG(REG_TURBO_MODE, 0x00);
}

static void fast(void)
{
    ZXN_NEXTREG(REG_TURBO_MODE, 0x03);
    intrinsic_ei();
}

void pace(u16 tenths)
{
    due += tenths;
    while ((int16_t)(ticks - due) < 0)
        intrinsic_halt();
    if ((u16)(ticks - due) > 1000)
        due = ticks;
}

void wait_ms(u16 ms)
{
    u16 from = ticks;
    while (ms > 1000) {
        wait_ms(1000);
        ms -= 1000;
        from = ticks;
    }
    ms *= 10;
    while ((u16)(ticks - from) < ms)
        intrinsic_halt();
    due = ticks;
}

/* A step of a text takes the original 1.36 ms for each letter. */
void text_pace(u8 letters)
{
    pace((u16)letters * 14);
}

/* --- the sounds */

static u8 s_count, s_high, s_low, s_high_add, s_low_add, s_gap;
static u16 s_seed = 0xA35B;

/* s_count pulses. The two halves of a pulse get longer or shorter by their
 * steps. With s_gap 0 there is a pause of random length after the first half.
 * 17 T for each unit of a half. */
static void pulses(void) __naked
{
__asm
    ld a,(_s_count)
    ld b,a
    ld a,(_s_high)
    ld d,a
    ld a,(_s_low)
    ld e,a
    ld hl,(_s_seed)
p_next:
    push bc
    ld a,#0x12
    out (0xFE),a
    ld b,d
p_high:
    nop
    djnz p_high
    ld a,(_s_gap)
    or a,a
    jr nz,p_low
    ld a,l                      ; a random pause: 57 T a unit, 1 to 192
    srl a
    srl a
    neg
    add a,l
    inc a
    ld b,a
    ld a,l
    rrca
    xor a,h
    rlca
    rlca
    add a,#0x35
    ld h,l
    ld l,a
p_pause:
    bit 0,(ix+0)
    nop
    nop
    nop
    nop
    nop
    nop
    djnz p_pause
p_low:
    ld a,#0x02
    out (0xFE),a
    ld b,e
p_wait:
    nop
    djnz p_wait
    ld a,(_s_high_add)
    add a,d
    ld d,a
    ld a,(_s_low_add)
    add a,e
    ld e,a
    pop bc
    djnz p_next
    ld (_s_seed),hl
    ret
__endasm;
}

/* The records of the sounds: how often, pulses, the two halves, their steps,
 * and what fills the pause. */
void sound_play(void)
{
    u8 n = V(0x7309) & 0x7F, times, *r;
    if (!n)
        return;
    V(0x7309) = 0;
    r = P(0xF907 + ((u16)n << 3));
    times = r[0];
    s_count = r[1];
    s_high = r[2];
    s_low = r[3];
    s_high_add = r[4];
    s_low_add = r[5];
    s_gap = r[6] & 0x80;
    slow();
    do
        pulses();
    while (--times);
    fast();
}

/* --- the tune: two voices of notes, 24 x 256 turns of 96 T each */

#define TUNE_PAGE PAGE_TAPE     /* 0x6F04 of the original, where 0xFC6C to 0xFFFE start */
#define TUNE(a) (*(u8 *)((a) - 0xFC6C + 0x6F04))

static u16 voice[2];            /* where each voice is */
static u8 t_one, t_two, t_units, t_bits;

/* two square waves, t_one and t_two turns for a half */
static void waves(void) __naked
{
__asm
    ld a,(_t_one)
    ld d,a
    ld e,#1
    ld a,(_t_two)
    ld h,a
    ld l,#1
    ld c,#0xE8
    ld b,#0
    xor a,a
    ex af,af
    xor a,a
w_turn:
    nop
    nop
w_go:
    ex af,af
    dec e
    out (0xFE),a
    jr nz,w_same
    ld e,d
    xor a,#0x10
    ex af,af
    dec l
    jp nz,w_two
w_flip:
    out (0xFE),a
    ld l,h
    xor a,#0x10
    djnz w_turn
    inc c
    jp nz,w_go
    ret
w_same:
    jr z,w_same
    ex af,af
    dec l
    jp z,w_flip
w_two:
    out (0xFE),a
    nop
    nop
    djnz w_turn
    inc c
    jp nz,w_go
    ret
__endasm;
}

/* a drum: t_units x 256 turns of 97 T, a new random level for each bit of
 * t_bits that is set */
static void noise(void) __naked
{
__asm
    ld a,(_t_units)
    ld c,a
    ld a,(_t_bits)
    ld d,a
    ld b,#0
    ld hl,(_s_seed)
n_turn:
    rrc d
    jr nc,n_keep
    add hl,hl
    jr nc,n_low
    ld a,l
    xor a,#0x2D
    ld l,a
    ld a,#0x10
    jr n_out
n_low:
    nop
    nop
    nop
    xor a,a
    jr n_out
n_keep:
    push hl
    pop hl
    inc hl
    dec hl
    nop
    nop
    nop
    nop
n_out:
    out (0xFE),a
    nop
    djnz n_turn
    dec c
    jr nz,n_turn
    ld (_s_seed),hl
    ret
__endasm;
}

/* silence: t_units x 256 turns of 93 T */
static void rest(void) __naked
{
__asm
    ld a,(_t_units)
    ld c,a
    ld b,#0
r_turn:
    push hl
    ex (sp),hl
    ex (sp),hl
    pop hl
    ld a,#0
    ld a,#0
    nop
    nop
    djnz r_turn
    dec c
    jr nz,r_turn
    ret
__endasm;
}

static u16 d_wait;

/* one wave and a half, 39 T for each unit of a half */
static void drum_wave(void) __naked
{
__asm
    ld c,#3
    ld a,#0x10
d_half:
    out (0xFE),a
    ld hl,(_d_wait)
d_unit:
    dec hl
    ld b,h
    inc b
    djnz d_more
    inc l
    dec l
    jr z,d_end
d_more:
    jr d_unit
d_end:
    xor a,#0x10
    dec c
    jr nz,d_half
    xor a,a
    out (0xFE),a
    ret
__endasm;
}

/* the next note of a voice */
static u8 note(u8 n)
{
    u16 p = voice[n] + 1;
    u8 a = TUNE(p);
    if (a == 0x40) {
        /* the end: the voice starts again */
        p = *(u16 *)&TUNE(n ? 0xFC8D : 0xFC89);
        a = TUNE(p);
    }
    voice[n] = p;
    return a;
}

static void percussion(u8 kind, u8 other)
{
    u8 n;
    t_bits = other;
    if (kind == 0xFF) {
        t_units = 23;
        noise();
        return;
    }
    if (kind == 0xC0) {
        n = TUNE(0xFE3A);
        for (d_wait = 3; n; --n) {
            drum_wave();
            d_wait += 26;
        }
        return;
    }
    t_units = 6;
    for (n = 4; n; --n) {
        if (kind & 8)
            noise();
        else
            rest();
        kind <<= 1;
    }
}

static void tune_note(void)
{
    u8 one, two;
    ZXN_WRITE_MMU3(TUNE_PAGE);
    one = note(0);
    two = note(1);
    one += 12;
    slow();
    if (one & 0x80)
        percussion(one, two);
    else {
        t_one = TUNE(0xFD40 + one);
        two += 12;
        t_two = TUNE(0xFD40 + two);
        if (t_one == 1 && t_two == 1) {
            t_units = 23;
            rest();
        } else
            waves();
    }
    fast();
    ZXN_WRITE_MMU3(TAPE_MMU3);
}

static u8 key_down(void)
{
    return (~z80_inp(0x00FE)) & 0x1F;
}

void tune_wait(u8 start, u8 release)
{
    if (start) {
        voice[0] = 0xFE3B;
        voice[1] = 0xFF19;
    }
    do
        tune_note();
    while (release ? key_down() != 0 : key_down() == 0);
}

/* --- the keys */

/* The first key that is down, from the table on the tape. CAPS SHIFT and
 * SYMBOL SHIFT do not count. */
u8 key_get(void)
{
    u8 row, bits, i, high = 0xFE;
    u8 *p = P(0xF67E);
    for (row = 0; row != 8; ++row) {
        bits = ~z80_inp((u16)high << 8 | 0xFE) & 0x1F;
        if (!row)
            bits &= ~1;
        if (row == 7)
            bits &= ~2;
        for (i = 0; bits; ++i, bits >>= 1)
            if (bits & 1)
                return p[i];
        p += 5;
        high = high << 1 | 1;
    }
    return 0;
}

/* The controls for a pass, in KEY_MASK. HOLD stops the game until it is pressed
 * and let go again. */
void keys_read(void)
{
    u8 k, n, bit = 1;
    u8 *p = P(0xF5FB);

    KEY_MASK = 0;
    if (A(0xF602)) {
        k = z80_inp(0x1F) & 0x1F;
        if (k) {
            KEY_MASK = k;
            return;
        }
    }
    k = key_get();
    if (!k)
        return;
    for (n = 7; n; --n) {
        if (k == *p) {
            if (n != 1) {
                KEY_MASK = bit;
                return;
            }
            while (key_get())
                ;
            while (!key_get())
                ;
            while (key_get())
                ;
            due = ticks;
            return;
        }
        ++p;
        bit <<= 1;
    }
}

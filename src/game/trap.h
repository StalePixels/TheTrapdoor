/* The game: its memory, its state, and the calls between its banks.
 *
 * The tape's code block is one image of the Spectrum's memory, unlocked
 * (docs/tape-map.md). Its upper 32K, 0x8000 to 0xFFFF there, is mapped at
 * 0x0000 while the game runs, so A(address) is the byte at an address of the
 * original. Only data is read from it: tables, scripts, pictures and texts.
 * Objects and scripts change in place, as they do in the original.
 *
 * The original's variables from 0x72A0 to 0x730F are in vars[]: V(address). */
#ifndef TRAP_H
#define TRAP_H

#include <stdint.h>

typedef uint8_t u8;
typedef uint16_t u16;

#ifdef HOST
extern u8 image[0x8000];
#define P(a) (image + ((a) & 0x7FFF))
#define BANKED
#else
#define P(a) ((u8 *)((a) & 0x7FFF))
#endif
#define A(a) (*P(a))
#define AW(a) (*(u16 *)P(a))

extern u8 vars[0x70];
#define V(a) (vars[(a) - 0x72A0])
#define VW(a) (*(u16 *)&vars[(a) - 0x72A0])

/* An object: 14 bytes, as on the tape. Rows and columns are characters. */
typedef struct {
    u8 id;                      /* what it is; bit 7: not on the screen, or inside another */
    u8 f1, f2, f3;
    u8 row;                     /* depth, 0 at the wall */
    u8 top, bot, left, right;
    u8 x9;
    u16 pic;                    /* the picture, an address of the original */
    u16 link;                   /* another object, or two counters */
} obj_t;
#define OB(a) ((obj_t *)P(a))
#define LINK_LO(o) (((u8 *)&(o)->link)[0])
#define LINK_HI(o) (((u8 *)&(o)->link)[1])

/* the variables with a name */
#define w_found VW(0x72AA)      /* the object that a search found */
#define w_held VW(0x72AC)       /* what Berk carries */
#define v_order V(0x72AE)       /* the order, 1 to 5, or 0 */
#define v_helper V(0x72AF)      /* which creature comes out of the trap door */
#define v_done V(0x72B0)        /* orders done */
#define w_berk VW(0x72B1)       /* Berk's script */
#define v_world V(0x72B3)       /* bit 0 falls, 1 door open, 2 thrown, 3 lift taken, 4 door locked, 7 creature out */
#define v_last V(0x72B4)        /* the last order: bits of its state */
#define w_view VW(0x72FB)       /* the columns that show: first, last */
#define v_learner V(0x72A9)

/* Berk is the object at 0x909B, the first object of all is at 0x8EE9. */
#define BERK 0x909B
#define OBJ_FIRST 0x8EE9
#define FIX_FIRST 0x8B69
#define OBJ_NEXT 14

#define KEY_MASK A(0xF5F8)      /* the controls of this pass: right, left, down, up, drop, tip */

#define NONE 0xFF

/* --- main memory: shared.c */
extern u16 cur;                 /* the script that runs: the place of its last picture */
u8 rnd(u8 n);                   /* 0 to n - 1 */
void sound(u8 n);               /* asks for a sound; bit 7: in any case */

/* --- bank rules, in the order of a pass */
void view_follow(void);         /* which screen shows */
void creatures_pass(void);      /* Berk, and all that has a script */
void things_pass(void);         /* what falls, slides and flies */

/* --- bank flow */
void front_run(void);           /* the menu */
void game_keep(void);           /* keeps the objects as they are at the start */
void game_reset(void);          /* a new game */
void game_screen(void);         /* its panel */
u8 order_pass(void);            /* the clock and the orders. 1: the game has ended */
void lift_pass(void);
void hints_pass(void);
void last_order_look(void);
void game_over(void);           /* Berk is gone */
void flash(u8 attr);            /* the whole picture in one attribute, with its sound */

#endif

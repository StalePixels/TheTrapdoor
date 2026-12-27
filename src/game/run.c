/* The start, and the loop of the game. In main memory. */
#include <arch/zxn.h>
#include <intrinsic.h>
#include <string.h>

#include "mem/mem.h"
#include "file/file.h"
#include "irq/irq.h"
#include "spooge.h"
#include "run.h"
#include "cells.h"
#include "view.h"

#define in_bank(function, bank) sp_far16((sp_far16_fn_t)(function), SP_BANK16(bank))

/* The code block of the tape goes to its own address, from page PAGE_TAPE on. */
#define BLOCK_FIRST 0x6F04
static orig_read_t block = { 0, 7712, 35600, PAGE_TAPE, BLOCK_FIRST - 0x6000 };

static u16 table_space[31];     /* 32 bytes for the vectors, at a multiple of 32 */
static u8 tick;                 /* tenths of a millisecond in a frame */

static void frame(void)
{
    ticks += tick;
}

/* The block is locked: its bits are in the other order, and each byte was
 * changed with the one before it and a count. */
#define LOCK_LAST 0x86
#define LOCK_COUNT 0x38
static void block_unlock(void)
{
    u16 n = 35600;
    u8 page = PAGE_TAPE, old = sp_mmu_slot_get(7), last, count, c, in, i;
    u8 *p = (u8 *)(0xE000 + BLOCK_FIRST - 0x6000);

    last = LOCK_LAST;
    count = LOCK_COUNT;
    sp_mmu_slot_map(7, page);
    for (; n; --n) {
        in = *p;
        for (c = 0, i = 8; i; --i) {
            c = c << 1 | (in & 1);
            in >>= 1;
        }
        c = ~(u8)((c ^ last) + count);
        ++count;
        *p = last = c;
        if (!(u16)++p) {
            p = (u8 *)0xE000;
            sp_mmu_slot_map(7, ++page);
        }
    }
    sp_mmu_slot_map(7, old);
}

/* The rooms and the table of the cells, from the NEX. */
static void own_load(void)
{
    u8 page;
    while (sp_nex_data_seek(0UL - ROOMS_SIZE - CELLS_SIZE))
        ;
    for (page = PAGE_ROOMS; page != PAGE_ROOMS + 30; ++page) {
        ZXN_WRITE_MMU3(page);
        sp_nex_data_read((u8 *)0x6000, 0x2000);
    }
    for (page = PAGE_CELLS; page != PAGE_CELLS + 5; ++page) {
        ZXN_WRITE_MMU3(page);
        sp_nex_data_read((u8 *)0x6000, page == PAGE_CELLS + 4 ? (u16)(CELLS_SIZE - 0x8000) : 0x2000);
    }
}

static void tape_map(void)
{
    ZXN_WRITE_MMU0(PAGE_TAPE + 1);
    ZXN_WRITE_MMU1(PAGE_TAPE + 2);
    ZXN_WRITE_MMU2(TAPE_MMU2);
    ZXN_WRITE_MMU3(TAPE_MMU3);
}

/* from another bank, for the parts that are in main memory */
void flash(u8 attr)
{
    screen_flash(attr);
    cells_clear();
    sound(0x89);
    sound_play();
}

static u8 pass_end;

static void game_play(void)
{
    A(0xEAE2) = ticks;
    in_bank(front_run, BANK_FLOW);
    in_bank(game_keep, BANK_FLOW);
    in_bank(game_screen, BANK_FLOW);
    do {
        keys_read();
        in_bank(view_follow, BANK_RULES);
        pass_end = (u8)(u16)in_bank(order_pass, BANK_FLOW);
        if (pass_end)
            return;
        in_bank(creatures_pass, BANK_RULES);
        in_bank(lift_pass, BANK_FLOW);
        in_bank(things_pass, BANK_RULES);
        in_bank(hints_pass, BANK_FLOW);
        in_bank(last_order_look, BANK_FLOW);
        in_bank(view_show, BANK_VIEW);
        sound_play();
    } while (OB(BERK)->id);
    in_bank(game_over, BANK_FLOW);
}

void game_run(void)
{
    u16 *table = (u16 *)(((u16)table_space + 31) & 0xFFE0);

    while (sp_far8_ptr(orig_read, &block, SPO_PAGE_DISK) != SPO_OK)
        ;
    while (load_group(GROUP_GAME) != SPO_OK)
        ;
    own_load();
    block_unlock();
    sp_mmu_slot_map(7, PAGE_TAPE);
    memcpy(vars, (u8 *)(0xE000 + 0x72A0 - 0x6000), sizeof(vars));
    sp_mmu_slot_map(7, PAGE_TAPE + 4);
    memcpy((u8 *)FONT_ROM + 0x100, (u8 *)0x3D00, 0x300);
    /* the loading screen stays, with the tune, until a key is down */
    tune_wait(1, 0);
    intrinsic_di();
    screen_clear();
    load_palette(SET_GAME, RPC_SELECT_LAYER_2_PALETTE_0);
    tape_map();
    tick = sp_video_is_60hz() ? 167 : 200;
    sp_irq_im2_on(table, frame);
    for (;;) {
        game_play();
        in_bank(game_reset, BANK_FLOW);
    }
}

/* The screen: the 32 x 20 cells of the picture, and the text and the panel. */
#ifndef VIEW_H
#define VIEW_H

#include "trap.h"

/* --- bank view */
void cell_put(u8 x, u8 y, u8 ch, u8 attr, u8 black, u8 *from);
void pictures_draw(void);
void view_show(void);                   /* draws the picture and shows it */

/* --- texts and the panel: a Spectrum screen of our own, at addresses from
 * 0x4000 to 0x5AFF of the original. A cell is named by its attribute. */
extern u8 glyph[8];
extern u8 view_stale;                   /* how many buffers have to be drawn as a whole */
extern u8 l2_page;                      /* the buffer that shows */
extern u8 signs_on;                     /* 1: the signs of the title are at the sides */
void glyph_get(u16 font, u8 ch);        /* the pixels of a character */
void glyph_draw(u16 attr_at, u8 attr);  /* puts them on the screen */
void bar_step(u8 attr);                 /* the bar of the time grows by one pixel */
void letter_draw(u16 attr_at, u8 attr); /* `glyph` over the picture, with nothing round it */
void attr_fill(u16 attr_at, u8 n, u8 attr);
void cells_clear(void);                 /* the picture has to be drawn again */
void screen_clear(void);
void screen_flash(u8 attr);             /* the 20 rows of the picture in one attribute */

#define FONT_ROM 0xFC00                 /* the Next's own characters, from 0xFD00 */

/* --- sound and time */
void sound_play(void);                  /* the sound that was asked for, to its end */
void wait_ms(u16 ms);
void tune_wait(u8 start, u8 release);   /* the tune, until a key is down, or all are up */
u8 key_get(void);                       /* a letter, or 0 */
void text_pace(u8 letters);             /* one step of the text that grows */
void keys_read(void);                   /* the controls of the next pass */

#endif

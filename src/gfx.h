/* Kraken drawing layer. The screen is drawn in strips, so no full frame buffer is needed. */
#ifndef KRAKEN_GFX_H
#define KRAKEN_GFX_H
#include <stdint.h>

#define LCD_W 160
#define LCD_H 128
#ifdef K5PLUS
#define SEEN_W 160                                        /* all of it shows on this radio */
#else
#define SEEN_W 148               /* the columns from here on are at or under the edge of the glass, measured from a photo */
#endif
#define STRIP_H 16
#if defined UV22 && !defined KRAKEN_WEB                                               /* the frame hides the top five rows, measured from a photo: the whole picture starts lower, and its top line lower still */
#define DOWN 2
#define HEAD 3
#else
#define DOWN 0
#define HEAD 0
#endif

typedef struct {
    uint32_t off;            /* first nibble of the glyph in bits[] */
    uint8_t adv, w, h;
    int8_t x, y;             /* where the glyph box starts, from the pen and the line top */
} glyph_t;

typedef struct font_s {
    uint8_t height;
    const glyph_t *g;        /* characters 32 to 126 */
    const uint8_t *bits;     /* 4 bits a pixel */
} font_t;

extern uint16_t gfx_buf[LCD_W * STRIP_H];

extern void (*gfx_idle)(void);                            /* called often while drawing, if set */

void gfx_strip(int y0);                                   /* start the strip whose top row is y0 */
void gfx_clear(uint16_t c);
void gfx_rect(int x, int y, int w, int h, uint16_t c);
void gfx_rrect(int x, int y, int w, int h, int r, uint16_t c);
void gfx_frame(int x, int y, int w, int h, int r, uint16_t line, uint16_t fill);
void gfx_disc(int cx16, int cy16, int r16, uint16_t c);   /* all in sixteenths of a pixel */
int gfx_text(const font_t *f, int x, int y, uint16_t c, const char *s);  /* returns the end x */
int gfx_width(const font_t *f, const char *s);
void gfx_textr(const font_t *f, int xr, int y, uint16_t c, const char *s);
void gfx_textc(const font_t *f, int xc, int y, uint16_t c, const char *s);
void gfx_mask(int x, int y, int w, int h, const uint8_t *bits, uint16_t c);
int gfx_sees(int y, int h);                                /* is any of these rows in the current strip? */
uint16_t gfx_mix(uint16_t b, uint16_t c, int a);          /* a = 0 (all b) to 16 (all c) */
uint16_t *gfx_line(int y);                                /* the 160 pixels of this row, or 0 when it is not in the strip */
void gfx_px(int x, int y, int a, uint16_t c);             /* a = 0 to 16 */

#endif

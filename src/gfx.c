#include "gfx.h"
#include "art.h"

uint16_t gfx_buf[LCD_W * STRIP_H];
static int top;
void (*gfx_idle)(void);

static inline void idle(void) { if (gfx_idle) gfx_idle(); }

void gfx_strip(int y0) { top = y0; }

void gfx_clear(uint16_t c)
{
    for (int i = 0; i < LCD_W * STRIP_H; i++) { if (!(i & 255)) idle(); gfx_buf[i] = c; }
}

/* a = 0 (keep what is there) to 16 (all c) */
static uint16_t mix(uint16_t b, uint16_t c, int a)
{
    uint32_t bg = (b | ((uint32_t)b << 16)) & 0x07E0F81Fu;
    uint32_t fg = (c | ((uint32_t)c << 16)) & 0x07E0F81Fu;
    uint32_t m = ((fg * (uint32_t)a + bg * (uint32_t)(16 - a)) >> 4) & 0x07E0F81Fu;
    return (uint16_t)(m | (m >> 16));
}

uint16_t *gfx_line(int y) { idle(); return y >= top && y < top + STRIP_H ? &gfx_buf[(y - top) * LCD_W] : 0; }
int gfx_sees(int y, int h) { return y < top + STRIP_H && y + h > top; }
uint16_t gfx_mix(uint16_t b, uint16_t c, int a) { return a <= 0 ? b : a >= 16 ? c : mix(b, c, a); }

void gfx_px(int x, int y, int a, uint16_t c)
{
    y -= top;
    if (a <= 0 || (unsigned)x >= LCD_W || (unsigned)y >= STRIP_H) return;
    uint16_t *p = &gfx_buf[y * LCD_W + x];
    *p = a >= 16 ? c : mix(*p, c, a);
}

static void hline(int x0, int x1, int y, uint16_t c)      /* x1 is one past the end */
{
    idle();
    y -= top;
    if ((unsigned)y >= STRIP_H) return;
    if (x0 < 0) x0 = 0;
    if (x1 > LCD_W) x1 = LCD_W;
    for (uint16_t *p = &gfx_buf[y * LCD_W + x0]; x0 < x1; x0++) *p++ = c;
}

static uint32_t root(uint32_t v)
{
    uint32_t r = 0;
    for (uint32_t b = 1u << 30; b; b >>= 2) {
        if (v >= r + b) { v -= r + b; r = (r >> 1) + b; }
        else r >>= 1;
    }
    return r;
}

static void rows(int y, int h, int *a, int *b)
{
    *a = y > top ? y : top;
    *b = y + h < top + STRIP_H ? y + h : top + STRIP_H;
}

void gfx_rect(int x, int y, int w, int h, uint16_t c)
{
    int a, b;
    rows(y, h, &a, &b);
    for (; a < b; a++) hline(x, x + w, a, c);
}

void gfx_rrect(int x, int y, int w, int h, int r, uint16_t c)
{
    int a, b;
    rows(y, h, &a, &b);
    for (; a < b; a++) {
        int d = a < y + r ? 2 * (y + r - a) - 1 : a >= y + h - r ? 2 * (a - (y + h - r)) + 1 : 0;
        if (!d) { hline(x, x + w, a, c); continue; }
        hline(x + r, x + w - r, a, c);
        for (int i = 0; i < r; i++) {
            int e = 2 * (r - i) - 1;
            int cov = r * 16 + 8 - (int)root((uint32_t)(d * d + e * e) * 64);
            if (cov > 16) cov = 16;
            gfx_px(x + i, a, cov, c);
            gfx_px(x + w - 1 - i, a, cov, c);
        }
    }
}

void gfx_frame(int x, int y, int w, int h, int r, uint16_t line, uint16_t fill)
{
    gfx_rrect(x, y, w, h, r, line);
    gfx_rrect(x + 1, y + 1, w - 2, h - 2, r - 1, fill);
}

void gfx_disc(int cx, int cy, int r, uint16_t c)
{
    int y0 = (cy - r) >> 4, y1 = ((cy + r) >> 4) + 1, a, b;
    rows(y0, y1 - y0 + 1, &a, &b);
    for (; a < b; a++)
        for (int x = (cx - r) >> 4; x <= ((cx + r) >> 4) + 1; x++) {
            idle();
            int dx = x * 16 + 8 - cx, dy = a * 16 + 8 - cy;
            int cov = r + 8 - (int)root((uint32_t)(dx * dx + dy * dy));
            gfx_px(x, a, cov > 16 ? 16 : cov, c);
        }
}

static const glyph_t *glyph(const font_t *f, char ch)
{
    unsigned i = (uint8_t)ch - 32u;
    const glyph_t *g = &f->g[i < 95 ? i : '?' - 32];
#if defined K5PLUS && !defined KRAKEN_WEB
    static glyph_t room;                 /* the tables are in the memory chip too */
    nor_read((uint32_t)(uintptr_t)g, &room, sizeof room);
    g = &room;
#endif
    return g;
}

int gfx_width(const font_t *f, const char *s)
{
    int w = 0;
    for (char c; (c = ch(s)) != 0; s++) w += glyph(f, c)->adv;
    return w;
}

int gfx_text(const font_t *f, int x, int y, uint16_t c, const char *s)
{
    if (y >= top + STRIP_H || y + f->height + 2 <= top) return x + gfx_width(f, s);
    for (char l; (l = ch(s)) != 0; s++) {
        const glyph_t *g = glyph(f, l);
        int a, b;
        rows(y + g->y, g->h, &a, &b);
        if (a >= b) { x += g->adv; continue; }
        uint32_t from = (g->off + (uint32_t)(a - y - g->y) * g->w) >> 1;
        ART_ROOM(room, 256);
        const uint8_t *bits = art(f->bits + from, ((b - a) * g->w + 3) >> 1, room);
        for (; a < b; a++) {
            idle();
            uint32_t n = g->off + (uint32_t)(a - y - g->y) * g->w - from * 2;
            for (int i = 0; i < g->w; i++, n++) {
                int v = bits[n >> 1];
                v = n & 1 ? v & 15 : v >> 4;
                if (v) gfx_px(x + g->x + i, a, v + 1, c);
            }
        }
        x += g->adv;
    }
    return x;
}

void gfx_textr(const font_t *f, int xr, int y, uint16_t c, const char *s)
{
    gfx_text(f, xr - gfx_width(f, s), y, c, s);
}

void gfx_textc(const font_t *f, int xc, int y, uint16_t c, const char *s)
{
    gfx_text(f, xc - gfx_width(f, s) / 2, y, c, s);
}

void gfx_mask(int x, int y, int w, int h, const uint8_t *bits, uint16_t c)
{
    int a, b;
    rows(y, h, &a, &b);
    for (; a < b; a++) {
        idle();
        uint32_t n = (uint32_t)((a - y) * w);
        ART_ROOM(room, 80);
        const uint8_t *row = art(bits + (n >> 1), (w + 3) >> 1, room);
        for (int i = 0; i < w; i++, n++) {
            int v = row[(n >> 1) - ((uint32_t)((a - y) * w) >> 1)];
            v = n & 1 ? v & 15 : v >> 4;
            if (v) gfx_px(x + i, a, v + 1, c);
        }
    }
}

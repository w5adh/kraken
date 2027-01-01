/* gfx.h again, S times as large, for the website's pictures. Everything keeps its place; only the edges are finer. */
#include "hd.h"
#include "assets.h"
#define W (LCD_W * S)
#define H (LCD_H * S)
static uint32_t fb[W * H];
static uint32_t out[SEEN_W * S * H];
static uint16_t low[LCD_H][LCD_W], was[LCD_H][LCD_W];      /* rows that the screens fill by themselves, made smooth afterwards */
static uint8_t open_[LCD_H];
static int opened;
uint16_t gfx_buf[LCD_W * STRIP_H];
void (*gfx_idle)(void);
static float root(float v) { return __builtin_sqrtf(v); }
static uint32_t rgb(uint16_t c) { return (uint32_t)((c >> 11) * 255 / 31) | (uint32_t)((c >> 5 & 63) * 255 / 63) << 8 | (uint32_t)((c & 31) * 255 / 31) << 16; }
static uint16_t back(uint32_t v) { return (uint16_t)((v & 255) >> 3 << 11 | (v >> 8 & 255) >> 2 << 5 | (v >> 16 & 255) >> 3); }
static uint32_t blend(uint32_t a, uint32_t b, int k)       /* k: 0 to 256 */
{
    uint32_t o = 0;
    for (int i = 0; i < 24; i += 8) o |= (uint32_t)(((int)(a >> i & 255) * (256 - k) + (int)(b >> i & 255) * k) >> 8) << i;
    return o;
}
static void dot(int x, int y, float a, uint32_t c)
{
    if (a <= 0 || x < 0 || y < 0 || x >= W || y >= H) return;
    fb[y * W + x] = a >= 1 ? c : blend(fb[y * W + x], c, (int)(a * 256));
}
static uint32_t soft(int x, int y)                          /* the small rows between their pixels; x and y are large ones */
{
    int fx = x - S / 2, fy = y - S / 2, a = fx < 0 ? 0 : fx / S, b = fy < 0 ? 0 : fy / S, kx = fx < 0 ? 0 : fx % S, ky = fy < 0 ? 0 : fy % S;
    int a2 = a + 1 < LCD_W ? a + 1 : a, b2 = b + 1 < LCD_H && open_[b + 1] ? b + 1 : b;
    if (!open_[b]) b = b2;
    return blend(blend(rgb(low[b][a]), rgb(low[b][a2]), kx * 256 / S), blend(rgb(low[b2][a]), rgb(low[b2][a2]), kx * 256 / S), ky * 256 / S);
}
static void close_(void)
{
    if (!opened) return;
    opened = 0;
    for (int y = 0; y < LCD_H; y++) {
        if (!open_[y]) continue;
        int l = LCD_W, r = -1;
        for (int x = 0; x < LCD_W; x++) if (low[y][x] != was[y][x]) { if (x < l) l = x; r = x; }
        for (int Y = y * S; Y < y * S + S; Y++) for (int X = l * S; X < (r + 1) * S; X++) fb[Y * W + X] = soft(X, Y);
    }
    for (int y = 0; y < LCD_H; y++) open_[y] = 0;
}
uint16_t *gfx_line(int y)
{
    if (y < 1 || y >= LCD_H) return 0;
    if (!open_[y]) for (int x = 0; x < LCD_W; x++) low[y][x] = was[y][x] = back(fb[(y * S + S / 2) * W + x * S + S / 2]);
    open_[y] = 1;
    opened = 1;
    return low[y];
}
void gfx_strip(int y0) { (void)y0; }
int gfx_sees(int y, int h) { (void)y; (void)h; return 1; }
void gfx_clear(uint16_t c) { close_(); for (int i = 0; i < W * H; i++) fb[i] = rgb(c); }
uint16_t gfx_mix(uint16_t b, uint16_t c, int a)
{
    if (a <= 0) return b;
    if (a >= 16) return c;
    uint32_t bg = (b | ((uint32_t)b << 16)) & 0x07E0F81Fu, fg = (c | ((uint32_t)c << 16)) & 0x07E0F81Fu;
    uint32_t m = ((fg * (uint32_t)a + bg * (uint32_t)(16 - a)) >> 4) & 0x07E0F81Fu;
    return (uint16_t)(m | (m >> 16));
}
void gfx_px(int x, int y, int a, uint16_t c) { close_(); for (int j = 0; j < S * S; j++) dot(x * S + j % S, y * S + j / S, (float)a / 16, rgb(c)); }
static void round_(int x, int y, int w, int h, int r, uint16_t c)      /* all in large pixels */
{
    uint32_t v = rgb(c);
    for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) {
        float dx = i < r ? (float)(r - i) - .5f : i >= w - r ? (float)(i - (w - r)) + .5f : 0, dy = j < r ? (float)(r - j) - .5f : j >= h - r ? (float)(j - (h - r)) + .5f : 0;
        dot(x + i, y + j, dx > 0 && dy > 0 ? (float)r + .5f - root(dx * dx + dy * dy) : 1, v);
    }
}
void gfx_rect(int x, int y, int w, int h, uint16_t c) { close_(); round_(x * S, y * S, w * S, h * S, 0, c); }
void gfx_rrect(int x, int y, int w, int h, int r, uint16_t c) { close_(); round_(x * S, y * S, w * S, h * S, r * S, c); }
void gfx_frame(int x, int y, int w, int h, int r, uint16_t line, uint16_t fill) { gfx_rrect(x, y, w, h, r, line); gfx_rrect(x + 1, y + 1, w - 2, h - 2, r - 1, fill); }
void gfx_disc(int cx, int cy, int r, uint16_t c)
{
    close_();
    float X = (float)cx * S / 16, Y = (float)cy * S / 16, R = (float)r * S / 16;
    for (int j = (int)(Y - R) - 1; j <= (int)(Y + R) + 1; j++) for (int i = (int)(X - R) - 1; i <= (int)(X + R) + 1; i++) {
        float dx = (float)i + .5f - X, dy = (float)j + .5f - Y;
        dot(i, j, R + .5f - root(dx * dx + dy * dy), rgb(c));
    }
}
int gfx_width(const font_t *f, const char *s) { int w = 0; for (; *s; s++) { unsigned i = (uint8_t)*s - 32u; w += f->g[i < 95 ? i : '?' - 32].adv; } return w; }
int gfx_text(const font_t *f, int x, int y, uint16_t c, const char *s)
{
    close_();
    const hdglyph_t *t = 0;
    for (int i = 0; i < 5; i++) if (hdfonts[i].f == f) t = hdfonts[i].g;
    for (; *s && t; s++) {
        unsigned i = (uint8_t)*s - 32u;
        if (i >= 95) i = '?' - 32;
        const hdglyph_t *g = &t[i];
        for (int b = 0; b < g->h; b++) for (int a = 0; a < g->w; a++) dot(x * S + g->x + a, y * S + g->y + b, (float)hdbits[g->at + b * g->w + a] / 255, rgb(c));
        x += f->g[i].adv;
    }
    return x;
}
void gfx_textr(const font_t *f, int xr, int y, uint16_t c, const char *s) { gfx_text(f, xr - gfx_width(f, s), y, c, s); }
void gfx_textc(const font_t *f, int xc, int y, uint16_t c, const char *s) { gfx_text(f, xc - gfx_width(f, s) / 2, y, c, s); }
void gfx_mask(int x, int y, int w, int h, const uint8_t *bits, uint16_t c)
{
    close_();
    for (int k = 0; k < 4; k++) if (hdmasks[k].bits == bits)
        for (int b = 0; b < h * S; b++) for (int a = 0; a < w * S; a++) dot(x * S + a, y * S + b, (float)hdbits[hdmasks[k].at + b * w * S + a] / 255, rgb(c));
}
void hd_arm(int left, int wide, int y, uint16_t c)          /* the meter's tentacle */
{
    close_();
    for (int i = 0; i < wide * S; i++) {
        float t = ((float)i / S - .5f) * TENTACLE_W / (float)wide;
        int k = t < 0 ? 0 : (int)t, n = k + 1 < TENTACLE_W ? k + 1 : k;
        float p = t < 0 ? 0 : t - (float)k, a = ((float)tentacle_top[k] * (1 - p) + (float)tentacle_top[n] * p) * S / 16, b = ((float)tentacle_bot[k] * (1 - p) + (float)tentacle_bot[n] * p) * S / 16;
        for (int j = (int)a; j <= (int)b; j++) {
            float l = (float)j > a ? (float)j : a, h = (float)j + 1 < b ? (float)j + 1 : b;
            dot(left * S + i, y * S + j, h - l, rgb(c));
        }
    }
}
void hd_globe(int gx, int gy, int R, const uint8_t *land, int line, const int *k, const uint16_t *tint)
{
    close_();
    float big = ((float)R + .5f) * S;
    for (int Y = -(R + 1) * S; Y <= (R + 1) * S; Y++) for (int X = -(R + 1) * S; X <= (R + 1) * S; X++) {
        float far = root((float)(X * X + Y * Y)), edge = big + .5f - far, x = (float)X / S, y = (float)Y / S, q = (float)(R * R) - x * x - y * y, z = q > 0 ? root(q) : 0;
        if (edge <= 0) continue;
        float day = ((float)k[0] * x - (float)k[1] * y + (float)k[2] * z) / 1024 * 7125 / 65536 + 5, out_ = ((float)k[3] * x - (float)k[4] * y + (float)k[5] * z) / 64 - (float)k[6];
        day = day < 0 ? 0 : day > 16 ? 16 : day;
        float a = day * (22 + z) / 64, lx = x + (float)R, ly = y + (float)R, on = 0;
        if (a > 16) a = 16;
        int ix = (int)(lx < 0 ? 0 : lx), iy = (int)(ly < 0 ? 0 : ly);
        float px = lx - (float)ix, py = ly - (float)iy;
        for (int c = 0; c < 4; c++) {                       /* the coast between its pixels */
            int u = ix + (c & 1), v = iy + (c >> 1);
            if (u > 2 * R || v > 2 * R) continue;
            on += (float)(land[v * line + (u >> 3)] >> (u & 7) & 1) * (c & 1 ? px : 1 - px) * (c >> 1 ? py : 1 - py);
        }
        on = (on - .5f) * 3.5f + .5f;
        on = on < 0 ? 0 : on > 1 ? 1 : on;
        int i = (int)a, n = i < 16 ? i + 1 : i, m = (int)((a - (float)i) * 256), t = out_ > 0 ? 34 : 0;
        uint32_t sea = blend(rgb(tint[t + i]), rgb(tint[t + n]), m), dry = blend(rgb(tint[t + 17 + i]), rgb(tint[t + 17 + n]), m);
        dot(gx * S + S / 2 + X, gy * S + S / 2 + Y, edge, blend(sea, dry, (int)(on * 256)));
    }
}
uint32_t *hd_done(void)
{
    close_();
    for (int y = 0; y < H; y++) for (int x = 0; x < SEEN_W * S; x++) out[y * SEEN_W * S + x] = fb[y * W + x] | 0xFF000000u;
    return out;
}

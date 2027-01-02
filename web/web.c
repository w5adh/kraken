/* Runs the same screens and key rules in a web page. */
#include "gfx.h"
#include "gps.h"
#include "atlas.h"
#include "board.h"
#include "ui.h"
#define EXPORT(n) __attribute__((export_name(#n))) n
#define ZN 10
static ui_t u;
static chan_t ch[ZN][100];
static char zn[ZN][NAME_LEN + 1];
static uint8_t cnt[ZN];
static uint32_t rgba[SEEN_W * LCD_H];                /* the part the radio's frame leaves in sight */
static char in[80];
static uint8_t chip[300000];                          /* the map and the list, as in the memory chip */
void nor_read(uint32_t a, void *o, int n) { uint8_t *p = o; while (n--) { *p++ = a >= ATLAS && a - ATLAS < sizeof chip ? chip[a - ATLAS] : 255; a++; } }
uint8_t *EXPORT(atlas_in)(void) { return chip; }
int EXPORT(atlas_size)(void) { return sizeof chip; }
int EXPORT(atlas_ready)(void) { return atlas_open(); }
int EXPORT(light)(void) { return ui_light(&u); }
static uint32_t warned;
int EXPORT(warn)(void)                                    /* a pretend warning, in the letters NOAA sends; 0 = Storm Watch is off */
{
    alert_t a;
    if (!u.storm || !storm_parse(in, county, &a)) return 0;
    a.at = warned = u.now;
    a.issued = (uint16_t)((u.utc + (u.now - u.utc_at) / 1000) / 60 % 1440);
    if (!ui_alert(&u, &a)) return 1;
    u.storm_say = 1;
    return 2;
}
int EXPORT(where_to)(void) { return (int)county[0]; }

int store_zones(void) { return ZN; }
const char *store_zone_name(int z) { return zn[z]; }
int store_count(int z) { return cnt[z]; }
int store_total(void) { int t = 0; for (int i = 0; i < ZN; i++) t += cnt[i]; return t; }
void store_get(int z, int i, chan_t *o) { *o = ch[z][i]; }
void store_set_lock(int z, int i, int l)
{
    if (l) ch[z][i].flags |= CH_LISTEN; else ch[z][i].flags &= (uint8_t)~CH_LISTEN;
}
int store_write(int z, int i, const chan_t *c)
{
    if (i < 0) { if (cnt[z] == 100) return -1; i = cnt[z]++; }
    if (c) { ch[z][i] = *c; return i; }
    for (cnt[z]--; i < cnt[z]; i++) ch[z][i] = ch[z][i + 1];
    return 0;
}
void *memset(void *d, int c, unsigned long n) { uint8_t *p = d; while (n--) *p++ = (uint8_t)c; return d; }
void *memcpy(void *d, const void *s, unsigned long n) { uint8_t *p = d; const uint8_t *q = s; while (n--) *p++ = *q++; return d; }

static void name(char *d) { int i = 0; for (; i < NAME_LEN && in[i]; i++) d[i] = in[i]; d[i] = 0; }
char *EXPORT(text_in)(void) { return in; }
void EXPORT(add_zone)(int z) { name(zn[z]); }
void EXPORT(add_chan)(int z, uint32_t rx, uint32_t tx, int tone, int flags)
{
    chan_t *c = &ch[z][cnt[z]++];
    name(c->name);
    c->rx = rx; c->tx = tx; c->tone = (uint16_t)tone; c->flags = (uint8_t)flags;
}
static const uint8_t band[SCOPE_N] = { 5, 7, 6, 8, 5, 22, 34, 19, 6, 8, 5, 7, 9, 6, 5, 8, 20, 30, 18, 7, 5, 7, 15, 38, 52, 35, 14, 6, 8, 5, 7, 6, 9, 7, 5, 7, 5, 8, 26, 41, 24, 7, 6, 5, 8, 6, 7, 5 };
void EXPORT(start)(int zb, int cb)
{
    ui_init(&u);
    /* the same start as src/main.c: the first zone with channels, and no reading the radio can't take yet */
    u.hour = 255;
    u.battery = 78;                                       /* a sample level */
    u.volts = 7930;
    for (int i = 0; i < 2; i++)
        while (store_total() && !cnt[u.zone[i]]) u.zone[i]++;
    if (cnt[u.zone[1]] > 1) u.chan[1] = 1;
    if (zb >= 0 && zb < ZN && cb >= 0 && cb < cnt[zb]) { u.zone[1] = (uint8_t)zb; u.chan[1] = (uint8_t)cb; }
    u.no_channels = !store_total();
}
void EXPORT(press)(int k) { ui_key(&u, k); }
void EXPORT(hold)(int k) { if (u.screen == SC_FM) { u.fm_hold = 1; ui_key(&u, k); u.fm_hold = 0; } }      /* a number key held down */
void EXPORT(seconds)(int s) { u.seconds = (uint16_t)s; }
static uint32_t dice(void) { static uint32_t x = 7; x = x * 1664525u + 1013904223u; return x >> 20; }
void EXPORT(tick)(double ms)                              /* and a pretend band: some signals stay, one comes and goes */
{
    static uint32_t last;
    uint32_t now = (uint32_t)ms;
    for (int i = 0; i < 40; i++) ui_tick(&u, now);        /* the lookups go a little at a time */
    if (u.storm) { u.wx_chan = 6; u.wx_meter = 8; }
    if (u.storm_say == 1 && now - warned > 9000) u.storm_say = 2;
    static uint32_t sent;                                 /* your place goes out, in a moment */
    if (u.mail == MAIL_WAIT) { ui_mail_state(&u, MAIL_GOING); sent = now; }
    if (u.mail == MAIL_GOING && now - sent > 1000) ui_mail_state(&u, MAIL_SENT);
    static const uint16_t air[] = { 885, 917, 944, 971, 989, 1011, 1027, 1045, 1065 };      /* pretend broadcast stations */
    static uint32_t sought;
    if (!u.fm_seek) sought = now;
    else if (now - sought > 700) {
        unsigned k = 0;
        while (k < sizeof air / sizeof *air && air[k] <= u.fm_at) k++;
        u.fm_at = air[k % (sizeof air / sizeof *air)];
        u.fm_seek = 0;
    }
    if (now - last < 300) return;
    last = now;
    if (u.screen == SC_TUNED) {
        if (u.tune_find) ui_tuned(&u, u.tune.rx);
        u.live = 1;
        u.meter = (uint8_t)(7 + dice() % 2);
    }
    u.fm_station = 0;
    for (unsigned k = 0; k < sizeof air / sizeof *air; k++) u.fm_station |= air[k] == u.fm_at;
    u.fm_meter = (uint8_t)(u.fm_station ? 7 + dice() % 2 : 1);
    if (u.screen != SC_SCOPE) return;
    for (int i = 0; i < SCOPE_N; i++) {
        int on = band[i] < 12 || i < 30 || now / 7000 & 1;
        u.scope[i] = (uint8_t)((on ? band[i] : 6) + dice() % 4);
    }
    static int half;
    if (half ^= 1) ui_scope_row(&u); else ui_scope_done(&u);
}
void EXPORT(miss)(int z, int c, double ago, int calls)   /* pretend calls that nobody was there for */
{
    uint32_t now = u.now, touched = u.touched;
    u.touched = 0;
    for (int i = calls; i > 0; i--) { uint32_t end = now - (uint32_t)ago - (uint32_t)(i - 1) * 60000; ui_heard(&u, z, c, end - 5000, end); ui_tick(&u, end + 10000); }
    u.now = now;
    u.touched = touched;
}
#ifdef K5PLUS
void EXPORT(clock)(int day, int sec, int tz)              /* what the website sends this radio, which has no GPS */
{
    u.day = (uint16_t)day; u.utc = (uint32_t)sec; u.utc_at = u.now; u.timed = 1;
    if (tz < ZONES_TIME) u.tz = (uint8_t)tz;
    ui_first_place(&u);
}
#else
int EXPORT(gps)(int c) { return gps_byte(&u, (uint8_t)c); }
int EXPORT(gps_on)(void) { return !u.gps_off; }
#endif
int EXPORT(width)(void) { return SEEN_W; }
void EXPORT(hours)(int h) { u.tz = (uint8_t)ui_zone_from(h); }
int EXPORT(count)(int z) { return cnt[z]; }
void EXPORT(clear)(void) { for (int i = 0; i < ZN; i++) cnt[i] = 0; }
void EXPORT(timeout)(void) { if (u.screen == SC_TX) { u.refused = REF_TIME; u.screen = SC_LOCKED; } }
void EXPORT(receive)(int on, int level)
{
    static uint32_t from;
    if (on && u.screen != SC_RX) from = u.now;
    if (!on && u.screen == SC_RX) ui_heard(&u, u.zone[u.rx_side], u.chan[u.rx_side], from, u.now);
    if (on && u.screen == SC_HOME && !u.no_channels) { u.screen = SC_RX; u.rx_side = u.active; u.scanning = 0; }
    else if (!on && u.screen == SC_RX) u.screen = SC_HOME;
    if (u.screen == SC_RX) u.meter = (uint8_t)level;
}
void EXPORT(scan_step)(void)
{
    int a = u.active;
    if (!u.scanning || u.screen != SC_HOME) return;
    for (int i = 0, n = cnt[u.zone[a]]; i < n; i++) {
        u.chan[a] = (uint8_t)((u.chan[a] + 1) % n);
        if (!(ch[u.zone[a]][u.chan[a]].flags & CH_SKIP)) return;
    }
}
int EXPORT(digits)(void) { return ui_digits(&u); }
void EXPORT(mate)(int lat, int lon, int battery)          /* somebody in your group, by the callsign in the letters, sends where they are */
{
    static ui_t w;
    uint8_t b[16];
    w = u;
    w.me = 0;
    for (int i = 0, end = 0; i < 6; i++) {
        end |= !in[i];
        w.me = w.me * 40 + (end ? 0 : in[i] >= 'A' ? (uint32_t)(in[i] - 'A') + 1 : (uint32_t)(in[i] - '0') + 27);
    }
    w.lat = lat; w.lon = lon; w.battery = (uint8_t)battery; w.gps_fix = 1;
    ui_mail_out(&w, b);
    ui_mail_in(&u, b);
}
int EXPORT(where)(void) { return u.screen; }
uint32_t *EXPORT(draw)(void)
{
    for (int y = 0; y < LCD_H; y += STRIP_H) {
        gfx_strip(y);
        ui_draw(&u);
        for (int i = 0; i < LCD_W * STRIP_H; i++) {
            uint32_t c = gfx_buf[i];
            if (i % LCD_W >= SEEN_W) continue;
            rgba[(y + i / LCD_W) * SEEN_W + i % LCD_W] = 0xFF000000u | (c & 31) * 255 / 31 << 16 | (c >> 5 & 63) * 255 / 63 << 8 | (c >> 11) * 255 / 31;
        }
    }
    return rgba;
}

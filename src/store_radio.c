/* The channels Baofeng's programming software put in the radio, read as they are.
 * 1,000 records of 32 bytes from address 0: ten zones of 100. Zone names are at 0xA200.
 * Kraken's own settings (locks, colors, where you were) go in the 4 KB at 0xC000, which neither of
 * Baofeng's firmware files uses, and only if it is blank: a line is added each time something changes,
 * and it is wiped only when it is full.
 *
 * Baofeng keeps its own settings at 0x8000 and 0x9000 as running logs: a row of bits says how many
 * records have been used, and each record ends in a checksum. Kraken reads those and never writes them. */
#include "store.h"
#include "board.h"
#include "rf.h"
#include "angle.h"
#include "ui.h"

static uint32_t used[32], locked[32];
static uint8_t counts[10];
static char names[10][NAME_LEN + 1];

static int bit(const uint32_t *m, int i) { return (int)(m[i >> 5] >> (i & 31) & 1); }

static uint32_t bcd(const uint8_t *p)                     /* eight digits, lowest pair first, in 10 Hz */
{
    uint32_t v = 0;
    for (int i = 3; i >= 0; i--) {
        if ((p[i] & 15) > 9 || p[i] >> 4 > 9) return 0;
        v = v * 100 + (uint32_t)((p[i] >> 4) * 10 + (p[i] & 15));
    }
    return v;
}

static int text(char *d, const uint8_t *s, int n)
{
    int e = 0;
    for (int i = 0; i < n; i++) {
        if (s[i] == 0 || s[i] == 0xFF) break;
        d[i] = s[i] >= 32 && s[i] < 127 ? (char)s[i] : '?';
        if (d[i] != ' ') e = i + 1;
    }
    d[e] = 0;
    return e;
}

static int tidy(int i, chan_t *c)
{
    uint8_t b[32];
    nor_read((uint32_t)i * 32, b, 32);
    c->rx = bcd(b);
    if (b[0] == 0xFF || c->rx < 1800000 || c->rx > 66000000) return 0;
    c->tx = b[4] == 0xFF ? 0 : bcd(b + 4);
    c->rx_tone = (uint16_t)(b[8] | b[9] << 8);
    c->tone = (uint16_t)(b[10] | b[11] << 8);
    if (c->rx_tone == 0xFFFF || c->rx_tone > 2600) c->rx_tone = 0;
    if (c->rx_tone && c->rx_tone < 0x258 && !dcs_word(c->rx_tone)) c->rx_tone = 0;
    if (c->tone == 0xFFFF || c->tone > 2600) c->tone = 0;
    c->flags = 0;
    if (c->rx >= 10800000 && c->rx < 13600000) c->flags |= CH_AM;
    if ((b[14] & 3) == 1) c->flags |= CH_LOW;
    if ((b[14] & 3) >= 2) c->flags |= CH_MID;
    if (b[15] & 0x40) c->flags |= CH_NARROW;              /* 1 is narrow, whatever CHIRP's field name says */
    if (!(b[15] & 0x04)) c->flags |= CH_SKIP;
    if (bit(locked, i)) c->flags |= CH_LISTEN;
    if (!text(c->name, b + 20, NAME_LEN)) {               /* no name: use its number */
        char *p = c->name;
        *p++ = 'C'; *p++ = 'H'; *p++ = ' ';
        int n = i + 1;
        if (n >= 1000) *p++ = '1';
        *p++ = (char)('0' + n / 100 % 10);
        *p++ = (char)('0' + n / 10 % 10);
        *p++ = (char)('0' + n % 10);
        *p = 0;
    }
    return 1;
}

int store_load(void)
{
    uint8_t b[16];
    chan_t c;
    int total = 0;
    for (int z = 0; z < 10; z++) {
        for (int k = 0; k < 100; k++) {
            int i = z * 100 + k;
            if (!tidy(i, &c)) continue;
            used[i >> 5] |= 1u << (i & 31);
            counts[z]++;
            total++;
        }
        board_service();
        nor_read(0xA200 + (uint32_t)z * 16, b, 16);
        if (!text(names[z], b, NAME_LEN)) {
            names[z][0] = 'Z'; names[z][1] = 'O'; names[z][2] = 'N'; names[z][3] = 'E'; names[z][4] = ' ';
            names[z][5] = z == 9 ? '1' : (char)('1' + z);
            names[z][6] = z == 9 ? '0' : 0;
            names[z][7] = 0;
        }
    }
    return total;
}

static int find(int z, int n)                             /* the nth filled place in a zone */
{
    for (int i = z * 100; i < z * 100 + 100; i++)
        if (bit(used, i) && !n--) return i;
    return -1;
}

int store_zones(void) { return 10; }
const char *store_zone_name(int z) { return names[z]; }
int store_count(int z) { return counts[z]; }
int store_total(void) { int t = 0; for (int z = 0; z < 10; z++) t += counts[z]; return t; }

void store_get(int z, int n, chan_t *c)
{
    int i = find(z, n);
    if (i >= 0 && tidy(i, c)) return;
    c->rx = c->tx = 0;
    c->tone = c->rx_tone = 0;
    c->flags = CH_LISTEN;
    c->name[0] = 'E'; c->name[1] = 'm'; c->name[2] = 'p'; c->name[3] = 't'; c->name[4] = 'y'; c->name[5] = 0;
}

void store_set_lock(int z, int n, int on)
{
    int i = find(z, n);
    if (i < 0) return;
    if (on) locked[i >> 5] |= 1u << (i & 31);
    else locked[i >> 5] &= ~(1u << (i & 31));
}

/* ---- Baofeng's settings ---- */

uint32_t store_baofeng(uint32_t a)
{
#ifdef K5PLUS
    (void)a;
    return 0;                                             /* this radio keeps other things there */
#else
    int size = a == 0x8000 ? 0x42 : 0x60, most = a == 0x8000 ? 61 : 42, i = 0;
    uint8_t b[16];
    uint16_t c = 0;
    nor_read(a, b, 8);
    while (i < most && !(b[i >> 3] >> (i & 7) & 1)) i++;
    if (i == most) return 0;
    a += 16 + (uint32_t)(i * size);
    for (int k = 0; k < size - 2; k++) {
        if (!(k & 15)) nor_read(a + (uint32_t)k, b, 16);
        c ^= (uint16_t)(b[k & 15] << 8);
        for (int j = 0; j < 8; j++) c = (uint16_t)(c & 0x8000 ? c << 1 ^ 0x1021 : c << 1);
    }
    nor_read(a + (uint32_t)size - 2, b, 2);
    return c == (b[0] | b[1] << 8) ? a : 0;
#endif
}

/* ---- Kraken's own settings ---- */

#ifdef K5PLUS
#define LOG 0x1EF000                                      /* a block of Kraken's own: whatever was there may go */
#define APART 0
#else
#define LOG 0xC000
#define APART 100
#endif
#define LINE 160
#define LINES 25

typedef struct {
    uint8_t mark, theme, active, zone[2], chan[2], gps_off, tz, h24, single, squelch, storm, wx_flip, light, wake;         /* light: when to dim and when to go dark, one more than each row */          /* tz: one more than the row; 0 = never chosen */
    uint32_t locked[32];
    uint32_t check[2];
    int32_t lat, lon;                                     /* the last place GPS gave, to about ten miles */
} line_t;

static line_t kept;
static int at = -1;                                       /* the line in use; -1 = none yet, -2 = the gap is not ours */

static uint32_t sum(const line_t *l)
{
    const uint8_t *p = (const uint8_t *)l;
    uint32_t v = 0x4B52414B;
    for (unsigned i = 0; i < sizeof *l - 16; i++) v = (v << 5 | v >> 27) ^ p[i];
    return v;
}

static int blank(uint32_t a, int n)
{
    uint8_t b[32];
    for (; n > 0; n -= 32, a += 32) {
        nor_read(a, b, 32);
        for (int i = 0; i < 32; i++) if (b[i] != 0xFF) return 0;
    }
    return 1;
}

void store_recall(ui_t *u)
{
    line_t l;
    int first = 1;
    for (int i = 0; i < LINES; i++) {
        nor_read(LOG + (uint32_t)i * LINE, &l, sizeof l);
        if (l.mark == 'K' && l.check[0] == sum(&l)) { kept = l; at = i; first = 0; }
    }
    uint32_t was = store_baofeng(0x9000);
    uint8_t z = 255;
    if (was) nor_read(was + 0x3B, &z, 1);                 /* the time zone set in Baofeng's menu or software */
    u->tz = (uint8_t)ui_zone_from(z > 24 ? 99 : z - 12);
#ifdef K5PLUS
    u->tz = 1;                                            /* US Central, until it is chosen or the website sends it */
#endif
    if (was) { nor_read(was, &z, 1); if (z && z < 10) u->squelch = z; }   /* and the squelch level */
#ifndef K5PLUS
    if (first && !blank(LOG, 4096)) at = -2;
#endif
    if (first) return;
    for (int i = 0; i < 32; i++) locked[i] = kept.locked[i];
    if (kept.theme < THEMES) u->theme = u->saved_theme = kept.theme;
    u->gps_off = kept.gps_off == 1;
    u->h24 = kept.h24 == 1;
    u->single = kept.single == 1;
    if (kept.storm < 3) u->storm = kept.storm;
    if ((kept.light & 15) && (kept.light & 15) <= DIM_N) u->dim = (uint8_t)((kept.light & 15) - 1);
    if (kept.light >> 4 && kept.light >> 4 <= DARK_N) u->dark = (uint8_t)((kept.light >> 4) - 1);
    if (kept.wake == 1 || kept.wake == 2) u->wake = (uint8_t)(kept.wake - 1);
    if (kept.wx_flip < 3) u->wx_flip = kept.wx_flip;
    if (kept.lat || kept.lon) { u->lat = kept.lat; u->lon = kept.lon; u->placed = 1; }
    if (kept.squelch && kept.squelch < 10) u->squelch = kept.squelch;
    if (kept.tz && kept.tz <= ZONES_TIME) u->tz = (uint8_t)(kept.tz - 1);
    if (kept.active < 2) u->active = kept.active;
    for (int i = 0; i < 2; i++)
        if (kept.zone[i] < 10 && kept.chan[i] < counts[kept.zone[i]]) { u->zone[i] = kept.zone[i]; u->chan[i] = kept.chan[i]; }
}

/* Saves if anything changed. */
void store_keep(const ui_t *u)
{
    line_t l;
    uint8_t *p = (uint8_t *)&l;
    int same = at >= 0;
    if (at == -2) return;
    for (unsigned i = 0; i < sizeof l; i++) p[i] = 0;
    l.mark = 'K';
    l.theme = u->saved_theme;
    l.active = u->active;
    l.gps_off = u->gps_off;
    l.tz = (uint8_t)(u->tz + 1);
    l.h24 = u->h24;
    l.single = u->single;
    l.squelch = u->squelch;
    l.storm = u->storm;
    l.wx_flip = u->wx_flip;
    l.light = (uint8_t)((u->dim + 1) | (u->dark + 1) << 4);
    l.wake = (uint8_t)(u->wake + 1);
    l.lat = kept.lat;
    l.lon = kept.lon;
    if (u->placed && ((!l.lat && !l.lon) || apart(l.lat, l.lon, u->lat, u->lon, 0) > APART)) { l.lat = u->lat; l.lon = u->lon; }
    for (int i = 0; i < 2; i++) { l.zone[i] = u->zone[i]; l.chan[i] = u->chan[i]; }
    for (int i = 0; i < 32; i++) l.locked[i] = locked[i];
    l.check[0] = sum(&l);
    for (unsigned i = 0; i < sizeof l; i++) same &= p[i] == ((const uint8_t *)&kept)[i];
    if (same) return;
    int next = at + 1;
    while (next < LINES && !blank(LOG + (uint32_t)next * LINE, LINE)) next++;
    if (next >= LINES) {
        if (!nor_erase(LOG)) { at = -2; return; }
        next = 0;
    }
    if (nor_program(LOG + (uint32_t)next * LINE, &l, sizeof l)) kept = l;
    at = next;
}

void store_forget(void)                                   /* before the channels are read again */
{
    for (int i = 0; i < 32; i++) used[i] = locked[i] = 0;
    for (int i = 0; i < 10; i++) counts[i] = 0;
    at = -1;
}

#include "atlas.h"
#include "angle.h"
#include "board.h"

uint16_t atlas_day, atlas_counties, atlas_reps, atlas_sats;
void (*atlas_idle)(void);
static void idle(void) { if (atlas_idle) atlas_idle(); }
static uint32_t at_county, at_rep, at_sat;
#ifdef K5PLUS
uint8_t atlas_places;
static uint32_t at_place;
#endif

static uint32_t le(const uint8_t *p, int n) { uint32_t v = 0; while (n--) v = v << 8 | p[n]; return v; }
static int32_t s24(const uint8_t *p) { return (int32_t)(le(p, 3) << 8) >> 8; }

int atlas_open(void)
{
    static const char magic[8] = "KRAKATL1";
    uint8_t h[40];
#ifdef K5PLUS
    atlas_places = 0;
#endif
    atlas_counties = atlas_reps = atlas_sats = 0;
    near_n = near_busy = county_busy = 0;
    nor_read(ATLAS, h, sizeof h);
    for (int i = 0; i < 8; i++) if (h[i] != (uint8_t)magic[i]) return 0;
    if (le(h + 32, 4) > ATLAS_END - ATLAS) return 0;
    atlas_day = (uint16_t)le(h + 8, 2);
    atlas_counties = (uint16_t)le(h + 10, 2);
    at_county = ATLAS + le(h + 12, 4);
    atlas_reps = (uint16_t)le(h + 16, 2);
    atlas_sats = (uint16_t)le(h + 18, 2);
    at_rep = ATLAS + le(h + 20, 4);
    at_sat = ATLAS + le(h + 24, 4);
#ifdef K5PLUS
    atlas_places = h[36] > 8 ? 0 : h[36];
    at_place = ATLAS + le(h + 28, 4);
#endif
    return 1;
}

#ifdef K5PLUS
void atlas_place(int i, char *name, int32_t *lat, int32_t *lon)
{
    uint8_t b[20];
    nor_read(at_place + (uint32_t)i * 32, b, 20);
    for (int k = 0; k < 12; k++) name[k] = (char)b[k];
    name[12] = 0;
    *lat = (int32_t)le(b + 12, 4);
    *lon = (int32_t)le(b + 16, 4);
}
#endif

static void unpack(const uint8_t *b, rep_t *r)
{
    r->lat = s24(b);
    r->lon = s24(b + 3);
    r->rx = le(b + 6, 4);
    r->tx = r->rx + (uint32_t)((int32_t)(int16_t)le(b + 10, 2) * 250);
    r->tone = (uint16_t)le(b + 12, 2);
    r->rx_tone = (uint16_t)le(b + 14, 2);
    for (int i = 0; i < 6; i++) r->call[i] = (char)b[16 + i];
    for (int i = 0; i < 10; i++) r->town[i] = (char)b[22 + i];
    r->call[6] = r->town[10] = 0;
}

void atlas_rep(int i, rep_t *r)
{
    uint8_t b[32];
    nor_read(at_rep + (uint32_t)i * 32, b, 32);
    unpack(b, r);
}

void atlas_sat(int i, void *out, int n) { nor_read(at_sat + (uint32_t)i * 96, out, n); }

/* ---- the closest repeaters. They are stored from south to north. ---- */

#define REACH 15000                                       /* a degree and a half, about 100 miles */
near_t near[NEAR_N];
uint8_t near_n, near_busy;
static struct { int32_t lat, lon; uint16_t at; near_t best[NEAR_N]; uint8_t n; } seek;

void near_find(int32_t lat, int32_t lon)
{
    int lo = 0, hi = atlas_reps;
    uint8_t b[3];
    while (lo < hi) {
        int m = (lo + hi) / 2;
        nor_read(at_rep + (uint32_t)m * 32, b, 3);
        if (s24(b) < lat - REACH) lo = m + 1;
        else hi = m;
    }
    seek.lat = lat;
    seek.lon = lon;
    seek.at = (uint16_t)lo;
    seek.n = 0;
    near_busy = 1;
}

void near_work(void)
{
    if (!near_busy) return;
    uint8_t b[4 * 32];
    int n = atlas_reps - seek.at;
    if (n > 16) n = 16;
    for (int k = 0; k < n; k++, seek.at++) {
        int i = k & 3;
        idle();
        if (!i) { nor_read(at_rep + (uint32_t)seek.at * 32, b, sizeof b); idle(); }
        rep_t r;
        int way;
        unpack(b + i * 32, &r);
        if (r.lat > seek.lat + REACH) { n = 0; break; }
        if (r.lon - seek.lon > 3 * REACH || seek.lon - r.lon > 3 * REACH) continue;
        uint32_t d = apart(seek.lat, seek.lon, r.lat, r.lon, &way);
        if (d > 1000 || (seek.n == NEAR_N && d >= seek.best[NEAR_N - 1].tenths)) continue;
        int at = seek.n < NEAR_N ? seek.n++ : NEAR_N - 1;
        for (; at > 0 && seek.best[at - 1].tenths > d; at--) seek.best[at] = seek.best[at - 1];
        seek.best[at].id = seek.at;
        seek.best[at].tenths = (uint16_t)d;
        seek.best[at].bearing = (int16_t)way;
    }
    if (n > 0) return;
    for (int i = 0; i < seek.n; i++) near[i] = seek.best[i];
    near_n = seek.n;
    near_busy = 0;
}

/* ---- which county. Outlines are in steps of 0.0359 by 0.0086 degrees; here each step is 64. ---- */

uint32_t county[5];
uint8_t county_busy;
static struct { int32_t x[5], y[5]; uint32_t got[5]; uint16_t at; } hunt;

void county_find(int32_t lat, int32_t lon)
{
    static const int16_t dx[5] = { 0, 64, -64, 0, 0 }, dy[5] = { 0, 0, 0, 220, -220 };
    int32_t x = (int32_t)((int64_t)(lon + 1791366) * 11685 >> 16), y = (int32_t)((int64_t)(lat + 143739) * 48922 >> 16);
    for (int i = 0; i < 5; i++) { hunt.x[i] = x + dx[i]; hunt.y[i] = y + dy[i]; hunt.got[i] = 0; }
    hunt.at = 0;
    county_busy = atlas_counties != 0;
}

static struct { uint32_t a; uint8_t b[64], i; } rd;       /* reads the outline a piece at a time */
static uint8_t byte(void)
{
    if (rd.i == sizeof rd.b) { idle(); nor_read(rd.a, rd.b, sizeof rd.b); rd.a += sizeof rd.b; rd.i = 0; }
    return rd.b[rd.i++];
}
static int word(void) { int v = byte(); return v | byte() << 8; }
static void open_at(uint32_t a) { rd.a = a; rd.i = sizeof rd.b; }

static int inside(uint32_t a)                             /* a bit for each of the five points */
{
    int in = 0;
    open_at(a);
    for (int n = byte(); n; n--) byte();                  /* its name */
    for (int n; (n = word()) != 0;) {
        int32_t x = word() * 64, y = word() * 64;
        while (--n > 0) {
            if (!(n & 3)) idle();
            int dx = (int8_t)byte(), dy = (int8_t)byte();
            if (dx == -128) { dx = (int16_t)word(); dy = (int16_t)word(); }
            int32_t x2 = x + dx * 64, y2 = y + dy * 64;
            for (int i = 0; i < 5; i++) {
                int32_t px = hunt.x[i], py = hunt.y[i];
                if ((y > py) == (y2 > py)) continue;      /* crosses a line going east from the point? */
                int64_t c = (int64_t)(px - x) * (y2 - y) - (int64_t)(x2 - x) * (py - y);
                if (y2 > y ? c < 0 : c > 0) in ^= 1 << i;
            }
            x = x2;
            y = y2;
        }
    }
    return in;
}

void county_work(void)
{
    if (!county_busy) return;
    uint8_t b[8 * 16];
    int n = atlas_counties - hunt.at;
    if (n > 8) n = 8;
    idle();
    if (n > 0) nor_read(at_county + hunt.at * 16u, b, n * 16);
    idle();
    for (int k = 0; k < n; k++, hunt.at++) {
        const uint8_t *p = b + k * 16;
        int32_t x = hunt.x[0], y = hunt.y[0];
        if (x < (int32_t)le(p + 4, 2) * 64 - 64 || y < (int32_t)le(p + 6, 2) * 64 - 220 || x > (int32_t)le(p + 8, 2) * 64 + 64 || y > (int32_t)le(p + 10, 2) * 64 + 220) continue;
        int in = inside(ATLAS + le(p + 12, 4));
        for (int i = 0; i < 5; i++) if (in >> i & 1) hunt.got[i] = le(p, 3);
    }
    if (n > 0) return;
    for (int i = 0; i < 5; i++) county[i] = hunt.got[i];
    county_busy = 0;
}

static const char states[] = "  ALAK  AZARCA  COCTDEDCFLGA  HIIDILINIAKSKYLAMEMDMAMIMNMSMOMTNENVNHNJNMNYNCNDOHOKORPA  RISCSDTNTXUTVTVA  WAWVWIWY  ";

const char *state_name(int f)
{
    static char s[3];
    s[0] = s[1] = 0;
    if (f == 72) { s[0] = 'P'; s[1] = 'R'; }
    else if (f > 0 && f < 57 && states[f * 2] != ' ') { s[0] = states[f * 2]; s[1] = states[f * 2 + 1]; }
    return s;
}

int county_name(uint32_t fips, char *out, int n)
{
    int lo = 0, hi = atlas_counties, k = 0;
    uint8_t b[16];
    *out = 0;
    while (lo < hi) {
        int m = (lo + hi) / 2;
        nor_read(at_county + (uint32_t)m * 16, b, 16);
        uint32_t f = le(b, 3);
        if (f < fips) lo = m + 1;
        else if (f > fips) hi = m;
        else {
            uint8_t t[33];
            nor_read(ATLAS + le(b + 12, 4), t, sizeof t);
            for (; k < t[0] && k < 32 && k < n - 5; k++) out[k] = (char)t[k + 1];
            const char *s = state_name((int)(fips / 1000));
            if (*s) { out[k++] = ','; out[k++] = ' '; out[k++] = s[0]; out[k++] = s[1]; }
            out[k] = 0;
            return 1;
        }
    }
    return 0;
}

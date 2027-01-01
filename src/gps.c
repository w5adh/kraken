#include "gps.h"

static uint32_t digits(const char *s, int n)              /* n digits; 0xFFFFFFFF if they aren't */
{
    uint32_t v = 0;
    while (n--) {
        if (*s < '0' || *s > '9') return 0xFFFFFFFF;
        v = v * 10 + (uint32_t)(*s++ - '0');
    }
    return v;
}

/* A decimal number as a whole count of its last place: fixed("12.34", 1) = 123. */
static int32_t fixed(const char *s, int places)
{
    int32_t v = 0;
    int neg = *s == '-', dot = 0, n = 0;
    if (neg) s++;
    for (; *s && n < 9; s++) {
        if (*s == '.' && !dot) { dot = 1; continue; }
        if (*s < '0' || *s > '9') return 0;
        if (dot && !places) break;
        if (dot) places--;
        v = v * 10 + (*s - '0');
        n++;
    }
    while (places-- > 0 && n++ < 9) v *= 10;
    return neg ? -v : v;
}

/* 3506.1234 N is 35 degrees 6.1234 minutes; the result is in ten-thousandths of a degree. */
static int place(const char *s, char side, char minus, int wide, uint32_t most, int32_t *out)
{
    uint32_t d = digits(s, wide), m;
    if (d == 0xFFFFFFFF || d > most || digits(s + wide, 2) > 59 || s[wide + 2] != '.') return 0;      /* two lost digits can slip past the checksum */
    m = (uint32_t)fixed(s + wide, 4);
    if (m >= 600000) return 0;
    *out = (int32_t)(d * 10000 + m / 60);
    if (side == minus) *out = -*out;
    return 1;
}

static uint32_t days(uint32_t d, uint32_t m, uint32_t y)  /* since January 1, 2000; y = 0 to 99 */
{
    static const uint16_t before[12] = { 0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334 };
    return y * 365 + (y + 3) / 4 + before[m - 1] + (m > 2 && !(y & 3)) + d - 1;
}

static void set_time(ui_t *u, const char *s)
{
    uint32_t h = digits(s, 2), m = digits(s + 2, 2), c = digits(s + 4, 2);
    if (h > 23 || m > 59 || c > 60) return;
    u->utc = h * 3600 + m * 60 + c;
    u->utc_at = u->now;
    u->timed = 1;
}

static int message(ui_t *u, char *s, int n)
{
    char *f[16];
    int k = 1;
    f[0] = s;
    for (int i = 0; i < n; i++) if (s[i] == ',') { s[i] = 0; if (k < 16) f[k++] = s + i + 1; }
    if (s[0] != 'G' && s[0] != 'B') return 1;
    const char *id = s + 2;
    int32_t a, o;
    if (id[0] == 'G' && id[1] == 'G' && id[2] == 'A' && k >= 10) {
        uint32_t sats = digits(f[7], f[7][1] ? 2 : 1);
        u->sats = sats < 100 ? (uint8_t)sats : 0;
        u->gps_heard = u->now | 1;
        if (*f[6] < '1' || *f[6] > '5') { u->gps_fix = 0; return 2; }
        if (!place(f[2], *f[3], 'S', 2, 89, &a) || !place(f[4], *f[5], 'W', 3, 179, &o)) return 2;
        u->lat = a;
        u->lon = o;
        a = fixed(f[9], 1) / 10;
        u->alt_ft = (int16_t)((a < -500 ? -500 : a > 9900 ? 9900 : a) * 3281 / 1000);
        u->gps_fix = 1;
        u->fixed_at = u->now;
        set_time(u, f[1]);
        return 2;
    }
    if (id[0] == 'R' && id[1] == 'M' && id[2] == 'C' && k >= 10) {
        uint32_t d = digits(f[9], 2), m = digits(f[9] + 2, 2), y = digits(f[9] + 4, 2);
        u->gps_heard = u->now | 1;
        if (*f[2] != 'A') return 2;
        set_time(u, f[1]);
        if (d >= 1 && d <= 31 && m >= 1 && m <= 12 && y >= 26 && y < 100) u->day = (uint16_t)days(d, m, y);
        u->heading = -1;                                  /* a direction means nothing while standing still */
        if (fixed(f[7], 1) >= 20 && *f[8]) u->heading = (int16_t)((uint32_t)fixed(f[8], 0) % 360);
        return 2;
    }
    return 1;
}

static int hex(char c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1; }

int gps_byte(ui_t *u, uint8_t c)
{
    static char s[100];
    static uint8_t n, on;
    if (c == '$') { n = 0; on = 1; return 0; }
    if (!on) return 0;
    if (c != '\r' && c != '\n') {
        if (n >= sizeof s - 1 || c < 32 || c > 126) on = 0;
        else s[n++] = (char)c;
        return 0;
    }
    on = 0;
    if (n < 9 || s[n - 3] != '*') return 0;
    uint8_t x = 0;
    for (int i = 0; i < n - 3; i++) x ^= (uint8_t)s[i];
    if (hex(s[n - 2]) != x >> 4 || hex(s[n - 1]) != (x & 15)) return 0;
    n = (uint8_t)(n - 3);
    s[n] = 0;
    return message(u, s, n);
}

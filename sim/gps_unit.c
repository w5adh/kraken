/* Feeds the GPS reader good, damaged and random messages, and checks the clock against the C library. */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "gfx.h"
#include "gps.h"
#define MUST(x) do { if (!(x)) { printf("FAILED line %d: %s\n", __LINE__, #x); return 1; } } while (0)

void nor_read(uint32_t a, void *o, int n) { (void)a; memset(o, 255, (size_t)n); }
int store_zones(void) { return 1; }
const char *store_zone_name(int z) { (void)z; return "Z"; }
int store_count(int z) { (void)z; return 1; }
int store_total(void) { return 1; }
void store_get(int z, int i, chan_t *c) { (void)z; (void)i; memset(c, 0, sizeof *c); strcpy(c->name, "ONE"); }
void store_set_lock(int z, int i, int l) { (void)z; (void)i; (void)l; }
int store_write(int z, int i, const chan_t *c0) { (void)z; (void)i; (void)c0; return -1; }

static ui_t u;
static int say(const char *s, int bad)
{
    char b[300];
    uint8_t x = 0;
    int r = 0;
    for (const char *p = s; *p; p++) x ^= (uint8_t)*p;
    sprintf(b, "$%s*%02X\r\n", s, (unsigned)(x ^ bad));
    for (char *p = b; *p; p++) r |= gps_byte(&u, (uint8_t)*p);
    return r;
}

int main(void)
{
    char b[200];
    ui_init(&u);
    u.tz = 1;
    ui_tick(&u, 1000);
    MUST(u.hour > 23 || !u.timed);
    MUST(say("GNGGA,,,,,,0,00,25.5,,,,,,", 0) == 2 && !u.gps_fix && !u.timed);
    MUST(say("GNRMC,235959.000,V,,,,,,,311226,,,N", 0) == 2 && !u.timed);
    MUST(say("GNGGA,003000.000,3508.2540,N,09739.5120,W,1,09,1.1,372.5,M,-26.0,M,,", 1) == 0 && !u.gps_fix);
    MUST(say("GNGGA,003000.000,3508.2540,N,09739.5120,W,1,09,1.1,372.5,M,-26.0,M,,", 0) == 2);
    MUST(u.gps_fix && u.sats == 9 && u.lat == 351375 && u.lon == -976585 && u.alt_ft == 1220);
    MUST(say("GNRMC,003000.000,A,3508.2540,N,09739.5120,W,12.40,43.20,010127,,,A", 0) == 2 && u.heading == 43);
    u.hour = 255; ui_tick(&u, 1000);
    MUST(u.hour == 18 && u.minute == 30);
    MUST(say("GNRMC,003000.000,A,3508.2540,S,00139.5120,E,0.10,,010127,,,A", 0) == 2 && u.heading == -1);
    MUST(say("GNGGA,003000.000,3508.2540,S,00139.5120,E,1,12,1.1,-12.5,M,-26.0,M,,", 0) == 2 && u.lat == -351375 && u.lon == 16585 && u.alt_ft == -39);
    MUST(say("GPGSV,3,1,12,01,40,083,46", 0) == 1);
    ui_tick(&u, 1000); ui_tick(&u, 12000);
    MUST(!u.gps_fix);

    /* every hour from 2026 to 2060, in every US zone, against the C library */
    static const char *tz[7] = { "EST5EDT,M3.2.0,M11.1.0", "CST6CDT,M3.2.0,M11.1.0", "MST7MDT,M3.2.0,M11.1.0", "PST8PDT,M3.2.0,M11.1.0", "AKST9AKDT,M3.2.0,M11.1.0", "MST7", "HST10" };
    uint32_t now = 20000;
    long n = 0;
    for (int z = 0; z < 7; z++) {
        setenv("TZ", tz[z], 1);
        tzset();
        for (time_t t = 1767225600; t < 2840140800; t += 3600 - (n % 7 == 0)) {
            struct tm g, l;
            gmtime_r(&t, &g);
            localtime_r(&t, &l);
            u.tz = (uint8_t)z;
            u.now = now;
            sprintf(b, "GNRMC,%02d%02d%02d.000,A,3508.2540,N,09739.5120,W,0.1,,%02d%02d%02d,,,A", g.tm_hour, g.tm_min, g.tm_sec, g.tm_mday, g.tm_mon + 1, g.tm_year % 100);
            say(b, 0);
            now += 1000;
            ui_tick(&u, now - 1000 + 1000);
            time_t t1 = t + 1;
            localtime_r(&t1, &l);
            if (u.hour != l.tm_hour || u.minute != l.tm_min || u.second != l.tm_sec) { printf("FAILED: zone %d %s clock %d:%02d:%02d, should be %d:%02d:%02d\n", z, b, u.hour, u.minute, u.second, l.tm_hour, l.tm_min, l.tm_sec); return 1; }
            n++;
        }
    }
    /* the clock alone across a daylight change, with no GPS after it was set */
    setenv("TZ", tz[1], 1); tzset();
    u.tz = 1; u.now = now;
    say("GNRMC,060000.000,A,3508.2540,N,09739.5120,W,0.1,,140327,,,A", 0);       /* midnight, March 14, 2027 */
    ui_tick(&u, now + 4 * 3600000u);
    MUST(u.hour == 5);

    /* five million damaged or random bytes: no crash, and no wild values */
    srand(3);
    for (long i = 0; i < 300000; i++) {
        strcpy(b, i & 1 ? "GNGGA,003000.000,3508.2540,N,09739.5120,W,1,09,1.1,372.5,M,-26.0,M,," : "GNRMC,003000.000,A,3508.2540,N,09739.5120,W,12.40,43.20,010127,,,A");
        int len = (int)strlen(b);
        for (int k = rand() % 6; k > 0; k--) b[rand() % len] = (char)("0123456789,.-AZ"[rand() % 15]);
        if (rand() % 9 == 0) b[rand() % len] = 0;
        say(b, rand() % 20 == 0);
        for (int k = rand() % 30; k > 0; k--) gps_byte(&u, (uint8_t)rand());
        now += 300;
        ui_tick(&u, now);
        MUST(u.lat >= -900000 && u.lat <= 900000 && u.lon >= -1800000 && u.lon <= 1800000 && u.sats < 100 && u.heading >= -1 && u.heading < 360 && u.hour < 24 && u.minute < 60);
        if (i % 500 == 0) { u.screen = SC_GPS; for (int y = 0; y < LCD_H; y += STRIP_H) { gfx_strip(y); ui_draw(&u); } }
    }
    printf("GPS reader: right place, height, direction; clock matched the C library at %ld moments to 2059; damaged messages did no harm\n", n);
    return 0;
}

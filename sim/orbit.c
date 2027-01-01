/* Checks the radio's satellite sums against full SGP4, and every pass it finds against a search second by second. */
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "atlas.h"
#include "orbit.h"
uint16_t atlas_sats;
void (*atlas_idle)(void);
static sat_t s[8];
void atlas_sat(int i, void *o, int n) { memcpy(o, &s[i], (size_t)n); }
int main(int argc, char **argv)
{
    FILE *f = fopen("build/sim/sats.bin", "rb"), *g = fopen("build/sim/sats.txt", "r");
    assert(sizeof(sat_t) == 96);
    atlas_sats = (uint16_t)fread(s, 96, 8, f);
    int i;
    uint32_t t;
    if (argc > 1) {                                       /* the next passes after a moment, for sim/sats.py */
        t = (uint32_t)atoi(argv[1]);
        int32_t la = argc > 4 ? atoi(argv[3]) : 351375, lo = argc > 4 ? atoi(argv[4]) : -976585;
        pass_forget();
        while (pass_work(t, la, lo)) { }
        for (i = 0; i < pass_n; i++) {
            const sat_t *q = &s[pass_order[i]];
            const pass_t *p = &pass[pass_order[i]];
            uint32_t m = argc > 2 ? (uint32_t)atoi(argv[2]) : (p->aos + p->los) / 2 - 100;
            printf("%.8s %u %u %d %u %d %u %u\n", q->name, p->aos, p->los, p->peak, m, sat_speed(q, m, la, lo), q->rx, q->tx);
        }
        return 0;
    }
    double x, y, z, worst[8][3] = { { 0 } };
    while (fscanf(g, "%d %u %lf %lf %lf", &i, &t, &x, &y, &z) == 5) {
        vec_t v = sat_at(&s[i], t);
        const double k = 6378.135 / (1 << 28);
        double e = sqrt(pow(v.x * k - x, 2) + pow(v.y * k - y, 2) + pow(v.z * k - z, 2)), d = (t - s[i].epoch) / 86400.0;
        int b = d < 3 ? 0 : d < 7 ? 1 : 2;
        if (e > worst[i][b]) worst[i][b] = e;
    }
    for (i = 0; i < atlas_sats; i++) { printf("  %-8.8s off by at most %.1f km in 3 days, %.1f in 7, %.1f in 15\n", s[i].name, worst[i][0], worst[i][1], worst[i][2]); assert(worst[i][1] < 40); }
    int32_t lat = 351376, lon = -976585;
    vec_t p = place_at(lat, lon);
    double r = sqrt((double)p.x * p.x + (double)p.y * p.y + (double)p.z * p.z) / (1 << 28);
    assert(fabs(r * 6378.137 - 6371.1) < 1);
    look_t over = sat_look((vec_t){ p.x + p.x / 16, p.y + p.y / 16, p.z + p.z / 16 }, lat, lon);
    assert(over.el > 8970);
    vec_t sun = sun_at(852076800 - 86400 * 0 + 64800);    /* January 1, 2027, 18:00 UTC: nearly south, 32 degrees up at 35 N */
    look_t h = sat_look((vec_t){ sun.x * 7, sun.y * 7, sun.z * 7 }, lat, lon);
    printf("  sun at noon: %.1f up, bearing %.0f\n", h.el / 100.0, h.az / 100.0);
    uint32_t now = s[0].epoch + 86400 * 2;
    int n = 0, work = 0;
    for (int day = 0; day < 12; day++, now += 40000) {
        pass_forget();
        while (pass_work(now, lat, lon)) work++;
        for (i = 0; i < pass_n; i++) {
            uint32_t a = 0, b = 0;
            int peak = -1;
            for (t = now - 1200; t < now + 172800; t++) {             /* the plain way */
                int el = sat_look(sat_at(&s[i], t), lat, lon).el;
                if (el >= 0) { if (!a) { a = t; peak = -1; } if (el > peak) peak = el; b = t; }
                else if (a) { if (peak >= 500 && b >= now) break; a = 0; }
            }
            assert(pass[i].aos == a || (a < now && pass[i].aos <= now));
            assert((int)(pass[i].los - b) <= 1 && (int)(b - pass[i].los) <= 1 && abs(pass[i].peak - (peak + 50) / 100) <= 1);
            n++;
            if (!day) printf("  %-8.8s rises in %u min at %d, %d high, sets %u s later at %d\n", s[i].name, (pass[i].aos - now) / 60, pass[i].az_up, pass[i].peak, pass[i].los - pass[i].aos, pass[i].az_down);
        }
        for (i = 1; i < pass_n; i++) assert(pass[pass_order[i]].aos >= pass[pass_order[i - 1]].aos);
    }
    printf("satellites: %d passes all right, %d positions worked out for each search of four\n", n, work / 12);
    return 0;
}

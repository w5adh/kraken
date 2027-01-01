/* Checks the map lookups, the angles and the weather code reader on the PC. */
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "angle.h"
#include "atlas.h"
#include "board.h"
#include "storm.h"
static uint8_t chip[1 << 21];
void nor_read(uint32_t a, void *o, int n) { assert(a + (uint32_t)n <= sizeof chip); memcpy(o, chip + a, (size_t)n); }
static void where(double lat, double lon, uint32_t want, const char *name)
{
    char s[40];
    county_find((int32_t)(lat * 10000), (int32_t)(lon * 10000));
    while (county_busy) county_work();
    county_name(county[0], s, sizeof s);
    printf("  %.3f %.3f: %s (near: %u %u %u %u)\n", lat, lon, s, county[1], county[2], county[3], county[4]);
    if (county[0] != want || strcmp(s, name)) { printf("FAILED: wanted %u %s\n", want, name); exit(1); }
}
/* A burst as the chip might hand it over, in way w, beginning some bits into the run-up. */
static int burst(const char *msg, int w, int skip, uint8_t *out)
{
    static uint8_t bits[8 * 400];
    int n = 0, c = 0;
    for (int i = 0; i < 16; i++) for (int k = 0; k < 8; k++) bits[n++] = 0xAB >> k & 1;
    for (const char *p = msg; *p; p++) for (int k = 0; k < 8; k++) bits[n++] = *p >> k & 1;
    memset(out, 0, 400);
    for (int i = skip; i < n; i++, c++) {
        int b = bits[i] ^ (w & 1);
        if (b) out[(c >> 3) ^ (w >> 2 & 1)] |= (uint8_t)(w & 2 ? 1 << (c & 7) : 0x80 >> (c & 7));
    }
    return (c + 7) / 8 + 6;
}
int main(void)
{
    double worst = 0;
    for (double d = -720; d < 720; d += 0.37) {
        uint32_t a = (uint32_t)(int64_t)llround(d / 360 * 4294967296.0);
        double e = fabs(sin30(a) / 1073741824.0 - sin(d * M_PI / 180));
        if (e > worst) worst = e;
        int32_t r;
        double x = cos(d * M_PI / 180) * 4e8, y = sin(d * M_PI / 180) * 4e8, t = (int32_t)(turn((int32_t)y, (int32_t)x, &r) - a) / 4294967296.0 * 360;
        assert(fabs(t) < 0.0001 && fabs(r - 4e8) < 2000);
    }
    assert(worst < 2e-7);
    assert(root(99) == 9 && root(100) == 10 && root(4000000000u) == 63245);
    int w;
    uint32_t d = apart(351400, -976600, 352226, -974395, &w);       /* 13.7 miles at about 65 degrees */
    assert(d > 133 && d < 141 && w > 63 && w < 68);
    FILE *f = fopen("build/sim/atlas.bin", "rb");
    memset(chip, 255, sizeof chip);
    assert(!atlas_open() && fread(chip + ATLAS, 1, ATLAS_END - ATLAS, f) > 1000 && atlas_open());
    where(35.4676, -97.5164, 40109, "Oklahoma, OK");
    where(35.2226, -97.4395, 40027, "Cleveland, OK");
    where(35.0140, -97.3600, 40087, "McClain, OK");
    where(35.0526, -97.9364, 40051, "Grady, OK");
    where(29.7604, -95.3698, 48201, "Harris, TX");
    where(38.9072, -77.0369, 11001, "District of Columbia, DC");
    where(61.2181, -149.9003, 2020, "Anchorage, AK");
    where(25.7617, -80.1918 - 0.05, 12086, "Miami-Dade, FL");
    where(0, 0, 0, "");
    near_find(351376, -976585);
    while (near_busy) near_work();
    rep_t r;
    atlas_rep(near[0].id, &r);
    assert(near_n >= 4 && !strcmp(r.call, "K5FFF") && !strcmp(r.town, "Blanchard") && r.rx == 14700000 && r.tx == 14760000 && r.tone == 1000);
    atlas_rep(near[1].id, &r);
    assert(!strcmp(r.call, "W5AAA") && r.tx == 14628000 && r.tone == 1413 && near[1].bearing > 50 && near[1].bearing < 75);
    for (int i = 1; i < near_n; i++) assert(near[i].tenths >= near[i - 1].tenths);
    for (int i = 0; i < near_n; i++) { atlas_rep(near[i].id, &r); printf("  %5.1f mi %3d  %s %s\n", near[i].tenths / 10.0, near[i].bearing, r.call, r.town); }

    uint32_t mine[5] = { 40087, 40087, 40051, 0, 40087 }, none[5] = { 0 }, far[5] = { 6037 };
    const char *m = "ZCZC-WXR-TOR-040087-040027-040109+0045-1230052-KOUN/NWS-";
    uint8_t b[400];
    alert_t a;
    for (int way = 0; way < 8; way++) for (int skip = 16; skip < 90; skip += 7) {
        int n = burst(m, way, skip, b);
        storm_new();
        for (int i = 0; i < n; i += 8) storm_bytes(b + i, 8);
        assert(storm_ready() == 1 && storm_result(mine, &a));
        assert(!strcmp(a.code, "TOR") && a.kind == AL_WARNING && a.mine && a.fips == 40087 && a.places == 3 && a.lasts == 45 && a.issued == 52);
    }
    storm_new();
    for (int k = 0; k < 3; k++) {                         /* each with its own wrong letter: two out of three put it right */
        char t[100];
        strcpy(t, m);
        t[14 + k * 7] = (char)(t[14 + k * 7] ^ 1);
        int n = burst(t, 2, 24, b);
        storm_burst();
        storm_bytes(b, n);
    }
    assert(storm_ready() == 3 && storm_result(mine, &a) && a.mine && a.fips == 40087 && a.places == 3);
    assert(storm_parse("ZCZC-WXR-SVR-006037+0030-1230052-KLOX/NWS-", mine, &a) && !a.mine && a.fips == 6037);
    assert(storm_parse("ZCZC-WXR-SVR-006037+0030-1230052-KLOX/NWS-", none, &a) && a.mine);
    assert(storm_parse("ZCZC-WXR-TOA-006000+0600-1230052-KLOX/NWS-", far, &a) && a.mine && a.kind == AL_WATCH && !strcmp(storm_kind(&a), "Watch"));
    assert(storm_parse("ZCZC-WXR-RWT-040087+0100-1230052-KOUN/NWS-", mine, &a) && a.kind == AL_TEST && !strcmp(storm_what(&a), "Weekly Test"));
    assert(!storm_parse("ZCZC-WXR-TOR-04008X+0045-1230052-KOUN/NWS-", mine, &a) && !storm_parse("ZCZC-WXR-TOR+0045-1230052-KOUN/NWS-", mine, &a));
    srand(1);
    for (int k = 0; k < 20000; k++) { storm_new(); for (int i = 0; i < 300; i++) b[i] = (uint8_t)rand(); storm_bytes(b, 300); assert(!storm_result(mine, &a)); }
    puts("lookups: angles, counties, closest repeaters and weather codes all right");
    return 0;
}

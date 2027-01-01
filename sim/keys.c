/* Presses three million random keys and checks the rules that matter after every one. */
#include <stdio.h>
#include <stdlib.h>
#include "gfx.h"
#include "ui.h"

/* the memory chip, with the map and the list in it */
#include "atlas.h"
#include "board.h"
static unsigned char chip[1 << 21];
void nor_read(uint32_t a, void *o, int n) { for (int i = 0; i < n; i++) ((unsigned char *)o)[i] = chip[a + (uint32_t)i]; }
static void load_atlas(void) { FILE *f = fopen("build/sim/atlas.bin", "rb"); if (!f || !fread(chip + ATLAS, 1, 300000, f) || !atlas_open()) { puts("no atlas"); exit(1); } fclose(f); }
#define MUST(x) do { if (!(x)) { printf("FAILED: %s at key %ld\n", #x, n); return 1; } } while (0)
int main(void)
{
    ui_t u;
    chan_t c;
    uint32_t t = 0;
    long n, tx = 0, held = 0, noaa = 0;
    ui_init(&u);
    load_atlas();
    u.lat = 351376; u.lon = -976585; u.placed = 1;
    srand(1);
    for (n = 0; n < 3000000; n++) {
        int k = rand() % 16;
        t += (uint32_t)rand() % 4000;
        ui_tick(&u, t);
        if (rand() % 3 == 0) {                            /* a call nobody was there for, or one somebody was */
            int z = rand() % 2;
            uint32_t from = t;
            t += (uint32_t)rand() % 20000;
            ui_heard(&u, z, rand() % store_count(z), from, t);
            t += (uint32_t)rand() % 20000;
            ui_tick(&u, t);
        }
        if (u.screen == SC_MISSED && u.missed_n) MUST(u.cursor < u.missed_n);
        for (int i = 0; i < u.missed_n; i++) for (int j = 0; j < i; j++) MUST(u.missed[i].zone != u.missed[j].zone || u.missed[i].chan != u.missed[j].chan);
        if (rand() % 400 == 0) {                          /* a warning */
            static const char *const say[] = { "ZCZC-WXR-TOR-040087-040027+0045-1230052-KOUN/NWS-", "ZCZC-WXR-RWT-040051+0100-1230052-KOUN/NWS-", "ZCZC-WXR-SVA-040000+0600-1231352-KOUN/NWS-", "ZCZC-WXR-SVR-006037+0030-1230052-KLOX/NWS-" };
            alert_t a = { 0 };
            int i = rand() % 5, was = u.screen;
            if (i < 4) MUST(storm_parse(say[i], county, &a)); else { a.kind = AL_WARNING; a.mine = 1; }
            a.at = t;
            if (was != SC_TX && was != SC_LOCKED && was != SC_START && u.storm && ui_alert(&u, &a)) { u.storm_say = 1; MUST(u.screen == SC_ALERT && u.storm && a.kind >= AL_WATCH && (u.storm == 2 || a.mine)); }
        }
        ui_key(&u, k);
        if (k == KEY_PTT_ON) held = 1;
        if (k == KEY_PTT_OFF) held = 0;
        for (int i = 0; i < 2; i++) { MUST(u.zone[i] < store_zones()); MUST(u.chan[i] < store_count(u.zone[i])); }
        MUST(u.storm < 3 && u.dim < DIM_N && u.dark < DARK_N && u.alerts_n <= ALERTS && near_n <= NEAR_N);
        MUST(u.theme < THEMES && u.saved_theme < THEMES && u.menu < 13 && u.missed_n <= MISSED && (!u.missed_n || u.cursor < 100) && u.active < 2);
        ui_channel(&u, u.active, &c);
        if (c.tx == 16247500) { noaa++; MUST(u.screen != SC_TX); }
        if (u.screen == SC_TX) { tx++; MUST(held); MUST(ui_can_transmit(&c)); }
        if (u.screen == SC_LOCKED) MUST(!ui_can_transmit(&c));
        if (n % 300 == 0) for (int y = 0; y < LCD_H; y += STRIP_H) { gfx_strip(y); ui_draw(&u); }
    }
    printf("3,000,000 keys: every rule held (%ld times transmitting, %ld on the weather channel, never both)\n", tx, noaa);
    return 0;
}

/* Presses three million random keys and checks the rules that matter after every one. */
#include <stdio.h>
#include <stdlib.h>
#include "gfx.h"
#include "ui.h"

/* the memory chip, with the map and the list in it */
#include "atlas.h"
#include "board.h"
static unsigned char chip[1 << 21];
#ifdef KRAKEN_HOLD
#include "hold.h"
void nor_read(uint32_t a, void *o, int n) { for (int i = 0; i < n; i++) ((char *)o)[i] = a < sizeof chip ? (char)chip[a + (uint32_t)i] : held((const char *)(uintptr_t)a + i); }
#else
void nor_read(uint32_t a, void *o, int n) { for (int i = 0; i < n; i++) ((unsigned char *)o)[i] = chip[a + (uint32_t)i]; }
#endif
static void load_atlas(void) { FILE *f = fopen("build/sim/atlas.bin", "rb"); if (!f || !fread(chip + ATLAS, 1, 300000, f) || !atlas_open()) { puts("no atlas"); exit(1); } fclose(f); }
#define MUST(x) do { if (!(x)) { printf("FAILED: %s at key %ld (key %d, screen %d, zones %d %d, channels %d %d of %d %d)\n", #x, n, k, u.screen, u.zone[0], u.zone[1], u.chan[0], u.chan[1], store_count(u.zone[0]), store_count(u.zone[1])); return 1; } } while (0)
#ifdef K5PLUS
#define THERE(i) 1
#else
#define THERE(i) ((i) != SC_SET)                          /* only the radio without GPS has its clock set by hand */
#endif
int main(void)
{
    ui_t u;
    chan_t c;
    uint32_t t = 0;
    long n, tx = 0, held = 0, noaa = 0;
    int was_screen = 0;
    static long seen[SC_MATE + 1];
    ui_init(&u);
    load_atlas();
    u.lat = 351376; u.lon = -976585; u.placed = 1;
    u.day = 9862; u.utc = 64800; u.timed = 1;
    srand(1);
    for (n = 0; n < 3000000; n++) {
        int k = rand() % 3 ? rand() % KEY_DIGIT : KEY_DIGIT + rand() % 10;
        static int walk = -1;                             /* now and then straight to a row of the menu, so that every screen gets its share */
        if (walk < 0 && u.screen == SC_HOME && rand() % 3 == 0) { walk = rand() % 16; k = KEY_OK; }
        else if (walk >= 0) { k = walk ? KEY_DOWN : KEY_OK; walk = u.screen == SC_MENU ? walk - 1 : -1; }
        t += (uint32_t)rand() % 4000;
        ui_tick(&u, t);
        if (rand() % 3 == 0 && store_total()) {                            /* a call nobody was there for, or one somebody was */
            int z = store_count(0) ? 0 : store_count(1) ? 1 : 2;
            uint32_t from = t;
            t += (uint32_t)rand() % 20000;
            ui_heard(&u, z, 0, from, t);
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
        if (rand() % 50 == 0) {                           /* somebody in the group, or noise that got through */
            ui_t w = u;
            uint8_t b[16];
            w.me = (uint32_t)rand(); w.lat = rand() % 900000; w.lon = -(rand() % 1800000);
            ui_mail_out(&w, b);
            if (rand() % 4 == 0) b[rand() % 16] ^= (uint8_t)(1 << rand() % 8);
            ui_mail_in(&u, b);
        }
        if (u.mail == MAIL_WAIT) ui_mail_state(&u, rand() % 2 ? MAIL_SENT : MAIL_BUSY);
        if (!store_total() && u.screen == SC_HOME && rand() % 40 == 0) { u.zone[0] = u.zone[1] = u.chan[0] = u.chan[1] = u.no_channels = 0; chan_t one = { "BACK", 14652000, 14652000, 0, 0 }; store_write(0, -1, &one); }
        was_screen = u.screen;
        ui_key(&u, k);
        if (k == KEY_PTT_ON) held = 1;
        if (k == KEY_PTT_OFF) held = 0;
        for (int i = 0; i < 2; i++) { MUST(u.zone[i] < store_zones()); MUST(u.chan[i] < store_count(u.zone[i]) || !store_total()); }
        MUST(u.fm_at >= FM_LOW && u.fm_at <= FM_HIGH && u.mates_n <= MATES && u.group >= 1 && u.group < 100 && u.typed_n <= 10 && u.word_n <= NAME_LEN);
        MUST(u.screen != SC_MATE || u.mate < u.mates_n);
        MUST(u.storm < 3 && u.dim < DIM_N && u.dark < DARK_N && u.alerts_n <= ALERTS && near_n <= NEAR_N);
        MUST(u.theme < THEMES && u.saved_theme < THEMES && u.menu < 16 && u.missed_n <= MISSED && (!u.missed_n || u.cursor < 100) && u.active < 2);
        ui_channel(&u, u.active, &c);
        for (int i = 0; i < (int)sizeof c.name && c.name[i]; i++) MUST(i < NAME_LEN);
        if (c.tx >= 16240000 && c.tx <= 16255000) { noaa++; MUST(u.screen != SC_TX); }
        if (u.screen == SC_TX) { tx++; MUST(held); MUST(ui_can_transmit(&c)); }
        seen[u.screen]++;
        MUST(u.screen != SC_TX || was_screen == SC_TX || k == KEY_PTT_ON);
        if (u.screen == SC_LOCKED) MUST(!ui_can_transmit(&c));
        if (n % 300 == 0) for (int y = 0; y < LCD_H; y += STRIP_H) { gfx_strip(y); ui_draw(&u); }
    }
    for (int i = SC_HOME; i <= SC_MATE; i++) if (!seen[i] && i != SC_RX && THERE(i)) { printf("FAILED: screen %d was never reached\n", i); return 1; }
    printf("3,000,000 keys: every rule held (%ld times transmitting, %ld on the weather channel, never both)\n", tx, noaa);
    return 0;
}

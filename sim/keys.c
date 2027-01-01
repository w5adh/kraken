/* Presses three million random keys and checks the rules that matter after every one. */
#include <stdio.h>
#include <stdlib.h>
#include "gfx.h"
#include "ui.h"
#define MUST(x) do { if (!(x)) { printf("FAILED: %s at key %ld\n", #x, n); return 1; } } while (0)
int main(void)
{
    ui_t u;
    chan_t c;
    uint32_t t = 0;
    long n, tx = 0, held = 0, noaa = 0;
    ui_init(&u);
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
        ui_key(&u, k);
        if (k == KEY_PTT_ON) held = 1;
        if (k == KEY_PTT_OFF) held = 0;
        for (int i = 0; i < 2; i++) { MUST(u.zone[i] < store_zones()); MUST(u.chan[i] < store_count(u.zone[i])); }
        MUST(u.theme < THEMES && u.saved_theme < THEMES && u.menu < 9 && u.missed_n <= MISSED && (!u.missed_n || u.cursor < 100) && u.active < 2);
        store_get(u.zone[u.active], u.chan[u.active], &c);
        if (c.tx == 16247500) { noaa++; MUST(u.screen != SC_TX); }
        if (u.screen == SC_TX) { tx++; MUST(held); MUST(ui_can_transmit(&c)); }
        if (u.screen == SC_LOCKED) MUST(!ui_can_transmit(&c));
        if (n % 300 == 0) for (int y = 0; y < LCD_H; y += STRIP_H) { gfx_strip(y); ui_draw(&u); }
    }
    printf("3,000,000 keys: every rule held (%ld times transmitting, %ld on the weather channel, never both)\n", tx, noaa);
    return 0;
}

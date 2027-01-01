/* Reads a memory image through Kraken's own channel code and prints what it finds. */
#include <stdio.h>
#include <string.h>
#include "board.h"
#include "store.h"
#include "ui.h"
static unsigned char m[1 << 21];                          /* the whole memory chip; the file holds its first 64 KB */
void nor_read(uint32_t a, void *o, int n) { memcpy(o, m + a, (size_t)n); }
int nor_erase(uint32_t a) { memset(m + a, 0xFF, 4096); return 1; }
int nor_program(uint32_t a, const void *p, int n) { for (int i = 0; i < n; i++) m[a + (uint32_t)i] &= ((const unsigned char *)p)[i]; return 1; }
void board_service(void) { }
#include "gfx.h"
uint16_t gfx_buf[LCD_W * STRIP_H];
uint32_t dcs_word(unsigned n) { return n >= 1 && n <= 210; }
int ui_zone_from(int h) { return h == -6 ? 1 : 19; }
int main(int c, char **v)
{
    FILE *f = c > 1 ? fopen(v[1], "rb") : 0;
    if (!f || fread(m, 1, 65536, f) != 65536) return 1;
    memset(m + 65536, 0xFF, sizeof m - 65536);
    store_load();
    if (c > 2) {
        ui_t d = { 0 };
        store_recall(&d);
        if (d.tz != 1) { puts("Baofeng's time zone was not found"); return 1; }                                          /* save 200 changes and recall each */
        static unsigned char was[0x10000];
        memcpy(was, m, sizeof was);
        for (int i = 1; i <= 200; i++) {
            ui_t u = { 0 }, v = { 0 };
            u.saved_theme = (uint8_t)(i % THEMES);
            u.active = i & 1;
            u.tz = (uint8_t)(i % ZONES_TIME);
            u.gps_off = i >> 1 & 1;
            u.h24 = i >> 2 & 1;
            u.me = (uint32_t)i * 7919; u.group = (uint8_t)(i % 99 + 1); u.share = (uint8_t)(i % 3); u.fm_at = (uint16_t)(FM_LOW + i); u.fm_set[i % 9] = (uint16_t)(FM_HIGH - i);
            store_set_lock(0, i % store_count(0), i & 2);
            u.chan[0] = (uint8_t)(i % store_count(0));
            store_keep(&u);
            store_forget();
            store_load();
            store_recall(&v);
            chan_t k;
            store_get(0, i % store_count(0), &k);
            if (v.saved_theme != u.saved_theme || v.active != u.active || v.chan[0] != u.chan[0] || !(k.flags & CH_LISTEN) != !(i & 2) || v.tz != u.tz || v.gps_off != u.gps_off || v.h24 != u.h24 || v.me != u.me || v.group != u.group || v.share != u.share || v.fm_at != u.fm_at || memcmp(v.fm_set, u.fm_set, sizeof u.fm_set) || memcmp(was, m, 0xC000) || memcmp(was + 0xD000, m + 0xD000, 0x3000)) {
                printf("settings lost at change %d\n", i);
                return 1;
            }
        }
        puts("200 settings changes saved and read back; nothing else in the memory chip changed");
        return 0;
    }
    for (int z = 0; z < store_zones(); z++)
        for (int i = 0; i < store_count(z); i++) {
            chan_t k;
            store_get(z, i, &k);
            printf("%s|%s|%u|%u|%u|%u|%d\n", store_zone_name(z), k.name, k.rx, k.tx, k.rx_tone, k.tone, !!(k.flags & CH_NARROW));
        }
    return 0;
}

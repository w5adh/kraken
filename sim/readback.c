/* Reads a memory image through Kraken's own channel code and prints what it finds. */
#include <stdio.h>
#include <string.h>
#include "board.h"
#include "store.h"
#include "ui.h"
static unsigned char m[65536];
void nor_read(uint32_t a, void *o, int n) { memcpy(o, m + a, (size_t)n); }
int nor_erase(uint32_t a) { memset(m + a, 0xFF, 4096); return 1; }
int nor_program(uint32_t a, const void *p, int n) { for (int i = 0; i < n; i++) m[a + (uint32_t)i] &= ((const unsigned char *)p)[i]; return 1; }
void board_service(void) { }
uint32_t dcs_word(unsigned n) { return n >= 1 && n <= 210; }
int main(int c, char **v)
{
    FILE *f = c > 1 ? fopen(v[1], "rb") : 0;
    if (!f || fread(m, 1, sizeof m, f) != sizeof m) return 1;
    store_load();
    if (c > 2) {                                          /* save 200 changes and recall each */
        unsigned char was[64];
        memcpy(was, m + 0x8000, 64);
        for (int i = 1; i <= 200; i++) {
            ui_t u = { 0 }, v = { 0 };
            u.saved_theme = (uint8_t)(i % THEMES);
            u.active = i & 1;
            store_set_lock(0, i % store_count(0), i & 2);
            u.chan[0] = (uint8_t)(i % store_count(0));
            store_keep(&u);
            store_forget();
            store_load();
            store_recall(&v);
            chan_t k;
            store_get(0, i % store_count(0), &k);
            if (v.saved_theme != u.saved_theme || v.active != u.active || v.chan[0] != u.chan[0] || !(k.flags & CH_LISTEN) != !(i & 2) || memcmp(was, m + 0x8000, 64)) {
                printf("settings lost at change %d\n", i);
                return 1;
            }
        }
        puts("200 settings changes saved and read back; Baofeng's own settings beside them unchanged");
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

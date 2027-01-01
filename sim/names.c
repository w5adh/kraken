/* Reads "zone<TAB>name<TAB>rx<TAB>tx" lines and reports how each name fits on the screen. */
#include <stdio.h>
#include <string.h>
#include "assets.h"
#include "ui.h"
static chan_t c;
void nor_read(uint32_t a, void *o, int n) { (void)a; memset(o, 255, (size_t)n); }
int store_zones(void) { return 1; }
const char *store_zone_name(int z) { (void)z; return "X"; }
int store_count(int z) { (void)z; return 1; }
int store_total(void) { return 1; }
void store_get(int z, int i, chan_t *o) { (void)z; (void)i; *o = c; }
void store_set_lock(int z, int i, int l) { (void)z; (void)i; (void)l; }
int store_write(int z, int i, const chan_t *c0) { (void)z; (void)i; (void)c0; return -1; }
int main(void)
{
    char z[40], n[40], a[16], b[16];
    int full = 0, split = 0, smaller = 0, tiny = 0, over = 0, lock = 0, all = 0, sm = 0;
    double rx, tx;
    while (scanf(" %39[^\t]\t%39[^\t]\t%lf\t%lf", z, n, &rx, &tx) == 4) {
        all++;
        c.rx = (uint32_t)(rx * 1e5 + .5); c.tx = (uint32_t)(tx * 1e5 + .5);
        lock += !ui_can_transmit(&c);
        if (ui_split(n, a, b)) {
            split++;
            const font_t *f, *p;
            if (!ui_fit(a, b, 130, &f, &p)) { over++; printf("over: %s\n", n); }
            sm += f != &font_name;
        } else if (gfx_width(&font_name, n) <= 130) full++;
        else if (gfx_width(&font_long, n) <= 130) smaller++;
        else { tiny++; printf("small text: %s\n", n); }
    }
    printf("%d names: %d split call/town (%d with the call a size down), %d whole at full size, %d a size down, %d small, %d too wide; %d listen only by rule\n",
           all, split, sm, full, smaller, tiny, over, lock);
    return over != 0;
}

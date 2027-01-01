/* A few channels for the key test. They can be changed, added and deleted, as in the radio's own memory. */
#include "ui.h"

#define MOST 6
static chan_t demo[3][MOST] = {
    { { "W5YJ/STLWTR", 14671500, 14611500, 885, 0 }, { "K5FVL/STLWTR", 44452500, 44952500, 885, 0 },
      { "MAR DISTRESS", 15680000, 15680000, 0, CH_LISTEN }, { "NOAA 4", 16247500, 16247500, 0, 0 } },
    { { "FRS/GMRS 1", 46256250, 46256250, 0, 0 }, { "FRS/GMRS 2", 46258750, 46258750, 0, 0 },
      { "MURS PREPR", 15194000, 15194000, 0, 0 }, { "PREPPER", 44603125, 44603125, 0, 0 } },
};
static int have[3] = { 4, 4, 0 };                        /* the third is empty */

int store_zones(void) { return 3; }
const char *store_zone_name(int z) { return z == 2 ? "EMPTY" : z ? "FRS/GMRS" : "REPEATERS"; }
int store_count(int z) { return have[z]; }
int store_total(void) { return have[0] + have[1] + have[2]; }
void store_get(int z, int i, chan_t *out) { static const chan_t none = { "Empty", 0, 0, 0, CH_LISTEN }; *out = i < have[z] ? demo[z][i] : none; }
void store_set_lock(int z, int i, int on)
{
    if (i >= have[z]) return;
    if (on) demo[z][i].flags |= CH_LISTEN;
    else demo[z][i].flags &= (uint8_t)~CH_LISTEN;
}
int store_write(int z, int i, const chan_t *c)
{
    if (i < 0) { if (have[z] == MOST) return -1; i = have[z]++; }
    if (c) { demo[z][i] = *c; return i; }
    for (have[z]--; i < have[z]; i++) demo[z][i] = demo[z][i + 1];
    return 0;
}

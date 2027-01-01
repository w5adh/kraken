/* A few channels to show on the screens until Kraken reads the radio's own memory. */
#include "ui.h"

static chan_t demo[2][4] = {
    { { "W5YJ/STLWTR", 14671500, 14611500, 885, 0 }, { "K5FVL/STLWTR", 44452500, 44952500, 885, 0 },
      { "MAR DISTRESS", 15680000, 15680000, 0, CH_LISTEN }, { "NOAA 4", 16247500, 16247500, 0, 0 } },
    { { "FRS/GMRS 1", 46256250, 46256250, 0, 0 }, { "FRS/GMRS 2", 46258750, 46258750, 0, 0 },
      { "MURS PREPR", 15194000, 15194000, 0, 0 }, { "PREPPER", 44603125, 44603125, 0, 0 } },
};

int store_zones(void) { return 3; }                      /* the third is empty */
const char *store_zone_name(int z) { return z == 2 ? "EMPTY" : z ? "FRS/GMRS" : "REPEATERS"; }
int store_count(int z) { return z == 2 ? 0 : 4; }
int store_total(void) { return 8; }
void store_get(int z, int i, chan_t *out) { *out = demo[z][i]; }
void store_set_lock(int z, int i, int on)
{
    if (on) demo[z][i].flags |= CH_LISTEN;
    else demo[z][i].flags &= (uint8_t)~CH_LISTEN;
}

/* What the website's "Places" page puts in the free part of the memory chip: county outlines, repeaters and satellites.
 * The layout is described in site/atlas.js, which writes it. */
#ifndef KRAKEN_ATLAS_H
#define KRAKEN_ATLAS_H
#include <stdint.h>

#define ATLAS 0x14C000u                                   /* blank in the radio that was read, and past anything Baofeng uses it for */
#ifdef K5PLUS
#define ATLAS_END 0x1EF000u                               /* then Kraken's settings, and its lettering from 0x1F0000 */
#else
#define ATLAS_END 0x1FF000u
#endif
#define NEAR_N 24

typedef struct {
    int32_t lat, lon;                                     /* ten-thousandths of a degree */
    uint32_t rx, tx;                                      /* 10 Hz */
    uint16_t tone, rx_tone;                               /* as in a stored channel */
    char call[7], town[11];
} rep_t;
typedef struct { uint16_t id, tenths; int16_t bearing; } near_t;      /* tenths of a mile, degrees from north */

extern void (*atlas_idle)(void);                          /* called often while looking, if set: the GPS sends a byte every millisecond */
int atlas_open(void);                                     /* 1 = there is one */
extern uint16_t atlas_day, atlas_counties, atlas_reps, atlas_sats;     /* how many, and the day it was made, since 2000 */
extern uint8_t atlas_places;                              /* places of your own, for a radio without GPS */
void atlas_place(int i, char *name, int32_t *lat, int32_t *lon);       /* name: 13 letters with its end */
void atlas_rep(int i, rep_t *r);
void atlas_sat(int i, void *out, int n);

extern near_t near[NEAR_N];
extern uint8_t near_n, near_busy;
void near_find(int32_t lat, int32_t lon);
void near_work(void);                                     /* a little at a time; call until it isn't busy */

extern uint32_t county[5];                                /* where you are, then any within two miles or so; 0 = none */
extern uint8_t county_busy;
void county_find(int32_t lat, int32_t lon);
void county_work(void);
int county_name(uint32_t fips, char *out, int n);         /* "McClain, OK"; 0 = not known */
const char *state_name(int fips);                         /* two letters, or "" */

#endif

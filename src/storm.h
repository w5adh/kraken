/* Weather warnings as NOAA sends them: SAME, the code heard as three bursts before a warning. Knows nothing about the hardware. */
#ifndef KRAKEN_STORM_H
#define KRAKEN_STORM_H
#include <stdint.h>

enum { AL_TEST, AL_NOTE, AL_WATCH, AL_WARNING };
typedef struct {
    char code[4];                                         /* TOR; empty = the alarm tone was heard but the code was not */
    uint8_t kind, mine, places;                           /* mine: it covers where you are, or that isn't known */
    uint32_t fips;                                        /* the county to show: yours, or the first one named */
    uint16_t lasts, issued;                               /* minutes; UTC minute of the day */
    uint32_t at;                                          /* ms: when it was heard */
} alert_t;

#define TEXT_N 272
void storm_new(void);                                     /* before each warning */
void storm_burst(void);                                   /* before each burst */
void storm_bytes(const uint8_t *p, int n);                /* as they come out of the radio chip */
int storm_ready(void);                                    /* bursts read whole so far */
int storm_result(const uint32_t *mine, alert_t *a);       /* mine: five county numbers, all 0 = not known */
int storm_parse(const char *s, const uint32_t *mine, alert_t *a);      /* 1 = a whole, sensible message */
const char *storm_what(const alert_t *a);                 /* "Tornado" */
const char *storm_kind(const alert_t *a);                 /* "Warning" */

#endif

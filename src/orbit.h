/* Follows satellites in whole numbers: where one is, when it next comes into range, and for how long. */
#ifndef KRAKEN_ORBIT_H
#define KRAKEN_ORBIT_H
#include <stdint.h>

#define SATS 8
typedef struct {                                          /* as site/orbit.js writes it */
    char name[8];
    uint32_t rx, tx;                                      /* 10 Hz */
    uint16_t tone, arm;                                   /* tenths of a hertz; arm wakes its timer */
    uint32_t epoch;                                       /* seconds since 2000, UTC */
    uint32_t m, m_rate; int32_t drag;                     /* turns in 32 bits; a second in 1/4096 of that; for each 2^20 s squared, 1/4096 */
    uint32_t w; int32_t w_rate;                           /* rates in 1/2^19 */
    uint32_t node; int32_t node_rate;
    uint32_t incl;
    int32_t e, a;                                         /* 1 << 30 is one; earth radii, 1 << 28 is one */
    int32_t ay, xl, s0, s1, s2, s3, s4, spare;
} sat_t;
typedef struct { int32_t x, y, z; } vec_t;
typedef struct { int32_t el, az, range; } look_t;         /* hundredths of a degree; tens of meters */
typedef struct { uint32_t aos, los, top; int16_t peak, az_up, az_down; } pass_t;       /* seconds since 2000; degrees. aos 0 = not known yet, 1 = none in two days */

vec_t sat_at(const sat_t *s, uint32_t t);                 /* turning with the earth: x to 0 E, y to 90 E, z north. 1 << 28 = one earth radius */
vec_t place_at(int32_t lat, int32_t lon);                 /* in ten-thousandths of a degree */
look_t sat_look(vec_t sat, int32_t lat, int32_t lon);
int32_t sat_speed(const sat_t *s, uint32_t t, int32_t lat, int32_t lon);      /* meters a second, away from you */
vec_t sun_at(uint32_t t);                                 /* the same axes, length 1 << 28 */

extern pass_t pass[SATS];
extern uint8_t pass_n, pass_order[SATS];                  /* soonest first */
int pass_work(uint32_t t, int32_t lat, int32_t lon);      /* a little at a time; 1 = still looking */
void pass_forget(void);
void sat_get(int i, sat_t *s);

#endif

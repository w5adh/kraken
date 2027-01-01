/* Angles and distances in whole numbers: neither processor can do fractions. An angle is a full turn in 32 bits. */
#ifndef KRAKEN_ANGLE_H
#define KRAKEN_ANGLE_H
#include <stdint.h>

#define DEG(d) ((uint32_t)((d) * 11930464.711))           /* constants only */
int32_t mul30(int32_t a, int32_t b);                      /* a * b, where 1 << 30 is one */
int32_t sin30(uint32_t a);
int32_t cos30(uint32_t a);
uint32_t turn(int32_t y, int32_t x, int32_t *r);          /* the angle whose tangent is y / x, and the distance; both below 600 million */
uint32_t root(uint32_t v);

/* From one place to another, in ten-thousandths of a degree: tenths of a mile, and degrees from north. */
uint32_t apart(int32_t lat, int32_t lon, int32_t lat2, int32_t lon2, int *bearing);

#endif

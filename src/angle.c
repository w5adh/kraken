#include "angle.h"

int32_t mul30(int32_t a, int32_t b) { return (int32_t)(((int64_t)a * b + (1 << 29)) >> 30); }

int32_t sin30(uint32_t a)
{
    int neg = (int)(a >> 31);
    a &= 0x7FFFFFFF;
    if (a > 0x40000000) a = 0x80000000u - a;              /* 0 to a quarter turn = 0 to one */
    int32_t x = (int32_t)a, s, v;                         /* in quarter turns: sin(x * pi / 2) */
    s = mul30(x, x);
    v = mul30(s, -3864) + 172272;                         /* the series, 11th power down */
    v = mul30(s, v) - 5026995;
    v = mul30(s, v) + 85569306;
    v = mul30(s, v) - 693598668;
    v = mul30(s, v) + 1686629714 - (1 << 30);             /* the first term is over one, so its whole part is added apart */
    v = mul30(x, v) + x;
    if (v > 1 << 30) v = 1 << 30;
    return neg ? -v : v;
}
int32_t cos30(uint32_t a) { return sin30(a + 0x40000000); }

uint32_t turn(int32_t y, int32_t x, int32_t *r)
{
    static const uint32_t step[24] = { 536870912, 316933406, 167458907, 85004756, 42667331, 21354465, 10679838, 5340245, 2670163, 1335087, 667544, 333772,
        166886, 83443, 41722, 20861, 10430, 5215, 2608, 1304, 652, 326, 163, 81 };
    uint32_t a = 0;
    if (x < 0) { x = -x; y = -y; a = 0x80000000u; }
    for (int i = 0; i < 24; i++) {
        int32_t dx = x >> i, dy = y >> i;
        if (y > 0) { x += dy; y -= dx; a += step[i]; }
        else { x -= dy; y += dx; a -= step[i]; }
    }
    if (r) *r = mul30(x, 652032874);                      /* the steps stretch it by 1.6468 */
    return a;
}

uint32_t root(uint32_t v)
{
    uint32_t r = 0;
    for (uint32_t b = 1u << 30; b; b >>= 2) {
        if (v >= r + b) { v -= r + b; r = (r >> 1) + b; }
        else r >>= 1;
    }
    return r;
}

/* Flat-map arithmetic, good to about 1% over the few hundred miles it is used for. */
uint32_t apart(int32_t lat, int32_t lon, int32_t lat2, int32_t lon2, int *bearing)
{
    int32_t y = lat2 - lat, x = lon2 - lon, r;
    if (x > 1800000) x -= 3600000;
    if (x < -1800000) x += 3600000;
    x = (int32_t)(((int64_t)x * cos30((uint32_t)((lat + lat2) / 2) * 1193u + (uint32_t)((lat + lat2) / 2 * 3 / 64))) >> 30);
    uint32_t a = turn(x * 16, y * 16, &r);                /* from north, clockwise */
    if (bearing) *bearing = (int)((a + 5965232) / 11930465) % 360;
    return (uint32_t)(((int64_t)r * 283) >> 16);         /* 69.09 miles to a degree */
}

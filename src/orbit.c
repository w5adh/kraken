/* SGP4 in whole numbers. The website works out everything about an orbit that stays the same; what is left is done here. */
#include "orbit.h"
#include "angle.h"
#include "atlas.h"

#define ONE (1 << 28)
#define TO_TURN 683565276                                 /* a radian: 2^32 / 2 pi */

static int32_t m64(int32_t a, int32_t b, int s) { return (int32_t)(((int64_t)a * b) >> s); }
static uint32_t rad(int32_t v) { return (uint32_t)m64(v, TO_TURN, 30); }           /* radians, 1 << 30 = one, to turns */

static uint32_t sky_turn(uint32_t t)                      /* how far the earth has turned: sidereal time */
{
    return 1192662247u + (uint32_t)(((uint64_t)t * 214088536884269ull) >> 32);
}

vec_t sat_at(const sat_t *s, uint32_t t)
{
    int32_t dt = (int32_t)(t - s->epoch);
    int64_t sq = ((int64_t)dt * dt) >> 20;
    uint32_t m = s->m + (uint32_t)(((uint64_t)(int64_t)dt * s->m_rate) >> 12) + (uint32_t)((sq * s->drag) >> 12);
    uint32_t w = s->w + (uint32_t)(((int64_t)dt * s->w_rate) >> 19), node = s->node + (uint32_t)(((int64_t)dt * s->node_rate) >> 19);
    int32_t ax = mul30(s->e, cos30(w)), ay = mul30(s->e, sin30(w)) + s->ay;
    uint32_t u = m + w + (uint32_t)mul30(s->xl, ax), e = u;
    int32_t se = 0, ce = 0;
    for (int i = 0; i < 9; i++) {                         /* Kepler's equation; these orbits are nearly round */
        se = sin30(e);
        ce = cos30(e);
        uint32_t next = u + rad(mul30(ax, se) - mul30(ay, ce));
        int32_t d = (int32_t)(next - e);
        e = next;
        if (d < 8 && d > -8) break;
    }
    if (atlas_idle) atlas_idle();
    int32_t es = mul30(ax, se) - mul30(ay, ce), half = es / 2;
    int32_t r = m64(s->a, (1 << 30) - mul30(ax, ce) - mul30(ay, se), 30);
    uint32_t v = turn((se - ay - mul30(ax, half)) / 4, (ce - ax + mul30(ay, half)) / 4, 0);
    int32_t c2 = cos30(v * 2), s2 = sin30(v * 2);
    r -= m64(r, s->s0, 30);
    r += m64(s->s1, c2, 30);
    v -= (uint32_t)m64(s->s2, s2, 30);
    node += (uint32_t)m64(s->s4, s2, 30);
    uint32_t in = s->incl + (uint32_t)m64(s->s3, c2, 30), g = node - sky_turn(t);
    int32_t cv = cos30(v), sv = sin30(v), y = mul30(sv, cos30(in)), cg = cos30(g), sg = sin30(g);
    vec_t o = { m64(r, mul30(cv, cg) - mul30(y, sg), 30), m64(r, mul30(cv, sg) + mul30(y, cg), 30), m64(r, mul30(sv, sin30(in)), 30) };
    return o;
}

static uint32_t deg4(int32_t v) { return (uint32_t)(((int64_t)v * 78187494ll) >> 16); }       /* ten-thousandths of a degree */

vec_t place_at(int32_t lat, int32_t lon)                  /* on an earth flattened by 1 in 298 */
{
    int32_t s = sin30(deg4(lat)), c = cos30(deg4(lat));
    int32_t n = ONE + m64(m64(s, s, 30), 898504, 30) + m64(m64(m64(s, s, 30), m64(s, s, 30), 30), 4511, 30), h = m64(n, c, 30);
    vec_t o = { m64(h, cos30(deg4(lon)), 30), m64(h, sin30(deg4(lon)), 30), m64(m64(n, 1066553788, 30), s, 30) };
    return o;
}

look_t sat_look(vec_t q, int32_t lat, int32_t lon)
{
    vec_t p = place_at(lat, lon);
    int32_t x = (q.x - p.x) / 4, y = (q.y - p.y) / 4, z = (q.z - p.z) / 4, h, r;
    int32_t sa = sin30(deg4(lat)), ca = cos30(deg4(lat)), so = sin30(deg4(lon)), co = cos30(deg4(lon));
    int32_t out = m64(x, co, 30) + m64(y, so, 30), east = m64(y, co, 30) - m64(x, so, 30);
    int32_t up = m64(out, ca, 30) + m64(z, sa, 30), north = m64(z, ca, 30) - m64(out, sa, 30);
    uint32_t az = turn(east, north, &h);
    int32_t el = (int32_t)turn(up, h, &r);
    look_t l = { m64(el, 36000, 32), (int32_t)(((uint64_t)az * 36000) >> 32), m64(r, 637814, 26) };
    return l;
}

static int32_t away(vec_t q, vec_t p)                     /* distance, 1 << 26 = one earth radius */
{
    int32_t h, r;
    turn((q.x - p.x) / 4, (q.y - p.y) / 4, &h);
    turn((q.z - p.z) / 4, h, &r);
    return r;
}

int32_t sat_speed(const sat_t *s, uint32_t t, int32_t lat, int32_t lon)
{
    vec_t p = place_at(lat, lon);
    return m64(away(sat_at(s, t + 4), p) - away(sat_at(s, t - 4), p), 6378137, 26) / 8;
}

vec_t sun_at(uint32_t t)
{
    uint32_t d = t / 64, g = 4259595852u + d * 8710u + (uint32_t)(((uint64_t)d * 539570094u) >> 32);      /* its angle round the orbit, then its longitude */
    uint32_t l = 3340138517u + d * 8710u + (uint32_t)(((uint64_t)d * 2327310106u) >> 32) + (uint32_t)m64(22846840, sin30(g), 30) + (uint32_t)m64(238609, sin30(g * 2), 30);
    int32_t x = cos30(l) / 4, y = sin30(l) / 4, z = m64(y, 427104964, 30);
    y = m64(y, 985141033, 30);
    uint32_t a = turn(y, x, &x) - sky_turn(t);
    vec_t o = { m64(x, cos30(a), 30), m64(x, sin30(a), 30), z };
    return o;
}

/* ---- passes ---- */

pass_t pass[SATS];
uint8_t pass_n, pass_order[SATS];
static struct { sat_t s; uint8_t i, step, loaded; uint32_t t, from, lo, hi; int32_t best; } hunt;

void sat_get(int i, sat_t *s) { atlas_sat(i, s, (int)sizeof *s); }

void pass_forget(void)
{
    hunt.loaded = hunt.step = 0;
    pass_n = (uint8_t)(atlas_sats < SATS ? atlas_sats : SATS);
    for (int i = 0; i < SATS; i++) { pass[i].aos = pass[i].los = 0; pass_order[i] = (uint8_t)i; }
}

static void sort(void)
{
    for (int i = 1; i < pass_n; i++) {
        uint8_t k = pass_order[i];
        int j = i;
        for (; j > 0 && (pass[pass_order[j - 1]].aos < 2 ? ~0u : pass[pass_order[j - 1]].aos) > (pass[k].aos < 2 ? ~0u : pass[k].aos); j--) pass_order[j] = pass_order[j - 1];
        pass_order[j] = k;
    }
}

/* Steps along, faster while the satellite is far below the horizon, then closes in on the moment it rises and sets. */
int pass_work(uint32_t t, int32_t lat, int32_t lon)
{
    if (!pass_n) return 0;
    if (!hunt.loaded) {
        int i = 0;
        while (i < pass_n && pass[i].aos && !(pass[i].aos == 1 ? t > pass[i].los : t > pass[i].los + 1)) i++;
        if (i == pass_n) return 0;
        hunt.i = (uint8_t)i;
        sat_get(i, &hunt.s);
        hunt.loaded = 1;
        hunt.step = 0;
        hunt.from = hunt.t = pass[i].aos > 1 ? t : t - 900;                 /* a pass may already be under way */
    }
    pass_t *p = &pass[hunt.i];
    look_t l = sat_look(sat_at(&hunt.s, hunt.t), lat, lon);
    switch (hunt.step) {
    case 0:                                               /* below the horizon */
        if (l.el >= 0) {
            if (hunt.t == hunt.from) { hunt.t += 20; if (hunt.t - hunt.from > 1200) hunt.step = 9; hunt.from = hunt.t; return 1; }
            hunt.hi = hunt.t;
            hunt.step = 1;
            hunt.t = (hunt.lo + hunt.hi) / 2;
            return 1;
        }
        hunt.lo = hunt.t;
        hunt.t += l.el < -4000 ? 420 : l.el < -2000 ? 180 : l.el < -800 ? 60 : 20;
        if (hunt.t - t > 172800 && hunt.t > t) hunt.step = 9;
        return 1;
    case 1:                                               /* the moment it rises */
        if (l.el >= 0) hunt.hi = hunt.t; else hunt.lo = hunt.t;
        if (hunt.hi - hunt.lo > 1) { hunt.t = (hunt.lo + hunt.hi) / 2; return 1; }
        p->az_up = (int16_t)(l.az / 100);
        hunt.from = hunt.hi;
        hunt.best = -1;
        hunt.step = 2;
        hunt.t = hunt.hi + 10;
        return 1;
    case 2:                                               /* over the top */
        if (l.el >= 0 && hunt.t - hunt.from < 2400) {
            if (l.el > hunt.best) { hunt.best = l.el; hunt.lo = hunt.t; }
            hunt.t += 10;
            return 1;
        }
        p->top = hunt.lo;
        hunt.lo = hunt.t - 10;
        hunt.hi = hunt.t;
        hunt.step = 3;
        hunt.t = hunt.lo + 5;
        return 1;
    case 3:
        if (l.el >= 0) hunt.lo = hunt.t; else hunt.hi = hunt.t;
        if (hunt.hi - hunt.lo > 1) { hunt.t = (hunt.lo + hunt.hi) / 2; return 1; }
        if (hunt.best < 500 || hunt.lo < t) {             /* too low to be worth it, or already over: the next one */
            hunt.step = 0;
            hunt.lo = hunt.t = hunt.hi + 60;
            hunt.from = 0;
            return 1;
        }
        p->az_down = (int16_t)(l.az / 100);
        p->peak = (int16_t)((hunt.best + 50) / 100);
        p->los = hunt.lo;
        p->aos = hunt.from;
        break;
    default:
        p->aos = 1;
        p->los = t + 43200;
        break;
    }
    hunt.loaded = 0;
    sort();
    return 1;
}

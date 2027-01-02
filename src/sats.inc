/* The satellite screens: part of ui.c. A globe lit by the real sun, turned so that you and the satellite are both in view. */
#include "orbit.h"
#include "land.inc"
#include "art.h"

#define G_R 46                                            /* pixels */
#define G_X 49
#define G_Y 78
#define WAY_N 56                                          /* points of its path, two minutes apart */
#define WAY_OLD 8                                         /* of them already behind it */
#define SKY_N 25
typedef struct { int16_t x, y, z; } v14_t;                /* 1 << 14 = one */

static struct {
    sat_t s;
    vec_t at;
    look_t look;
    int32_t speed;
    uint32_t t;                                           /* the second these are for, since 2000 */
    uint8_t i, sky, armed;
    int8_t way[WAY_N][3], arc[SKY_N][2];
    uint32_t way_t;                                       /* two-minute mark of the first point */
    uint32_t arc_for;
    uint8_t way_at, arc_at;
} sv;
static struct {
    v14_t c, e, n, nc;                                    /* toward you, right, up; and the view being drawn next */
    uint8_t row, ready, fresh, turned;
    uint8_t land[2 * G_R + 1][12];
} gl;

static uint32_t utc_now(const ui_t *u) { return u->timed && u->day ? u->day * 86400u + u->utc + (u->now - u->utc_at) / 1000 : 0; }

static void rest(void) { if (gfx_idle) gfx_idle(); }      /* the GPS has a byte waiting every millisecond */

static v14_t shrink(vec_t v)                              /* to length one */
{
    int32_t h, r;
    v14_t o;
    rest();
    turn(v.y / 2, v.x / 2, &h);
    turn(v.z / 2, h, &r);
    int32_t k = (1 << 30) / ((r >> 14) + 1);
    o.x = (int16_t)((v.x >> 15) * k >> 16);
    o.y = (int16_t)((v.y >> 15) * k >> 16);
    o.z = (int16_t)((v.z >> 15) * k >> 16);
    return o;
}
static int dot14(v14_t a, v14_t b) { return (a.x * b.x + a.y * b.y + a.z * b.z) >> 14; }

static void face(v14_t c, v14_t *e, v14_t *n)             /* right and up for a view from straight over c */
{
    vec_t v = { -(int32_t)c.y * 8192, (int32_t)c.x * 8192, 0 };
    if (c.x < 200 && c.x > -200 && c.y < 200 && c.y > -200) v.y = 1 << 27;
    *e = shrink(v);
    n->x = (int16_t)((c.y * e->z - c.z * e->y) >> 14);
    n->y = (int16_t)((c.z * e->x - c.x * e->z) >> 14);
    n->z = (int16_t)((c.x * e->y - c.y * e->x) >> 14);
}

static void globe_work(void)                              /* three rows of land at a time */
{
    if (gl.ready) return;
    v14_t e, n, c = gl.nc;
    face(c, &e, &n);
    for (int k = 0; k < 3 && gl.row <= 2 * G_R; k++, gl.row++) {
        int y = G_R - gl.row;
        if (gfx_idle) gfx_idle();
        for (int i = 0; i < 12; i++) gl.land[gl.row][i] = 0;
        for (int x = -G_R; x <= G_R; x++) {
            int d = G_R * G_R - x * x - y * y;
            if (d < 0) continue;
            if (!(x & 3)) rest();
            int32_t z = (int32_t)root((uint32_t)d * 256), h;            /* sixteenths of a pixel */
            int32_t px = (x * 16 * e.x + y * 16 * n.x + z * c.x), py = (x * 16 * e.y + y * 16 * n.y + z * c.y), pz = (x * 16 * e.z + y * 16 * n.z + z * c.z);
            uint32_t lon = turn(py, px, &h), lat = turn(pz, h, 0);
            uint32_t cell = ((lon + 0x80000000u) >> 16) * 240 >> 16, r = ((0x40000000u - lat) >> 15) * 120 >> 16;
            if (r > 119) r = 119;
            cell += r * 240;
            ART_ROOM(room, 1);
            if (*art(&land[cell >> 3], 1, room) >> (cell & 7) & 1) gl.land[gl.row][(x + G_R) >> 3] |= (uint8_t)(1 << ((x + G_R) & 7));
        }
    }
    if (gl.row <= 2 * G_R) return;
    gl.c = c;
    gl.e = e;
    gl.n = n;
    gl.ready = gl.fresh = 1;
    gl.turned = 1;
}

static int onto(v14_t v, int *x, int *y)                  /* where a point on the globe shows, in sixteenths; 0 = behind it */
{
    *x = G_X * 16 + 8 + dot14(v, gl.e) * G_R / 1024;
    *y = G_Y * 16 + 8 - dot14(v, gl.n) * G_R / 1024;
    return dot14(v, gl.c) > 0;
}

/* ---- once a second ---- */

static uint32_t shifted(uint32_t f, int32_t v)            /* what f turns into when its source moves away at v meters a second */
{
    return f - (uint32_t)(int32_t)((((int64_t)f * v >> 10) * 14670) >> 32);
}

static void sat_follow(ui_t *u, uint32_t t)
{
    sv.at = sat_at(&sv.s, t);
    rest();
    sv.look = sat_look(sv.at, u->lat, u->lon);
    rest();
    sv.speed = sat_speed(&sv.s, t, u->lat, u->lon);
    sv.t = t;
    if (u->tuned && u->tune_from == SC_SAT) {             /* keeps both frequencies right as it passes */
        uint32_t rx = shifted(sv.s.rx, sv.speed), d = rx > u->tune.rx ? rx - u->tune.rx : u->tune.rx - rx;
        if (d >= 50) u->tune.rx = rx;
        if (u->screen != SC_TX) u->tune.tx = shifted(sv.s.tx, -sv.speed);
    }
    vec_t me = place_at(u->lat, u->lon), mid = { me.x / 2 + sv.at.x / 4, me.y / 2 + sv.at.y / 4, me.z / 2 + sv.at.z / 4 };
    v14_t a = shrink(me), b = shrink(sv.at), c = shrink(mid);
    if (dot14(a, b) < -16100) c = b;                      /* on the far side of the world: look at the satellite */
    if (gl.ready && (!gl.fresh || dot14(c, gl.c) < 16380)) { gl.nc = c; gl.row = gl.ready = 0; }
}

/* Everything over the globe is worked out once a second, and then only drawn. */
#define RING_N 49
#define HIDDEN -9999
static struct {
    uint32_t t;
    uint8_t theme;
    int16_t sx, sy, sz, ux, uy, uz, lim;                  /* the satellite and the sun as seen in this view; the edge of the circle */
    int16_t ring[RING_N][2], way[WAY_N][2], me[2], sat[2];
    uint16_t tint[4][17];                                 /* sea, land, and both inside the circle, from night to day */
} pl;

static void put_at(int16_t *o, v14_t v)
{
    int x, y;
    o[0] = HIDDEN;
    if (onto(v, &x, &y)) { o[0] = (int16_t)x; o[1] = (int16_t)y; }
    rest();
}

static void globe_plan(const ui_t *u)
{
    v14_t s = shrink(sv.at), sun = shrink(sun_at(sv.t)), e, n;
    int32_t h, r;
    pl.t = sv.t;
    gl.turned = 0;
    pl.sx = (int16_t)dot14(s, gl.e); pl.sy = (int16_t)dot14(s, gl.n); pl.sz = (int16_t)dot14(s, gl.c);
    pl.ux = (int16_t)dot14(sun, gl.e); pl.uy = (int16_t)dot14(sun, gl.n); pl.uz = (int16_t)dot14(sun, gl.c);
    turn(sv.at.y / 2, sv.at.x / 2, &h);
    turn(sv.at.z / 2, h, &r);
    int edge = (1 << 28) / ((r >> 13) + 1);               /* the cosine of how far round it can be heard, 1 << 14 = one */
    int wide = (int)root((uint32_t)((1 << 28) - edge * edge));
    pl.lim = (int16_t)(edge * G_R >> 6);
    face(s, &e, &n);
    for (int i = 0; i < RING_N; i++) {
        uint32_t a = (uint32_t)i * 89478485u;
        int ca = (cos30(a) >> 16) * wide >> 14, sa = (sin30(a) >> 16) * wide >> 14;
        v14_t v = { (int16_t)((s.x * edge + e.x * ca + n.x * sa) >> 14), (int16_t)((s.y * edge + e.y * ca + n.y * sa) >> 14), (int16_t)((s.z * edge + e.z * ca + n.z * sa) >> 14) };
        put_at(pl.ring[i], v);
    }
    for (int i = 0; i < WAY_N; i++) {
        v14_t v = { (int16_t)(sv.way[i][0] * 129), (int16_t)(sv.way[i][1] * 129), (int16_t)(sv.way[i][2] * 129) };
        if (i < sv.way_at) put_at(pl.way[i], v);
        else pl.way[i][0] = HIDDEN;
    }
    put_at(pl.me, shrink(place_at(u->lat, u->lon)));
    put_at(pl.sat, s);
    if (pl.theme == u->theme + 1) return;
    pl.theme = (uint8_t)(u->theme + 1);
    const theme_t *c = &themes[u->theme];
    int dark = (c->bg >> 11) < 16;                        /* on a light theme the sea must still be darker than the page */
    for (int i = 0; i < 17; i++) {
        rest();
        pl.tint[0][i] = gfx_mix(dark ? c->bg : c->mut, dark ? c->arm : c->panel, 3 + i * 13 / 16);
        pl.tint[1][i] = gfx_mix(dark ? c->bg : c->mut, gfx_mix(c->acc, dark ? c->text : c->bg, i / 4), 6 + i * 10 / 16);
        pl.tint[2][i] = gfx_mix(pl.tint[0][i], c->hot2, 3);
        pl.tint[3][i] = gfx_mix(pl.tint[1][i], c->hot2, 3);
    }
}

static void sat_work(ui_t *u)
{
    static int32_t lat, lon;
    uint32_t t = utc_now(u);
    if (!atlas_sats || !u->placed || !t || u->pc || u->screen == SC_TX) return;
    if (!pass_n || lat - u->lat > 3000 || u->lat - lat > 3000 || lon - u->lon > 3000 || u->lon - lon > 3000) { lat = u->lat; lon = u->lon; pass_forget(); }
    rest();
    pass_work(t, u->lat, u->lon);
    rest();
    if (u->screen != SC_SAT) return;
    if (t != sv.t) sat_follow(u, t);
    globe_work();
    if (gl.fresh && (gl.turned || pl.t != sv.t || pl.theme != u->theme + 1)) globe_plan(u);
    uint32_t w = t / 120 - WAY_OLD;
    if (w != sv.way_t) {                               /* two minutes on: everything moves up by one */
        int by = w - sv.way_t < WAY_N && w > sv.way_t ? (int)(w - sv.way_t) : WAY_N;
        for (int i = 0; i + by < WAY_N; i++) for (int k = 0; k < 3; k++) sv.way[i][k] = sv.way[i + by][k];
        sv.way_t = w;
        sv.way_at = (uint8_t)(sv.way_at > by ? sv.way_at - by : 0);
    } else if (sv.way_at < WAY_N) {
        v14_t v = shrink(sat_at(&sv.s, (w + sv.way_at) * 120));
        sv.way[sv.way_at][0] = (int8_t)(v.x * 127 >> 14);
        sv.way[sv.way_at][1] = (int8_t)(v.y * 127 >> 14);
        sv.way[sv.way_at][2] = (int8_t)(v.z * 127 >> 14);
        if (++sv.way_at == WAY_N) gl.turned = 1;          /* all there: show it */
    }
    const pass_t *p = &pass[sv.i];
    if (p->aos < 2) { sv.arc_at = 0; return; }
    if (sv.arc_for != p->aos) { sv.arc_for = p->aos; sv.arc_at = 0; }
    if (sv.arc_at < SKY_N) {
        look_t l = sat_look(sat_at(&sv.s, p->aos + (p->los - p->aos) * sv.arc_at / (SKY_N - 1)), u->lat, u->lon);
        uint32_t a = (uint32_t)l.az * 119305u;
        int32_t r = (9000 - (l.el < 0 ? 0 : l.el)) * 44 / 900;            /* tenths of a pixel: the horizon is 44 pixels out */
        sv.arc[sv.arc_at][0] = (int8_t)(((int64_t)sin30(a) * r >> 30) / 10 + 0);
        sv.arc[sv.arc_at][1] = (int8_t)(-((int64_t)cos30(a) * r >> 30) / 10);
        sv.arc_at++;
    }
}

static void sat_open(ui_t *u, int i)
{
    sv.i = (uint8_t)i;
    sat_get(i, &sv.s);
    sv.t = sv.arc_for = sv.way_t = 0;
    sv.way_at = sv.arc_at = sv.armed = 0;
    gl.fresh = 0;
    gl.ready = 1;
    u->screen = SC_SAT;
}

static void sat_name(char *d, const sat_t *s) { int i = 0; for (; i < 8 && s->name[i]; i++) d[i] = s->name[i]; d[i] = 0; }

static void sat_tune(ui_t *u)
{
    char *p = (char *)&u->tune;
    if (u->tuned) { u->tuned = u->live = 0; u->changed++; return; }
    for (unsigned k = 0; k < sizeof u->tune; k++) p[k] = 0;
    sat_name(u->tune.name, &sv.s);
    u->tune.rx = shifted(sv.s.rx, sv.speed);
    u->tune.tx = shifted(sv.s.tx, -sv.speed);
    u->tune.tone = sv.s.tone;
    u->tune_find = sv.armed = 0;
    listen_to(u, SC_SAT);
}

/* ---- drawing ---- */

static char *left(char *p, uint32_t s)                    /* 4:05, 12:34 or 3h 20m */
{
    if (s < 3600) { clock2(p, s / 60, s % 60, 1); while (*p) p++; return p; }
    p = put(num(p, s / 3600, 1), "h ");
    return put(num(p, s / 60 % 60, 2), "m");
}

static void dots(int x, int y, int x2, int y2, int r, uint16_t c)      /* a smooth stroke; all in sixteenths */
{
    rest();
    if (!gfx_sees((y < y2 ? y : y2) / 16 - 3, (y < y2 ? y2 - y : y - y2) / 16 + 7)) return;
    int dx = x2 - x, dy = y2 - y, a = dx < 0 ? -dx : dx, b = dy < 0 ? -dy : dy, n = ((a > b ? a : b) + 17) / 18;
    if (n < 1) n = 1;
    int px = dx * 256 / n, py = dy * 256 / n;
    for (int i = 0; i < n; i++) gfx_disc(x + (px * i >> 8), y + (py * i >> 8), r, c);
}

static void ball(int r, uint16_t c)                       /* a big disc around the middle, a row at a time; r in sixteenths */
{
    for (int y = -(r >> 4) - 1; y <= (r >> 4) + 1; y++) {
        int q = r * r - y * y * 256;
        if (q <= 0 || !gfx_line(G_Y + y)) continue;
        int h = (int)root((uint32_t)q), w = (h - 8) >> 4;
        if (h < 8) continue;
        if (gfx_idle) gfx_idle();
        gfx_rect(G_X - w, G_Y + y, 2 * w + 1, 1, c);
        gfx_px(G_X - w - 1, G_Y + y, (h - 8) & 15, c);
        gfx_px(G_X + w + 1, G_Y + y, (h - 8) & 15, c);
    }
}

static int degree(int x, int y, uint16_t c, uint16_t bg)  /* the little ring after a number */
{
    gfx_disc(x * 16 + 36, y * 16 + 68, 34, c);
    gfx_disc(x * 16 + 36, y * 16 + 68, 16, bg);
    return x + 8;
}

static void draw_globe(const ui_t *u)
{
    ball((G_R + 2) * 16, T->line);                        /* the air */
    for (int y = -G_R; y <= G_R; y++) {
        uint16_t *p = gfx_line(G_Y + y);
        if (!p) continue;
        const uint8_t *bits = gl.land[y + G_R];
        int z = 0, d = G_R * G_R - y * y;
        for (int x = -G_R; x <= G_R; x++) {
            int q = d - x * x;
            if (q < 0) continue;
            if (!(x & 7)) rest();
            while ((z + 1) * (z + 1) <= q) z++;
            while (z * z > q) z--;
            int day = (((pl.ux * x - pl.uy * y + pl.uz * z) >> 10) * 7125 >> 16) + 5;        /* 0 past dusk, 16 in full day, with a soft edge */
            day = day < 0 ? 0 : day > 16 ? 16 : day;
            int a = day * (22 + z) >> 6;                  /* darker toward the rim */
            if (a > 16) a = 16;
            int in = (pl.sx * x - pl.sy * y + pl.sz * z) >> 6 > pl.lim ? 2 : 0;
            p[G_X + x] = pl.tint[in + (bits[(x + G_R) >> 3] >> ((x + G_R) & 7) & 1)][a];
        }
    }
    for (int i = 1; i < RING_N; i++) {                    /* how far away it can be worked */
        const int16_t *a = pl.ring[i - 1], *b = pl.ring[i];
        if (a[0] != HIDDEN && b[0] != HIDDEN) dots(a[0], a[1], b[0], b[1], 14, T->hot2);
    }
    const pass_t *q = &pass[sv.i];
    for (int i = 1; i < WAY_N; i++) {                     /* its path: behind, ahead, and where you can hear it */
        const int16_t *a = pl.way[i - 1], *b = pl.way[i];
        if (a[0] == HIDDEN || b[0] == HIDDEN) continue;
        uint32_t at = (sv.way_t + (uint32_t)i) * 120;
        int mine = q->aos > 1 && at > q->aos && at < q->los + 120;
        dots(a[0], a[1], b[0], b[1], mine ? 22 : 12, mine ? T->hot : at <= sv.t ? gfx_mix(T->bg, T->text, 8) : T->text);
    }
    if (pl.me[0] != HIDDEN) { gfx_disc(pl.me[0], pl.me[1], 66, T->bg); gfx_disc(pl.me[0], pl.me[1], 50, T->text); gfx_disc(pl.me[0], pl.me[1], 26, T->bg); }
    if (pl.sat[0] != HIDDEN) {
        int beat = (int)(u->now / 125 % 8);
        gfx_disc(pl.sat[0], pl.sat[1], 76 + beat * 7, gfx_mix(T->bg, T->hot2, 12 - beat));
        gfx_disc(pl.sat[0], pl.sat[1], 66, T->bg);
        gfx_disc(pl.sat[0], pl.sat[1], 50, T->hot2);
    }
}

static void draw_dome(void)                               /* the sky from where you stand: north up, overhead in the middle */
{
    int x0 = G_X * 16 + 8, y0 = G_Y * 16 + 8;
    ball(46 * 16, T->acc);
    for (int i = 0; i < 3; i++) {
        ball((44 - i * 15) * 16 + 8, T->line);
        ball((44 - i * 15) * 16 - 8, gfx_mix(T->panel, T->arm, i * 5));
    }
    gfx_textc(&font_small, G_X, G_Y - 45, T->text, "N");
    gfx_textc(&font_small, G_X, G_Y + 31, T->mut, "S");
    gfx_textc(&font_small, G_X + 38, G_Y - 7, T->mut, "E");
    gfx_textc(&font_small, G_X - 37, G_Y - 7, T->mut, "W");
    for (int i = 1; i < sv.arc_at; i++) dots(x0 + sv.arc[i - 1][0] * 16, y0 + sv.arc[i - 1][1] * 16, x0 + sv.arc[i][0] * 16, y0 + sv.arc[i][1] * 16, 20, T->text);
    if (!sv.arc_at) return;
    gfx_disc(x0 + sv.arc[0][0] * 16, y0 + sv.arc[0][1] * 16, 56, T->acc);               /* where it comes up */
    if (sv.arc_at == SKY_N) gfx_disc(x0 + sv.arc[SKY_N - 1][0] * 16, y0 + sv.arc[SKY_N - 1][1] * 16, 56, T->hot);
    if (sv.look.el < 0) return;
    uint32_t a = (uint32_t)sv.look.az * 119305u;
    int r = (9000 - sv.look.el) * 44 / 90 * 16 / 100;
    int x = x0 + (int)((int64_t)sin30(a) * r >> 30), y = y0 - (int)((int64_t)cos30(a) * r >> 30);
    gfx_disc(x, y, 96, T->bg);
    gfx_disc(x, y, 76, T->hot2);
}

static void draw_sat(const ui_t *u)
{
    char s[24];
    const pass_t *q = &pass[sv.i];
    int mine = u->tuned && u->tune_from == SC_SAT, xr = LEFT + WIDE - 1, xc = 123;
    sat_name(s, &sv.s);
    gfx_text(&font_name, LEFT + 2, HEAD, T->text, s);
    freq(s, mine ? u->tune.rx / 100 * 100 : sv.s.rx);
    gfx_textr(&font_small, xr, 1 + HEAD, mine ? T->acc : T->mut, s);
    if (mine) gfx_rrect(xr - 41, 15 + HEAD / 2, 42, 13, 6, sv.armed ? T->hot : u->live ? T->acc : T->arm);
    gfx_textr(&font_small, xr - (mine ? 5 : 0), 15 + HEAD / 2, !mine ? T->acc : sv.armed || u->live ? T->bg : T->text, sv.armed ? "Arm" : mine ? u->live ? "Heard" : "Tuned" : "Tune");
    if (!sv.t || (!sv.sky && !gl.fresh)) { gfx_textc(&font_town, MID, 65, T->text, !u->placed ? WAITING : "Working it out"); return; }
    if (sv.sky) draw_dome(); else draw_globe(u);
    int up = q->aos > 1 && sv.t >= q->aos && sv.t <= q->los;
    if (q->aos < 2) {
        gfx_textc(&font_small, xc, 42, T->mut, q->aos ? "No pass" : "Looking");
        if (q->aos) gfx_textc(&font_small, xc, 56, T->mut, "for 2 days");
    } else {
        uint32_t n = up ? q->los - sv.t : q->aos - sv.t;
        gfx_rrect(99, 31, 48, 32, 7, up ? n < 60 ? T->hot : T->acc : T->panel);
        gfx_textc(&font_small, xc, 32, up ? T->bg : T->mut, up ? "Ends in" : "Starts in");
        left(s, n);
        gfx_textc(n < 36000 ? &font_town : &font_small, xc, n < 36000 ? 45 : 47, up ? T->bg : T->text, s);
        if (up) {                                         /* how much of the pass has gone */
            gfx_rrect(99, 66, 48, 4, 2, T->line);
            int w = (int)((sv.t - q->aos) * 48 / (q->los - q->aos + 1));
            if (w > 3) gfx_rrect(99, 66, w, 4, 2, T->hot2);
        }
        num(put(s, "Peak "), (uint32_t)q->peak, 1);
        int w = gfx_width(&font_small, s);
        gfx_text(&font_small, xc - w / 2 - 2, 71, T->text, s);
        degree(xc - w / 2 - 2 + w, 71, T->text, T->bg);
    }
    int way = up || q->aos < 2 ? sv.look.az / 100 : q->az_up;            /* before it comes: where to face */
    compass(xc, 103, 15, way % 360, up ? T->hot2 : T->line, T->bg, T->text, T->hot2);
    if (up) { num(s, (uint32_t)(sv.look.el < 0 ? 0 : sv.look.el / 100), 1); gfx_textr(&font_small, xr, 115, T->hot2, s); }
}

static void draw_sats(const ui_t *u)
{
    char s[24], *p;
    sat_t b;
    uint32_t t = utc_now(u);
    if (!atlas_sats || !t || !u->placed || !pass_n) {
        header("Satellites", 0);
        gfx_rrect(LEFT, 17, WIDE, 47, 8, T->panel);
        gfx_textc(&font_town, MID, 31, T->text, !atlas_sats ? "No orbits yet" : NEED_TIME(u));
        gfx_textc(&font_small, MID, 74, T->mut, !atlas_sats ? "Load them from the Places" : NEED_HOW(u));
        if (!atlas_sats) gfx_textc(&font_small, MID, 90, T->mut, "page on the website");
        return;
    }
    int cur = u->cursor < pass_n ? u->cursor : 0;
    sat_get(pass_order[cur], &b);
    int old = (int)((t - b.epoch) / 86400);
    p = num(s, (uint32_t)old, 1);
    put(p, " days old");
    header("Satellites", old > 14 ? s : 0);
    gfx_rrect(LEFT, 17, WIDE, 73, 8, T->hot);
    sat_name(s, &b);
    gfx_text(&font_name, INK, 20, T->bg, s);
    const pass_t *q = &pass[pass_order[cur]];
    if (q->aos < 2) gfx_text(&font_town, INK, 49, T->bg, q->aos ? "None for 2 days" : "Working it out");
    else {
        int up = t >= q->aos;
        uint32_t n = up ? q->los > t ? q->los - t : 0 : q->aos - t;
        p = put(s, up ? "Ends in " : "Starts in ");
        left(p, n);
        gfx_text(&font_town, INK, 49, T->bg, s);
        num(put(s, "Peak "), (uint32_t)q->peak, 1);
        degree(gfx_text(&font_small, INK, 71, T->bg, s), 71, T->bg, T->hot);
        p = put(put(s, point(q->az_up)), " to ");
        put(p, point(q->az_down));
        gfx_textr(&font_small, INK + INK_W, 71, T->bg, s);
    }
    for (int i = 1; i < 3 && i < pass_n; i++) {
        int k = pass_order[(cur + i) % pass_n], y = 92 + (i - 1) * 16;
        sat_get(k, &b);
        sat_name(s, &b);
        gfx_text(&font_small, LEFT + 3, y, T->text, s);
        q = &pass[k];
        if (q->aos < 2) { gfx_textr(&font_small, LEFT + WIDE - 3, y, T->mut, q->aos ? "None" : "..."); continue; }
        num(put(s, "Peak "), (uint32_t)q->peak, 1);
        gfx_text(&font_small, LEFT + 52, y, T->mut, s);
        if (t >= q->aos) put(s, "Now");
        else left(s, q->aos - t);
        gfx_textr(&font_small, LEFT + WIDE - 3, y, T->acc, s);
    }
}

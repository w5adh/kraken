#include "ui.h"
#include "gfx.h"
#include "assets.h"
#include "angle.h"
#include "atlas.h"
#include "art.h"

/* ---- small text helpers, no C library needed ---- */

static char *put(char *p, const char *s) { while ((*p = ch(s++)) != 0) p++; return p; }
static char *loud(char *p, const char *s)                 /* in capitals */
{
    char *from = p;
    p = put(p, s);
    for (; *from; from++) if (*from >= 'a' && *from <= 'z') *from = (char)(*from - 32);
    return p;
}

static char *num(char *p, uint32_t v, int width)          /* zero-padded to width */
{
    char t[11];
    int n = 0;
    do { t[n++] = (char)('0' + v % 10); v /= 10; } while (v);
    while (n < width) t[n++] = '0';
    while (n) *p++ = t[--n];
    *p = 0;
    return p;
}

static void freq(char *p, uint32_t f)                     /* 146.715, or 462.5625 when it needs it */
{
    p = num(p, f / 100000, 1);
    *p++ = '.';
    uint32_t r = f % 100000;
    if (r % 100 == 0) num(p, r / 100, 3);
    else if (r % 10 == 0) num(p, r / 10, 4);
    else num(p, r, 5);
}

static int twelve(const ui_t *u, int h) { return u->h24 ? h : h % 12 ? h % 12 : 12; }

static void clock2(char *p, unsigned a, unsigned b, int w)
{
    p = num(p, a, w);
    *p++ = ':';
    num(p, b, 2);
}

/* ---- rules ---- */

/* The bands the radio's transmitter covers. */
int ui_in_band(uint32_t f)
{
    return (f >= 13600000 && f < 17400000) || (f >= 22000000 && f < 26000000) || (f >= 40000000 && f < 48000000);
}

/* NOAA weather, aircraft and the military distress frequency are always listen only. Everything else
 * follows the user's lock. */
int ui_can_transmit(const chan_t *c)
{
    if (!c->tx || (c->flags & (CH_LISTEN | CH_AM))) return 0;
    if (!ui_in_band(c->tx) || (c->tx >= 24290000 && c->tx <= 24310000)) return 0;
    return !(c->tx >= 16239000 && c->tx <= 16256000);
}

/* Reverse needs a repeater: a different input, on a band this radio hears. */
static int has_input(const chan_t *c) { return c->tx && c->tx != c->rx && ui_in_band(c->tx) && !(c->flags & CH_AM); }

void ui_channel(const ui_t *u, int side, chan_t *c)
{
    if (u->tuned && side == u->active) { *c = u->tune; return; }
    store_get(u->zone[side], u->chan[side], c);
    if (u->quick_zone != u->zone[side] || u->quick_chan != u->chan[side]) return;
    if (u->power) c->flags = (uint8_t)((c->flags & ~(CH_LOW | CH_MID)) | (u->power == 3 ? CH_LOW : u->power == 2 ? CH_MID : 0));
    if (u->reverse && has_input(c)) { c->rx = c->tx; c->rx_tone = 0; }
}

static int skip_at(const ui_t *u, int z, int i)
{
    int k = 0;
    while (k < u->skip_n && (u->skip[k].zone != z || u->skip[k].chan != i)) k++;
    return k;
}

int ui_skipped(const ui_t *u, int z, int i)
{
    chan_t c;
    store_get(z, i, &c);
    return (c.flags & CH_SKIP) || skip_at(u, z, i) < u->skip_n;
}

static int letter(char c) { return c >= 'A' && c <= 'Z'; }
static int digit(char c) { return c >= '0' && c <= '9'; }

int ui_split(const char *s, char *call, char *place)
{
    int n = 0, d = 0;
    while (letter(s[n]) || digit(s[n])) d += digit(s[n++]);
    if (s[n] != '/' || n < 3 || n > 6 || !d || !letter(s[n - 1]) || !s[n + 1]) return 0;
    if (!letter(s[0]) && !letter(s[1])) return 0;
    for (int i = 0; i < n; i++) call[i] = s[i];
    call[n] = 0;
    put(place, s + n + 1);
    return 1;
}

/* Picks the largest pair of sizes that fits; returns 0 if even the smallest does not. */
int ui_fit(const char *call, const char *place, int w, const font_t **f, const font_t **p)
{
    for (int i = 0; i < 4; i++) {
        *f = i < 2 ? &font_name : &font_long;
        *p = i & 1 ? &font_small : &font_town;
        if (gfx_width(*f, call) + gfx_width(*p, place) + 3 <= w) return 1;
    }
    return 0;
}

/* ---- pieces ---- */

static const theme_t *T;
static void colors(const ui_t *u)                         /* the scheme in use; on some radios it is in the memory chip */
{
    static ART_ROOM(room, sizeof(theme_t)) __attribute__((aligned(4)));
    T = (const theme_t *)(const void *)art((const uint8_t *)&themes[u->theme], sizeof(theme_t), room);
}

#ifdef K5PLUS
#ifdef UV22
#define GO "Green"
#define NO "Red"
#else
#define GO "Menu"
#define NO "Exit"
#endif
#define WAITING "No place set"
#define NEED_TIME(u) (!(u)->placed ? WAITING : (u)->timed ? "Working it out" : "Clock not set")
#define NEED_SKY "Choose one in Places"
#define NEED_HOW(u) (!(u)->placed ? "Choose one in Places" : (u)->timed ? "" : "Set it in Clock")
#else
#define GO "Green"
#define NO "Blue"
#define WAITING "Waiting for GPS"
#define NEED_TIME(u) WAITING
#define NEED_SKY "It needs a view of the sky"
#define NEED_HOW(u) "It gives the time and place"
#endif
#define LEFT 2                                            /* cards: 144 wide, 2 clear on each side */
#define WIDE (SEEN_W - 2 * LEFT)
#define MID (SEEN_W / 2)
#define INK (LEFT + 7)                                    /* text in a card */
#define INK_W (WIDE - 14)

/* The channel name is always the biggest thing on the screen. When a CALLSIGN/PLACE name is long,
 * the place gets smaller first, and the callsign only if that is still not enough. */
static void name_line(int x, int w, int y, uint16_t c, const char *name)
{
    char call[NAME_LEN + 1], place[NAME_LEN + 1];
    if (ui_split(name, call, place)) {
        const font_t *f, *p;
        ui_fit(call, place, w, &f, &p);
        gfx_text(f, x, f == &font_name ? y : y + 6, c, call);
        gfx_textr(p, x + w, p == &font_town ? y + 11 : y + 13, c, place);
        return;
    }
    if (gfx_width(&font_name, name) <= w) gfx_text(&font_name, x, y, c, name);
    else if (gfx_width(&font_long, name) <= w) gfx_text(&font_long, x, y + 4, c, name);
    else gfx_text(&font_town, x, y + 8, c, name);
}

static void call_of(uint32_t v, char *s);

static void status_bar(const ui_t *u)
{
    char s[12];
    if (u->hour < 24) {
        clock2(s, (unsigned)twelve(u, u->hour), u->minute, 1);
        gfx_text(&font_small, LEFT + 3, 2 + HEAD, T->text, s);
    } else gfx_text(&font_small, LEFT + 3, 2 + HEAD, T->mut, "Kraken");
    if (u->monitor || u->scanning) gfx_textc(&font_small, MID - 2, 2 + HEAD, T->hot2, u->monitor ? "MONITOR" : "SCAN");
    else if (u->mail == MAIL_GOING) gfx_textc(&font_small, MID - 2, 2 + HEAD, T->hot2, "PLACE");
    else if (u->mate_at && u->now - u->mate_at < 10000) { call_of(u->mates[0].call, s); gfx_textc(&font_small, MID - 2, 2 + HEAD, T->acc, s); }      /* somebody of your group */
    else if (u->unseen) {
        put(num(s, u->unseen, 1), " missed");
        gfx_textc(&font_small, MID - 2, 2 + HEAD, T->hot2, s);
    } else if (u->storm) gfx_textc(&font_small, MID - 2, 2 + HEAD, u->wx_meter ? T->acc : T->hot2, u->gps_fix ? "GPS WX" : "WX");
    else if (u->gps_fix) gfx_textc(&font_small, MID - 2, 2 + HEAD, T->acc, "GPS");
    if (u->battery > 100) return;
    int x = LEFT + WIDE - 19, low = u->battery <= 20;     /* the exact level, then the picture */
    put(num(s, u->battery, 1), "%");
    gfx_textr(&font_small, x - 2, 2 + HEAD, low ? T->hot2 : T->text, s);
    gfx_frame(x, 4 + HEAD, 16, 9, 3, T->text, T->bg);
    gfx_rect(x + 16, 7 + HEAD, 2, 3, T->text);
    int w = (u->battery * 12 + 50) / 100;
    if (w) gfx_rect(x + 2, 6 + HEAD, w, 5, low ? T->hot : T->live);
}

static int edge(const uint16_t *p) { uint16_t v; ART_ROOM(room, 2); const uint8_t *b = art((const uint8_t *)p, 2, room); v = (uint16_t)(b[0] | b[1] << 8); return v; }

static void meter(int y, int lit, uint16_t skin, uint16_t on)
{
    for (int x = 0; x < WIDE; x++) {
        if (!(x & 15) && gfx_idle) gfx_idle();
        int t = x * TENTACLE_W / WIDE, a = edge(&tentacle_top[t]), b = edge(&tentacle_bot[t]);
        for (int r = a >> 4; r <= b >> 4; r++) {
            int c0 = r * 16 > a ? r * 16 : a, c1 = r * 16 + 16 < b ? r * 16 + 16 : b;
            gfx_px(LEFT + x, y + r, c1 - c0, skin);
        }
    }
    for (int i = 0; i < 10; i++)
        gfx_disc(LEFT * 16 + suckers[i][0] * WIDE / TENTACLE_W, y * 16 + suckers[i][1], suckers[i][2], i < lit ? on : T->bg);
}

static void header(const char *title, const char *right)
{
    gfx_text(&font_town, LEFT + 3, HEAD ? HEAD + 1 : 0, T->text, title);
    if (right) gfx_textr(&font_small, LEFT + WIDE - 3, 2 + HEAD, T->mut, right);
}

/* ---- screens ---- */

static void whole_kraken(int x, int y, int w, int h, const uint8_t *bits, uint16_t c) { gfx_mask(MID - KRAKEN_W / 2 + x, 3 + y, w, h, bits, c); }

static void logo(void)
{
    whole_kraken(BODY_BOX, BODY_SIZE, kraken_body, T->acc);
    whole_kraken(DARK_BOX, DARK_SIZE, kraken_dark, T->bg);
    whole_kraken(EYE_BOX, EYE_SIZE, kraken_eye, T->hot);
}

static void draw_start(void)
{
    logo();
    gfx_mask(MID - WORD_W / 2, 81, WORD_W, WORD_H, kraken_word, T->text);
    gfx_textc(&font_small, MID, 112, T->acc, KRAKEN_VERSION);
}

static int reversed(const ui_t *u, int side)
{
    chan_t c;
    store_get(u->zone[side], u->chan[side], &c);
    return u->reverse && u->quick_zone == u->zone[side] && u->quick_chan == u->chan[side] && has_input(&c);
}

static void home_panel(const ui_t *u, int i, int y)
{
    chan_t c;
    char s[24];
    int on = u->active == i;
    uint16_t ink = on ? T->text : T->mut;
    ui_channel(u, i, &c);
    gfx_frame(LEFT, y, WIDE, 53, 8, on ? T->acc : T->line, on ? T->panel : T->low);
    name_line(INK, INK_W, y + 7, ink, c.name);
    gfx_disc((INK + 6) * 16 + 8, (y + 42) * 16 + 8, 7 * 16, on ? T->acc : T->line);
    gfx_textc(&font_small, INK + 7, y + 37, on ? T->bg : T->text, i ? "B" : "A");
    freq(s, c.rx);
    gfx_text(&font_small, INK + 18, y + 37, ink, s);
    char *p = put(s, c.flags & CH_AM ? "AM  " : reversed(u, i) ? "Rev  " : "FM  ");
    put(p, !ui_can_transmit(&c) ? "Listen" : c.flags & CH_LOW ? "Low" : c.flags & CH_MID ? "Mid" : "High");
    gfx_textr(&font_small, INK + INK_W, y + 37, ink, s);
}

static void tone_text(char *s, const chan_t *c)           /* "DCS 023N", "Tone 88.5" or nothing */
{
    char *p = s;
    *s = 0;
    if (c->tone && c->tone < 600) {
        int k = dcs_code(c->tone);
        p = put(s, "DCS ");
        for (int i = 6; i >= 0; i -= 3) *p++ = (char)('0' + (k >> i & 7));
        put(p, c->tone > 105 ? "I" : "N");
    } else if (c->tone) {
        p = num(put(s, "Tone "), c->tone / 10, 1);
        *p++ = '.';
        num(p, c->tone % 10, 1);
    }
}

static void home_single(const ui_t *u)                    /* one channel, the whole screen */
{
    chan_t c;
    char s[24];
    int i = u->active;
    ui_channel(u, i, &c);
    gfx_frame(LEFT, 17, WIDE, 107, 8, T->acc, T->panel);
    gfx_disc((INK + 6) * 16 + 8, 30 * 16 + 8, 7 * 16, T->acc);
    gfx_textc(&font_small, INK + 7, 25, T->bg, i ? "B" : "A");
    gfx_textr(&font_small, INK + INK_W, 25, T->mut, "Single watch");
    name_line(INK, INK_W, 46, T->text, c.name);
    freq(s, c.rx);
    gfx_text(&font_town, INK, 80, T->text, s);
    tone_text(s, &c);
    gfx_textr(&font_small, INK + INK_W, 82, T->mut, s);
    gfx_text(&font_small, INK, 105, T->mut, store_zone_name(u->zone[i]));
    char *p = put(s, c.flags & CH_AM ? "AM  " : reversed(u, i) ? "Rev  " : "FM  ");
    put(p, !ui_can_transmit(&c) ? "Listen" : c.flags & CH_LOW ? "Low" : c.flags & CH_MID ? "Mid" : "High");
    gfx_textr(&font_small, INK + INK_W, 105, T->text, s);
}

static void draw_home(const ui_t *u)
{
    if (u->pc) {
        logo();
        gfx_textc(&font_town, MID, 83, T->text, "Connected to PC");
        gfx_textc(&font_small, MID, 108, T->mut, "Don't unplug the cable");
        return;
    }
    status_bar(u);
    if (u->no_channels) {
        gfx_textc(&font_town, MID, 48, T->text, "No channels found");
        gfx_textc(&font_small, MID, 72, T->mut, "Load them from your PC");
        return;
    }
    if (u->single) { home_single(u); return; }
    home_panel(u, 0, 17);
    home_panel(u, 1, 73);
}

static void draw_call(const ui_t *u)
{
    chan_t c;
    char s[24];
    int tx = u->screen == SC_TX, locked = u->screen == SC_LOCKED;
    int side = u->screen == SC_RX ? u->rx_side : u->active;
    uint16_t fill = tx || locked ? T->hot : T->live;
    ui_channel(u, side, &c);
    status_bar(u);
    gfx_rrect(LEFT, 17, WIDE, 71, 8, fill);
    char *p = put(s, tx ? "Transmitting " : locked ? u->refused == REF_TIME ? "Stopped " : "Listen only " : "Receiving ");
    put(p, side ? "B" : "A");
    if (!tx && !locked && u->flipped && u->now - u->flipped < 2500) put(s, u->single ? "Single watch" : "Dual watch");
    gfx_text(&font_small, INK, 20, T->bg, s);
    if (!locked) {
        clock2(s, u->seconds / 60, u->seconds % 60, 1);
        gfx_textr(&font_small, INK + INK_W, 20, T->bg, s);
    }
    name_line(INK, INK_W, 37, T->bg, c.name);
    freq(s, tx ? c.tx : c.rx);
    gfx_text(&font_town, INK, 69, T->bg, s);
    tone_text(s, &c);
    gfx_textr(&font_small, INK + INK_W, 71, T->bg, s);
    if (locked) {
        gfx_textc(&font_town, MID, 92, T->text, "Not transmitting");
        gfx_textc(&font_small, MID, 110, T->mut, u->refused == REF_TIME ? "Talked over 3 minutes" : u->no_transmit ? "Calibration not found" : c.flags & CH_LISTEN ? "Unlock it in Channels" : "Receive-only channel");
        return;
    }
    meter(89, u->meter, tx ? T->hotarm : T->arm, tx ? T->hot : T->live);
    gfx_text(&font_small, LEFT + 3, 111, T->text, tx ? "Power" : "Signal");
    if (tx) put(s, c.flags & CH_LOW ? "Low" : c.flags & CH_MID ? "Mid" : "High");
    else if (u->meter > 9) put(s, "S9+");
    else { s[0] = 'S'; num(s + 1, u->meter, 1); }
    gfx_textr(&font_small, LEFT + WIDE - 3, 111, tx ? T->hot2 : T->live, s);
}

/* The quick menu: an arm with six suckers, in the order of the number keys. */
static void draw_quick(const ui_t *u)
{
    static const char *const names[6] = { "Light", "Monitor", "Reverse", "Power", "Squelch", "Skip" };
    chan_t c, was;
    int a = u->active;
    store_get(u->zone[a], u->chan[a], &was);
    ui_channel(u, a, &c);
    header("Quick", gfx_width(&font_small, was.name) < 92 ? was.name : 0);
    for (int i = 0; i < 6; i++) {
        int x = LEFT + 25 + i % 3 * 48, y = i < 3 ? 39 : 92, on = 0;
        char s[12];
        const char *v = s;
        if (i % 3 == 0) gfx_rrect(LEFT, y - 7, WIDE, 14, 7, T->arm);
        if (i == 0) on = u->torch;
        else if (i == 1) on = u->monitor;
        else if (i == 2) on = reversed(u, a);
        else if (i == 5) on = ui_skipped(u, u->zone[a], u->chan[a]);
        v = on ? "On" : "Off";
        if (i == 2 && !has_input(&was)) v = "--";
        if (i == 3) { v = !ui_can_transmit(&c) ? "--" : c.flags & CH_LOW ? "Low" : c.flags & CH_MID ? "Mid" : "High"; on = ui_can_transmit(&c) && u->power && c.flags != was.flags; }
        if (i == 4) { num(s, u->squelch, 1); v = s; }
        gfx_disc(x * 16 + 8, y * 16 + 8, 19 * 16, u->cursor == i ? T->hot : on ? T->acc : T->line);
        gfx_disc(x * 16 + 8, y * 16 + 8, 16 * 16, on ? T->acc : T->panel);
        uint16_t ink = on ? T->bg : T->text;
        char word[12];
        put(word, v);                                     /* s is about to hold the number */
        num(s, (uint32_t)i + 1, 1);
        gfx_disc((x - 15) * 16 + 8, (y - 13) * 16 + 8, 7 * 16 + 8, T->bg);
        gfx_textc(&font_small, x - 14, y - 20, T->hot2, s);
        gfx_textc(&font_small, x + 1, y - 6, ink, word);
        gfx_textc(&font_small, x + 1, y + 20, T->text, names[i]);
    }
}

#ifdef K5PLUS
#define PLACE_ITEM "Places"
#else
#define PLACE_ITEM "GPS"
#endif
enum { M_CHANNELS, M_ZONES, M_NEAR, M_STORM, M_SATS, M_SCAN, M_SCOPE, M_MISSED, M_FM, M_GROUP, M_EDIT, M_GPS, M_CLOCK, M_SCREEN, M_COLORS, M_ABOUT, MENU_N };
static const char *const menu_items[] = { "Channels", "Zones", "Near me", "Storm Watch", "Satellites", "Scan", "Band scope", "Missed calls", "FM radio", "My group", "Edit channel", PLACE_ITEM, "Clock", "Screen", "Colors", "About" };
static const uint16_t dim_s[DIM_N] = { 0, 10, 20, 30, 60, 120 }, dark_s[DARK_N] = { 0, 15, 30, 60, 120, 300 };       /* seconds; 0 = never */
static const char *const storm_modes[] = { "Off", "My county", "All alerts" };

static void list_row(int row, int sel, const char *l, const char *r)
{
    int y = 17 + row * 28;
    gfx_rrect(LEFT, y, WIDE, 26, 7, sel ? T->hot : T->panel);
    uint16_t ink = sel ? T->bg : T->text;
    int rw = r ? gfx_width(&font_small, r) + 6 : 0;
    const font_t *f = gfx_width(&font_town, l) + rw <= INK_W ? &font_town : &font_small;
    gfx_text(f, INK, f == &font_town ? y + 6 : y + 8, ink, l);
    if (r) gfx_textr(&font_small, INK + INK_W, y + 8, ink, r);
}

static int zone_locked(int z)
{
    chan_t c;
    for (int i = 0; i < store_count(z); i++) {
        store_get(z, i, &c);
        if (ui_can_transmit(&c)) return 0;
    }
    return store_count(z) > 0;
}

/* ---- the clock: set by GPS, kept by the processor in between ---- */

static const char *const tz_names[7] = { "US Eastern", "US Central", "US Mountain", "US Pacific", "US Alaska", "Arizona", "Hawaii" };

static int tz_hours(int z)
{
    static const int8_t us[7] = { -5, -6, -7, -8, -9, -7, -10 };
    return z < 7 ? us[z] : z - 19;
}

int ui_zone_from(int h)
{
    if (h < -12 || h > 12) return 19;
    return h <= -5 && h >= -9 ? -5 - h : h + 19;
}

/* US daylight time: 2:00 on the second Sunday of March to 2:00 on the first Sunday of November.
 * day = local standard day since January 1, 2000, a Saturday; t = seconds into it. */
static int summer(uint32_t day, uint32_t t)
{
    uint32_t y = 0, n;
    while (day >= (n = y & 3 ? 365u : 366u)) { day -= n; y++; }
    uint32_t start = y * 365 + (y + 3) / 4, leap = !(y & 3);
    uint32_t mar = 59 + leap, nov = 304 + leap;
    mar += (7 - (start + mar + 6) % 7) % 7 + 7;
    nov += (7 - (start + nov + 6) % 7) % 7;
    if (day == mar) return t >= 7200;
    if (day == nov) return t < 3600;                      /* 2:00 daylight time is 1:00 standard */
    return day > mar && day < nov;
}

static void keep_time(ui_t *u)
{
    if (!u->timed) return;
    uint32_t s = u->utc + (u->now - u->utc_at) / 1000 + 86400;            /* a day ahead, so that it can't go below zero */
    int32_t l = (int32_t)s + tz_hours(u->tz) * 3600;
    if (u->day && u->tz < 5 && summer(u->day + (uint32_t)l / 86400 - 1, (uint32_t)l % 86400)) l += 3600;
    uint32_t t = (uint32_t)l % 86400;
    u->hour = (uint8_t)(t / 3600);
    u->minute = (uint8_t)(t / 60 % 60);
    u->second = (uint8_t)(t % 60);
}

#ifdef K5PLUS
/* No GPS: you are at one of the places the website sent, or nowhere known. */
static int place_at_now(const ui_t *u, char *name)        /* its number; 8 = none */
{
    int32_t la, lo;
    for (int i = 0; u->placed && i < atlas_places; i++) {
        atlas_place(i, name, &la, &lo);
        if (la == u->lat && lo == u->lon) return i;
    }
    return 8;
}
static void place_name(const ui_t *u, char *s) { if (place_at_now(u, s) == 8) put(s, u->placed ? "On" : "None"); }
#define CK 1                                              /* the clock's list begins with setting it */
#else
#define CK 0
#endif

static int edit_rows(const ui_t *u);
static const char *edit_row(const ui_t *u, int k, char *s, const char **r);
enum { G_SEND, G_SHARE, G_GROUP, G_CALL, G_N };
static const char *group_row(const ui_t *u, int k, char *s, const char **r);

static void draw_list(const ui_t *u)
{
    char s[24], *p;
    int n, cur = u->cursor;
    const char *title;
    if (u->screen == SC_MENU) { n = MENU_N; title = "Menu"; cur = u->menu; }
    else if (u->screen == SC_CHANNELS) { n = store_count(u->zone[u->active]); title = store_zone_name(u->zone[u->active]); }
    else if (u->screen == SC_ZONES) { n = store_zones(); title = "Zones"; }
    else if (u->screen == SC_MISSED) { n = u->missed_n; title = "Missed calls"; }
    else if (u->screen == SC_CLOCK) { n = ZONES_TIME + 1 + CK; title = "Clock"; }
    else if (u->screen == SC_SCREEN) { n = 3; title = "Screen"; }
#ifdef K5PLUS
    else if (u->screen == SC_GPS) { n = atlas_places; title = "Where are you?"; }
#endif
    else if (u->screen == SC_EDIT) { n = edit_rows(u); title = u->ed_chan == 255 ? "New channel" : "Edit channel"; }
    else if (u->screen == SC_SAVE) { n = store_zones(); title = "Save in"; }
    else if (u->screen == SC_GROUP) { n = u->mates_n + G_N; title = "My group"; }
    else { n = THEMES; title = "Colors"; }
    if (!n) {                                             /* only the missed calls and the places can be empty */
        header(title, 0);
        gfx_textc(&font_town, MID, 55, T->text, u->screen == SC_MISSED ? "None" : "No places yet");
        if (u->screen != SC_MISSED) gfx_textc(&font_small, MID, 76, T->mut, "Make them on the website");
        return;
    }
    p = num(s, (uint32_t)cur + 1, 1);
    p = put(p, " of ");
    num(p, (uint32_t)n, 1);
    header(title, s);
    int first = cur - cur % 4;
    for (int i = 0; i < 4 && first + i < n; i++) {
        int k = first + i;
        const char *l, *r = 0;
        chan_t c;
        if (u->screen == SC_MENU) {
            l = menu_items[k];
            if (k == M_CHANNELS) { num(s, (uint32_t)store_total(), 1); r = s; }
            if (k == M_ZONES) { num(s, (uint32_t)store_zones(), 1); r = s; }
            if (k == M_NEAR && near_n) { num(s, near_n, 1); r = s; }
            if (k == M_STORM) r = u->storm ? "On" : "Off";
            if (k == M_SATS && atlas_sats) { num(s, atlas_sats, 1); r = s; }
            if (k == M_SCAN) r = u->scanning ? "On" : "Off";
            if (k == M_MISSED) { num(s, u->missed_n, 1); r = u->missed_n ? s : "None"; }
#ifdef K5PLUS
            if (k == M_GPS) { s[0] = 0; place_name(u, s); r = s; }
#else
            if (k == M_GPS) r = u->gps_off ? "Off" : u->gps_fix ? "Fix" : "On";
#endif
            if (k == M_GROUP && u->mates_n) { num(s, u->mates_n, 1); r = s; }
            if (k == M_CLOCK && u->hour < 24) { clock2(s, (unsigned)twelve(u, u->hour), u->minute, 1); r = s; }
            if (k == M_COLORS) r = theme_names[u->theme];
        } else if (u->screen == SC_CHANNELS) {
            store_get(u->zone[u->active], k, &c);
            l = c.name;
            if (!ui_can_transmit(&c)) r = "Listen";
        } else if (u->screen == SC_EDIT) {
            l = edit_row(u, k, s, &r);
            if (k == cur && u->ed_on) { list_row(i, 1, r, "Up, Down"); continue; }
        } else if (u->screen == SC_GROUP) {
            l = group_row(u, k, s, &r);
        } else if (u->screen == SC_ZONES || u->screen == SC_SAVE) {
            l = store_zone_name(k);
            num(s, (uint32_t)store_count(k), 1);
            r = !store_count(k) ? "Empty" : store_count(k) > 99 ? "Full" : u->screen == SC_ZONES && zone_locked(k) ? "Listen" : s;
        } else if (u->screen == SC_MISSED) {              /* 3x 12m: three calls, the last one 12 minutes ago */
            const missed_t *m = &u->missed[k];
            uint32_t min = (u->now - m->last) / 60000;
            store_get(m->zone, m->chan, &c);
            l = c.name;
            p = s;
            if (m->count > 1) { p = num(p, m->count, 1); p = put(p, "x "); }
            uint32_t was = (u->now - m->last) / 1000, t = (uint32_t)u->hour * 3600 + u->minute * 60u + u->second;
            if (u->hour < 24 && was < 43200) {            /* the time it ended, once the clock is set */
                t = (t + 86400 - was) % 86400;
                clock2(p, (unsigned)twelve(u, (int)(t / 3600)), t / 60 % 60, 1);
            } else if (!min) put(p, "now");
            else if (min < 100) { p = num(p, min, 1); put(p, "m"); }
            else { p = num(p, min / 60 > 99 ? 99 : min / 60, 1); put(p, "h"); }
            r = s;
        } else if (u->screen == SC_SCREEN) {
            static const char *const row[3] = { "Dim after", "Off after", "Light on calls" };
            int t = k ? dark_s[u->dark] : dim_s[u->dim];
            l = row[k];
            r = s;
            if (k == 2) r = u->wake ? "On" : "Off";
            else if (!t) r = "Never";
            else put(num(s, (uint32_t)(t < 60 ? t : t / 60), 1), t < 60 ? " sec" : " min");
        } else if (u->screen == SC_CLOCK) {
            p = s;
            l = s;
#ifdef K5PLUS
            if (!k) { list_row(i, k == cur, "Set the time", 0); continue; }
            k--;
#endif
            if (!k) { l = "24-hour"; r = u->h24 ? "On" : "Off"; }
            else {
                if (k < 8) l = tz_names[k - 1];
                else {
                    int h = k - 20;
                    p = put(p, "UTC");
                    if (h) { *p++ = ' '; *p++ = h < 0 ? '-' : '+'; num(p, (uint32_t)(h < 0 ? -h : h), 1); }
                }
                if (k - 1 == u->tz) r = "In use";
            }
#ifdef K5PLUS
        } else if (u->screen == SC_GPS) {
            int32_t la, lo;
            atlas_place(k, s, &la, &lo);
            l = s;
            if (u->placed && la == u->lat && lo == u->lon) r = "Here";
#endif
        } else {
            l = theme_names[k];
            if (k == u->saved_theme) r = "In use";
        }
        list_row(i, first + i == cur, l, r);
    }
}

static int pointed(const ui_t *u) { return u->scope_pick < SCOPE_N ? u->scope_pick : u->scope_hit; }   /* the bar green tunes to */

/* The waterfall's colors, 64 steps: night blue, blue, cyan, green, yellow, orange, red, white. Night Watch keeps to its
 * reds, so as not to spoil anyone's eyes in the dark. */
#define NIGHT 8
static uint16_t glow[64];

static void mix_glow(const ui_t *u)
{
    static const struct { uint8_t at; uint16_t c; } stop[] = { { 0, 0x0022 }, { 9, 0x08A9 }, { 18, 0x0A17 }, { 27, 0x05DA }, { 35, 0x0E8C }, { 43, 0xEF02 },
        { 50, 0xFC00 }, { 57, 0xF986 }, { 63, 0xFFFE } };
    static uint8_t made = 255;
    if (made == u->theme) return;
    made = u->theme;
    for (int i = 0, k = 0; i < 64; i++) {
        if (u->theme == NIGHT) {
            glow[i] = i < 20 ? gfx_mix(T->bg, T->arm, i * 4 / 5) : i < 44 ? gfx_mix(T->arm, T->acc, (i - 20) * 2 / 3) : gfx_mix(T->acc, T->text, (i - 44) * 16 / 19);
            continue;
        }
        while (i > stop[k + 1].at) k++;
        glow[i] = gfx_mix(stop[k].c, stop[k + 1].c, (i - stop[k].at) * 16 / (stop[k + 1].at - stop[k].at));
    }
}

/* From 48 bars to 144 pixels: in between, the value runs in a straight line. Gives three times the value. There is no
 * division in the pixel loops, because the older processor has to do each one in software. */
static void spread(const uint8_t *v, uint8_t *o)
{
    *o++ = (uint8_t)(v[0] * 3);
    for (int b = 0; b < SCOPE_N - 1; b++, v++) {
        int a = v[0], n = v[1];
        *o++ = (uint8_t)(a * 3);
        *o++ = (uint8_t)(a * 2 + n);
        *o++ = (uint8_t)(a + n * 2);
    }
    *o++ = (uint8_t)(v[0] * 3);
    *o = (uint8_t)(v[0] * 3);
}

#define SPEC_Y 63                                         /* the foot of the spectrum; the waterfall hangs below it */
#define SPEC_H 22

#define SPAN (SCOPE_N * 3)
#define SPAN_X ((SEEN_W - SPAN) / 2)
static void draw_scope(const ui_t *u)
{
    chan_t c;
    char s[16];
    int hit = pointed(u), real = hit < SCOPE_N, named = real && u->scope_zone < 254;
    mix_glow(u);
    if (named) store_get(u->scope_zone, u->scope_chan, &c);
    else store_get(u->zone[u->active], u->chan[u->active], &c);
    if (!named) freq(s, u->scope_mid + (uint32_t)(hit * 2500) - SCOPE_HALF);
    else freq(s, c.rx);
    if (real && !named) gfx_text(&font_name, LEFT + 3, 2 + HEAD, T->text, s);  /* nobody you have saved: its frequency instead */
    else name_line(LEFT + 3, WIDE - 6, 2 + HEAD, real ? T->text : T->mut, c.name);     /* dim = your channel, in the middle of the scope */
    gfx_text(&font_small, LEFT + 3, 28 + DOWN, real ? T->acc : T->mut, !real ? "No signals" : named ? s : "Not saved");
    gfx_rrect(LEFT + WIDE - 42, 28 + DOWN, 40, 13, 6, T->acc);   /* what the green key does here */
    gfx_textc(&font_small, LEFT + WIDE - 22, 28 + DOWN, T->bg, "Tune");
    uint8_t at[SPAN + 2], top[SPAN + 2];
    if (gfx_sees(SPEC_Y - SPEC_H, SPEC_H)) {              /* the spectrum, lit from below */
        spread(u->scope, at);
        spread(u->peak, top);
        for (int x = 0; x < SPAN; x++) { at[x] = (uint8_t)((at[x] * 39 >> 8) + 1); top[x] = (uint8_t)((top[x] * 39 >> 8) + 1); }
        for (int y = SPEC_Y - SPEC_H; y < SPEC_Y; y++) {
            uint16_t *p = gfx_line(y);
            if (!p) continue;
            p += SPAN_X;
            int up = SPEC_Y - y;
            uint16_t body = glow[up * 2 + 10], edge = glow[up + 39], dot = gfx_mix(T->bg, T->text, 9);
            for (int x = 0; x < SPAN; x++) {
                if (up < at[x]) p[x] = body;
                else if (up == at[x]) p[x] = edge;
                else if (up == top[x] && up > 3) p[x] = dot;
            }
        }
    }
    for (int r = 0; r < FALL_N; r++) {                    /* the waterfall: the newest row on top */
        uint16_t *p = gfx_line(SPEC_Y + 1 + r);
        if (!p) continue;
        int k = u->fall_at - r;
        spread(u->fall[k < 0 ? k + FALL_N : k], at);
        p += SPAN_X;
        for (int x = 0; x < SPAN; x++) p[x] = glow[at[x] * 171 >> 8];
    }
    gfx_rect(LEFT, SPEC_Y, WIDE, 1, T->line);
    if (real) for (int i = 0; i < 4; i++) gfx_rect(SPAN_X + hit * 3 - 2 + i, SPEC_Y - 1 + i, 7 - 2 * i, 1, T->hot);      /* an arrow into the waterfall */
    freq(s, u->scope_mid - SCOPE_HALF);
    gfx_text(&font_small, LEFT + 1, 115, T->mut, s);
    freq(s, u->scope_mid);
    gfx_textc(&font_small, MID, 115, T->acc, s);          /* your channel */
    freq(s, u->scope_mid + SCOPE_HALF);
    gfx_textr(&font_small, LEFT + WIDE - 1, 115, T->mut, s);
}

static void draw_tuned(const ui_t *u)                     /* listening to what the scope found */
{
    char s[24];
    uint16_t fill = u->live ? T->live : T->panel, ink = u->live ? T->bg : T->text;
    header(u->live ? "Receiving" : u->tune_from == SC_TYPE ? "VFO" : "Tuned", u->tune_find ? NO ": back" : GO ": save");
    gfx_rrect(LEFT, 17, WIDE, 71, 8, fill);
    gfx_text(&font_small, INK, 20, ink, u->tune_from == SC_NEAR ? "Repeater near you" : u->tune_from == SC_STORM ? "NOAA weather" : u->tune_from == SC_TYPE ? "Up, Down: step" : u->tune_find ? "Finding it" : u->tune.tx ? "Saved channel" : "Not saved");
    name_line(INK, INK_W, 37, ink, u->tune.name);
    freq(s, u->tune.rx);
    gfx_text(&font_town, INK, 69, ink, s);
    tone_text(s, &u->tune);
    gfx_textr(&font_small, INK + INK_W, 71, ink, s);
    meter(89, u->meter, T->arm, T->live);
    gfx_text(&font_small, LEFT + 3, 111, T->text, "Signal");
    if (u->meter > 9) put(s, "S9+");
    else { s[0] = 'S'; num(s + 1, u->meter, 1); }
    gfx_textr(&font_small, LEFT + WIDE - 3, 111, T->live, s);
}

/* ---- what is near ---- */

static const char *const points[] = { "N", "NE", "E", "SE", "S", "SW", "W", "NW" };
static const char *point(int way) { return points[(way * 2 + 45) / 90 % 8]; }

static char *miles(char *p, int tenths)                   /* 0.8 mi, 14 mi */
{
    if (tenths < 100) { p = num(p, (uint32_t)tenths / 10, 1); *p++ = '.'; p = num(p, (uint32_t)tenths % 10, 1); }
    else p = num(p, (uint32_t)(tenths + 5) / 10, 1);
    return put(p, " mi");
}

static void compass(int x, int y, int r, int way, uint16_t ring, uint16_t fill, uint16_t ink, uint16_t hot)
{
    uint32_t a = (uint32_t)way * 11930465u;
    gfx_disc(x * 16, y * 16, r * 16, ring);
    gfx_disc(x * 16, y * 16, (r - 2) * 16, fill);
    gfx_textc(&font_small, x, y - 7, ink, point(way));
    gfx_disc(x * 16 + (sin30(a) >> 20) * r / 64, y * 16 - (cos30(a) >> 20) * r / 64, 5 * 16, hot);
}

static void draw_near(const ui_t *u)
{
    char s[24], *p;
    rep_t r;
    if (!near_n) {
        header("Near me", 0);
        gfx_rrect(LEFT, 17, WIDE, 47, 8, T->panel);
        gfx_textc(&font_town, MID, 31, T->text, !atlas_reps ? "No list yet" : !u->placed ? WAITING : near_busy ? "Looking" : "None in 100 mi");
        gfx_textc(&font_small, MID, 74, T->mut, !atlas_reps ? "Load repeaters from the" : !u->placed ? NEED_SKY : "");
        if (!atlas_reps) gfx_textc(&font_small, MID, 90, T->mut, "Places page on the website");
        return;
    }
    int cur = u->cursor < near_n ? u->cursor : 0;
    p = put(num(s, (uint32_t)cur + 1, 1), " of ");
    num(p, near_n, 1);
    header("Near me", s);
    atlas_rep(near[cur].id, &r);
    gfx_rrect(LEFT, 17, WIDE, 73, 8, T->hot);
    gfx_text(gfx_width(&font_name, r.call) <= INK_W ? &font_name : &font_long, INK, 18, T->bg, r.call);      /* the whole line is its own */
    miles(s, near[cur].tenths);
    gfx_text(&font_town, INK, 46, T->bg, s);
    gfx_text(&font_small, INK, 62, T->bg, r.town);
    p = s;
    freq(p, r.rx);
    gfx_text(&font_small, INK, 75, T->bg, s);
    if (r.tone >= 600) {
        p = num(s, r.tone / 10, 1);
        *p++ = '.';
        num(p, r.tone % 10, 1);
        gfx_text(&font_small, INK + 54, 75, T->bg, s);
    }
    compass(LEFT + WIDE - 25, 65, 17, near[cur].bearing, T->bg, T->hot, T->bg, T->text);
    for (int i = 1; i < 3 && i < near_n; i++) {           /* the next two */
        int k = (cur + i) % near_n, y = 92 + (i - 1) * 16;
        atlas_rep(near[k].id, &r);
        gfx_text(&font_small, LEFT + 3, y, T->text, r.call);
        gfx_text(&font_small, LEFT + 50, y, T->mut, r.town);
        p = miles(s, near[k].tenths);
        gfx_textr(&font_small, LEFT + WIDE - 3, y, T->acc, s);
    }
}

/* ---- Storm Watch ---- */

static void when(const ui_t *u, char *p, const alert_t *a)      /* the time it came in, or how long ago */
{
    uint32_t was = (u->now - a->at) / 1000;
    if (u->hour < 24 && was < 86400) {
        uint32_t t = ((uint32_t)u->hour * 3600 + u->minute * 60u + u->second + 86400 - was) % 86400;
        clock2(p, (unsigned)twelve(u, (int)(t / 3600)), t / 60 % 60, 1);
        if (!u->h24) put(p + (p[4] ? 5 : 4), t >= 43200 ? " PM" : " AM");
    } else if (was < 3600) put(num(p, was / 60, 1), " min ago");
    else put(num(p, was / 3600, 1), " h ago");
}

static void until(const ui_t *u, char *p, const alert_t *a)
{
    if (!a->code[0]) { put(p, "Code not read"); return; }
    if (!u->timed || u->hour > 23) { put(num(put(p, "For "), a->lasts, 1), " minutes"); return; }
    uint32_t utc = (u->utc + (u->now - u->utc_at) / 1000) / 60 % 1440, here = u->hour * 60u + u->minute;
    uint32_t t = (a->issued + a->lasts + here + 1440 - utc) % 1440;
    p = put(p, "Until ");
    clock2(p, (unsigned)twelve(u, (int)(t / 60)), t % 60, 1);
    if (!u->h24) put(p + (p[4] ? 5 : 4), t >= 720 ? " PM" : " AM");
}

static void fitted(int xc, int y, int w, uint16_t c, const char *s)       /* as large as will fit, in a line 24 high */
{
    const font_t *f = gfx_width(&font_name, s) <= w ? &font_name : gfx_width(&font_long, s) <= w ? &font_long : gfx_width(&font_town, s) <= w ? &font_town : &font_small;
    gfx_textc(f, xc, y + (f == &font_name ? 0 : f == &font_long ? 4 : 7), c, s);
}

static void draw_storm(const ui_t *u)
{
    char s[44];
    header("Storm Watch", storm_modes[u->storm]);
    gfx_rrect(LEFT, 17, WIDE, 47, 8, u->storm ? T->acc : T->panel);
    uint16_t ink = u->storm ? T->bg : T->text;
    if (!atlas_counties) put(s, "No map yet");
    else if (!county_name(county[0], s, 40)) put(s, county_busy ? "Looking" : u->placed ? "No county here" : WAITING);
    fitted(MID, 19, INK_W, ink, s);
    if (!u->storm) put(s, "Press " GO " to switch on");
    else if (!u->wx_meter) put(s, "No weather station heard");
    else {
        freq(s, 16240000 + u->wx_chan * 2500u);
        char *p = s;
        while (*p) p++;
        p = put(p, "  S");
        num(p, u->wx_meter > 9 ? 9 : u->wx_meter, 1);
    }
    gfx_textc(&font_small, MID, 48, ink, s);
    if (!u->alerts_n) {
        gfx_textc(&font_town, MID, 72, T->text, "Nothing heard yet");
        gfx_textc(&font_small, MID, 91, T->mut, "Tests come once a week");
    } else {
        const alert_t *a = &u->alert[u->cursor < u->alerts_n ? u->cursor : 0];
        char *p = put(s, storm_what(a));
        *p++ = ' ';
        put(p, storm_kind(a));
        gfx_textc(gfx_width(&font_town, s) <= WIDE ? &font_town : &font_small, MID, 69, a->kind >= AL_WATCH ? T->hot2 : T->text, s);
        when(u, s, a);
        gfx_textr(&font_small, LEFT + WIDE - 3, 90, T->text, s);
        if (!a->code[0] || !county_name(a->fips, s, 20)) put(s, a->code[0] ? "" : "Tone only");
        gfx_text(&font_small, LEFT + 3, 90, T->mut, s);
    }
    gfx_textc(&font_small, MID, 111, T->mut, GO ": mode  0: hear  1: try");
}

/* A warning takes the whole screen: the county, the danger as large as it goes, and how long. Red is red in every color scheme. */
#define WARN_RED 0xC800
#define WARN_DARK 0x7800
#define WARN_AMBER 0xFD20
static void draw_alert(const ui_t *u)
{
    char s[44], *cut = 0;
    const alert_t *a = &u->alert[0];
    int night = u->theme == NIGHT, red = a->kind == AL_WARNING, flash = u->storm_say == 1 && u->now / 400 & 1;
    uint16_t fill = red ? WARN_RED : night ? T->hot2 : WARN_AMBER, ink = red && !night ? 0xFFFF : 0, band = red ? WARN_DARK : 0;
    uint16_t on_band = red && !night ? 0xFFFF : fill;
    if (night && red) on_band = 0xF800;
    if (flash) { uint16_t was = fill; fill = night ? 0 : 0xFFFF; ink = night ? T->text : was; band = was; on_band = fill; }
    gfx_clear(fill);
    if (!a->code[0]) put(s, "Listen to the radio");
    else if (!county_name(a->fips, s, 40)) put(s, "Your county");
    gfx_textc(gfx_width(&font_town, s) <= WIDE ? &font_town : &font_small, MID, 2 + HEAD, ink, s);
    loud(s, storm_what(a));
    for (char *q = s; *q; q++) if (*q == ' ') cut = q;
    if (cut) *cut++ = 0;                                  /* two words, two lines */
    for (int i = 0; i < (cut ? 2 : 1); i++) {
        const char *w = i ? cut : s;
        int y = cut ? 20 + i * 29 : 34;
        if (gfx_width(&font_huge, w) <= SEEN_W - 2) gfx_textc(&font_huge, MID, y - 1, ink, w);
        else fitted(MID, y + 2, SEEN_W - 2, ink, w);
    }
    loud(s, storm_kind(a));
    gfx_rect(0, 79, LCD_W, 19, band);
    gfx_textc(&font_long, MID, 80, on_band, *s ? s : "ALERT");
    if (u->trial) put(s, "ONLY A TEST");
    else until(u, s, a);
    gfx_textc(&font_town, MID, 98, ink, s);
    gfx_textc(&font_small, MID, 114, ink, u->storm_say == 1 ? "Any key: stop the siren" : u->storm_say ? "NOAA radio   " NO ": close" : NO ": close");
}

static void listen_to(ui_t *u, int from);
static int step(int v, int n, int key);
#include "sats.inc"
#include "edit.inc"

#ifndef K5PLUS
static void degrees(char *p, int32_t v, char pos, char neg)
{
    uint32_t a = (uint32_t)(v < 0 ? -v : v);
    p = num(p, a / 10000, 1);
    *p++ = '.';
    p = num(p, a % 10000, 4);
    *p++ = ' ';
    *p++ = v < 0 ? neg : pos;
    *p = 0;
}

static void grid(char *p, int32_t lat, int32_t lon)       /* Maidenhead, six characters */
{
    uint32_t a = (uint32_t)(lat + 900000), o = (uint32_t)(lon + 1800000);
    p[0] = (char)('A' + o / 200000);
    p[1] = (char)('A' + a / 100000);
    p[2] = (char)('0' + o % 200000 / 20000);
    p[3] = (char)('0' + a % 100000 / 10000);
    p[4] = (char)('a' + o % 20000 * 24 / 20000);
    p[5] = (char)('a' + a % 10000 * 24 / 10000);
    p[6] = 0;
}
#endif

#ifdef K5PLUS
static void draw_set(const ui_t *u)                       /* 01/01/27  13:05 */
{
    char s[20], *p = s;
    for (int i = 0; i < 10; i++) {
        if (i == 2 || i == 4) *p++ = '/';
        if (i == 8) *p++ = ':';
        *p++ = i < u->typed_n ? (char)('0' + u->typed[i]) : '-';
        if (i == 5) *p++ = 0;
    }
    *p = 0;
    header("Set the time", 0);
    gfx_rrect(LEFT, 17, WIDE, 73, 8, T->panel);
    gfx_textc(&font_name, MID, 21, T->text, s);
    gfx_textc(&font_name, MID, 55, T->hot2, s + 9);
    gfx_textc(&font_small, MID, 94, T->mut, "Month, day, year, then");
    gfx_textc(&font_small, MID, 109, T->mut, "24-hour time. " GO ": set");
}

static uint32_t days_to(uint32_t m, uint32_t d, uint32_t y)
{
    static const uint16_t before[12] = { 0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334 };
    return y * 365 + (y + 3) / 4 + before[m - 1] + (m > 2 && !(y & 3)) + d - 1;
}

static int set_time(ui_t *u)                              /* 0 = that is no date or time */
{
    uint32_t v[5];
    for (int i = 0; i < 5; i++) v[i] = u->typed[i * 2] * 10u + u->typed[i * 2 + 1];
    if (u->typed_n < 10 || v[0] < 1 || v[0] > 12 || v[1] < 1 || v[1] > 31 || v[3] > 23 || v[4] > 59) return 0;
    uint32_t day = days_to(v[0], v[1], v[2]), sec = v[3] * 3600 + v[4] * 60;
    int32_t t = (int32_t)sec - tz_hours(u->tz) * 3600 + 86400;
    if (u->tz < 5 && summer(day, sec)) t -= 3600;
    u->day = (uint16_t)(day + (uint32_t)t / 86400 - 1);
    u->utc = (uint32_t)t % 86400;
    u->utc_at = u->now;
    u->timed = 1;
    keep_time(u);
    return 1;
}
#else
static void draw_gps(const ui_t *u)
{
    char s[20], *p = num(s, u->sats, 1);
    put(p, " sats");
    header("GPS", u->gps_off ? "Off" : s);
    gfx_rrect(LEFT, 17, WIDE, 47, 8, T->panel);
    if (!u->gps_fix) {
        int dead = !u->gps_heard || u->now - u->gps_heard > 6000;
        gfx_textc(&font_town, MID, 31, T->text, u->gps_off ? "GPS is off" : dead ? "Starting" : "Searching");
        gfx_textc(&font_small, MID, 74, T->mut, u->gps_off ? "Press 0 to switch it on" : dead && u->now > 20000 ? "No answer from the GPS" : "Needs a view of the sky");
        if (!u->gps_off) gfx_textc(&font_small, MID, 92, T->mut, "Press 0 to switch it off");
        return;
    }
    gfx_text(&font_small, INK, 20, T->mut, "Grid square");
    grid(s, u->lat, u->lon);
    gfx_text(&font_name, INK, 34, T->text, s);
    if (u->heading >= 0) gfx_disc(125 * 16, 40 * 16 + 8, 17 * 16, T->acc);
    if (u->heading >= 0) gfx_disc(125 * 16, 40 * 16 + 8, 15 * 16, T->bg);
    if (u->heading >= 0) gfx_textc(&font_town, 125, 34, T->hot2, point(u->heading));
    static const char *const lab[] = { "Latitude", "Longitude", "Altitude" };
    for (int i = 0; i < 3; i++) {
        gfx_text(&font_town, LEFT + 3, 66 + i * 20, T->mut, lab[i]);
        if (i == 0) degrees(s, u->lat, 'N', 'S');
        else if (i == 1) degrees(s, u->lon, 'E', 'W');
        else { p = s; if (u->alt_ft < 0) *p++ = '-'; p = num(p, (uint32_t)(u->alt_ft < 0 ? -u->alt_ft : u->alt_ft), 1); put(p, " ft"); }
        gfx_textr(&font_town, LEFT + WIDE - 3, 66 + i * 20, T->text, s);
    }
}

#endif

static void draw_about(const ui_t *u)
{
    header("About", 0);
    gfx_rrect(LEFT, 17, WIDE, 107, 8, T->panel);
    gfx_mask(MID - WORD_W / 2, 27, WORD_W, WORD_H, kraken_word, T->acc);
    gfx_textc(&font_town, MID, 62, T->text, KRAKEN_VERSION);
    gfx_textc(&font_small, MID, 84, T->mut, "By W5ADH, experimental");
    if (u->volts) {
        char s[20], *p = num(put(s, "Battery "), u->volts / 1000, 1);
        *p++ = '.';
        put(num(p, u->volts % 1000 / 10, 2), " V");
        gfx_textc(&font_small, MID, 100, T->mut, s);
    }
}

void ui_draw(const ui_t *u)
{
    colors(u);
    gfx_clear(T->bg);
    switch (u->screen) {
    case SC_START: draw_start(); break;
    case SC_HOME: draw_home(u); break;
    case SC_RX: case SC_TX: case SC_LOCKED: draw_call(u); break;
    case SC_SCOPE: draw_scope(u); break;
#ifdef K5PLUS
    case SC_SET: draw_set(u); break;
#else
    case SC_GPS: draw_gps(u); break;
#endif
    case SC_QUICK: draw_quick(u); break;
    case SC_TUNED: draw_tuned(u); break;
    case SC_NEAR: draw_near(u); break;
    case SC_STORM: draw_storm(u); break;
    case SC_ALERT: draw_alert(u); break;
    case SC_SATS: draw_sats(u); break;
    case SC_SAT: draw_sat(u); break;
    case SC_ABOUT: draw_about(u); break;
    case SC_TYPE: draw_type(u); break;
    case SC_NAME: draw_name(u); break;
    case SC_FM: draw_fm(u); break;
    case SC_MATE: draw_mate(u); break;
    default: draw_list(u); break;
    }
}

/* ---- keys ---- */

void ui_init(ui_t *u)
{
    uint8_t *p = (uint8_t *)u;
    for (unsigned i = 0; i < sizeof *u; i++) p[i] = 0;
    u->screen = SC_START;
    u->battery = 100;
    u->heading = -1;
    u->tz = 19;
    u->squelch = 3;
    u->dim = 3;                                           /* dim after 30 seconds, dark after 2 minutes, lit by calls */
    u->dark = 4;
    u->wake = 1;
    u->scope_hit = u->scope_pick = 255;
    u->quick_zone = 255;
    u->group = 1;
    u->fm_at = 1000;
}

/* ---- missed calls ---- */

static void miss(ui_t *u)                                 /* moves the waiting call into the list */
{
    missed_t m = u->wait;
    int i = 0;
    u->wait.count = 0;
    while (i < u->missed_n && (u->missed[i].zone != m.zone || u->missed[i].chan != m.chan)) i++;
    int known = i < u->missed_n, fresh = 1;
    if (known) {                                          /* overs less than half a minute apart are one conversation */
        fresh = m.first - u->missed[i].last > 30000;
        m.first = u->missed[i].first;
        m.count = (uint8_t)(u->missed[i].count + (fresh && u->missed[i].count < 99));
    } else {
        if (i == MISSED) i--;                             /* full: the oldest goes */
        else u->missed_n++;
    }
    for (; i > 0; i--) u->missed[i] = u->missed[i - 1];
    u->missed[0] = m;
    if (u->screen == SC_MISSED) { if (!known && u->cursor + 1 < u->missed_n) u->cursor++; }
    else if (fresh && u->unseen < 99) u->unseen++;
}

void ui_heard(ui_t *u, int zone, int chan, uint32_t from, uint32_t to)
{
    if (u->wait.count) miss(u);
    if (to - from < 1000 || (u->touched && (int32_t)(u->touched - from) >= 0)) return;   /* a blip, or someone was here */
    u->wait.zone = (uint8_t)zone;
    u->wait.chan = (uint8_t)chan;
    u->wait.count = 1;
    u->wait.first = from;
    u->wait.last = to;
}

/* ---- band scope: which bar is a signal, and whose it is ---- */

#define CLEAR 6                                           /* a signal stands this far above the average, about 9 dB */

static struct { uint8_t turn, at, got; uint32_t off; } look;

static void look_again(ui_t *u)
{
    u->scope_zone = 254;
    look.turn = look.at = look.got = 0;
    look.off = 1251;
}

void ui_scope_row(ui_t *u)                                /* a new line for the waterfall */
{
    int sum = 0;
    for (int i = 0; i < SCOPE_N; i++) sum += u->scope[i];
    u->fall_at = (uint8_t)((u->fall_at + 1) % FALL_N);
    for (int i = 0; i < SCOPE_N; i++) {                   /* the noise sits near 3, so it shows faintly */
        int v = u->scope[i] - sum / SCOPE_N + 3;
        u->fall[u->fall_at][i] = (uint8_t)(v < 0 ? 0 : v > 31 ? 31 : v);
    }
}

void ui_scope_done(ui_t *u)
{
    int best = 0, sum = 0, hit = u->scope_hit;
    for (int i = 0; i < SCOPE_N; i++) { sum += u->scope[i]; if (u->scope[i] > u->scope[best]) best = i; }
    ui_scope_row(u);
    for (int i = 0; i < SCOPE_N; i++) {
        if (u->peak[i]) u->peak[i]--;
        if (u->scope[i] > u->peak[i]) u->peak[i] = u->scope[i];
    }
    if (u->scope_pick < SCOPE_N) {                        /* ten seconds after the last key it follows the strongest again */
        if (u->now - u->touched < 10000) return;
        u->scope_pick = u->scope_hit = 255;
        hit = 255;
    }
    if (hit < SCOPE_N && u->scope[best] < u->scope[hit] + 3) best = hit;      /* don't hop between two that are nearly equal */
    if (u->scope[best] < sum / SCOPE_N + CLEAR) {
        if (hit < SCOPE_N && u->now - u->scope_seen > 2000) u->scope_hit = 255;
        return;
    }
    u->scope_seen = u->now;
    if (best == hit) return;
    u->scope_hit = (uint8_t)best;
    look_again(u);
}

static void scope_look(ui_t *u)                           /* a few names at a time: this zone first, then the others */
{
    uint32_t f = u->scope_mid + (uint32_t)pointed(u) * 2500 - SCOPE_HALF;
    int here = u->zone[u->active], z = !look.turn ? here : look.turn - 1;
    for (int k = 0; k < 6; k++, look.at++) {
        chan_t c;
        if ((look.turn && z == here) || look.at >= store_count(z)) {
            if (look.got) { u->scope_zone = (uint8_t)z; return; }
            look.at = 0;
            if (++look.turn > store_zones()) u->scope_zone = 255;
            return;
        }
        store_get(z, look.at, &c);
        uint32_t d = c.rx > f ? c.rx - f : f - c.rx;
        if (d < look.off) { look.off = d; look.got = 1; u->scope_chan = look.at; }
    }
}

void ui_tuned(ui_t *u, uint32_t f)
{
    u->tune.rx = f;
    u->tune_find = 0;
    u->changed++;
    freq(u->tune.name, f);
}

static void listen_to(ui_t *u, int from)                  /* u->tune, in place of the active side */
{
    u->scanning = u->monitor = u->live = 0;
    u->meter = 0;
    u->tune.rx_tone = 0;                                  /* hear whoever is there */
    u->tuned = 1;
    u->tune_from = (uint8_t)from;
    u->changed++;
    u->screen = from == SC_SAT ? SC_SAT : SC_TUNED;
}

/* Green on the scope: listen to the bar in orange, or to your own channel when there is none. A saved channel
 * brings its talk frequency along. Anything else can only be listened to. */
static void tune_in(ui_t *u)
{
    int i = pointed(u), a = u->active;
    if (i >= SCOPE_N) store_get(u->zone[a], u->chan[a], &u->tune);
    else if (u->scope_zone < 254) store_get(u->scope_zone, u->scope_chan, &u->tune);
    else {
        char *p = (char *)&u->tune;
        for (unsigned k = 0; k < sizeof u->tune; k++) p[k] = 0;
        ui_tuned(u, u->scope_mid + (uint32_t)i * 2500 - SCOPE_HALF);
        u->tune_find = 1;
    }
    listen_to(u, SC_SCOPE);
}

/* Keeps the county and the closest repeaters right as you move: looked up again every third of a mile. */
static void places(ui_t *u)
{
    static int32_t lat, lon;
    static uint8_t done;
    if (u->gps_fix) u->placed = 1;
    if (!u->placed || u->pc || !(atlas_counties | atlas_reps)) return;
    if (near_busy) near_work();
    else if (county_busy) county_work();
    else if (!done || apart(lat, lon, u->lat, u->lon, 0) > 3) {
        done = 1;
        lat = u->lat;
        lon = u->lon;
        near_find(lat, lon);
        county_find(lat, lon);
    }
}

void ui_trial(ui_t *u)                                    /* what a tornado warning would do, without one; it isn't kept */
{
    alert_t a;
    char *p = (char *)&a;
    for (unsigned i = 0; i < sizeof a; i++) p[i] = 0;
    put(a.code, "TOR");
    a.kind = AL_WARNING;
    a.fips = county[0];
    a.lasts = 45;
    u->kept = u->alert[0];
    u->alert[0] = a;
    u->trial = 1;
    if (u->tuned) { u->tuned = u->live = 0; u->changed++; }
    u->scanning = 0;
    u->screen = SC_ALERT;
}

#ifdef K5PLUS
void ui_first_place(ui_t *u)                              /* the one chosen last time if it is still there, else the first */
{
    for (int i = atlas_places; i--;) {
        char t[13];
        int32_t la, lo;
        atlas_place(i, t, &la, &lo);
        if (u->placed && la == u->lat && lo == u->lon) break;
        if (i) continue;
        u->lat = la;
        u->lon = lo;
        u->placed = 1;
    }
}
#endif

int ui_alert(ui_t *u, const alert_t *a)
{
    if (u->trial) { u->trial = 0; u->alert[0] = u->kept; }
    const alert_t *w = &u->alert[0];
    int again = u->alerts_n && a->at - w->at < 900000 && a->code[0] == w->code[0] && a->code[1] == w->code[1] && a->code[2] == w->code[2] && a->issued == w->issued;
    if (!a->code[0] && u->alerts_n && a->at - w->at < 120000) return 0;     /* the tone that goes with the code just read */
    if (!again) {
        for (int i = ALERTS - 1; i > 0; i--) u->alert[i] = u->alert[i - 1];
        if (u->alerts_n < ALERTS) u->alerts_n++;
    }
    u->alert[0] = *a;
    if (again || a->kind < AL_WATCH || (u->storm == 1 && !a->mine)) return 0;
    u->theme = u->saved_theme;
    if (u->tuned) { u->tuned = u->live = 0; u->changed++; }
    u->scanning = u->fm = u->ed_on = 0;
    u->screen = SC_ALERT;
    return 1;
}

static void tune_near(ui_t *u)
{
    rep_t r;
    char *p = (char *)&u->tune;
    if (u->cursor >= near_n) return;
    for (unsigned k = 0; k < sizeof u->tune; k++) p[k] = 0;
    atlas_rep(near[u->cursor].id, &r);
    u->tune.rx = r.rx;
    u->tune.tx = r.tx;
    u->tune.tone = r.tone;
    u->tune_find = 0;
    p = put(u->tune.name, r.call);
    if (r.town[0]) *p++ = '/';
    for (int i = 0; r.town[i] && p < u->tune.name + NAME_LEN; i++) *p++ = r.town[i] >= 'a' && r.town[i] <= 'z' ? (char)(r.town[i] - 32) : r.town[i];
    *p = 0;
    listen_to(u, SC_NEAR);
}

static void tune_noaa(ui_t *u)
{
    char *p = (char *)&u->tune;
    for (unsigned k = 0; k < sizeof u->tune; k++) p[k] = 0;
    put(u->tune.name, "NOAA");
    u->tune.rx = 16240000 + (u->wx_meter ? u->wx_chan : 0) * 2500u;
    u->tune.flags = CH_LISTEN;
    u->tune_find = 0;
    listen_to(u, SC_STORM);
}

void ui_tick(ui_t *u, uint32_t now)
{
    u->now = now;
    if (u->screen == SC_SCOPE && pointed(u) < SCOPE_N && u->scope_zone == 254) scope_look(u);
    if (u->wait.count && now - u->wait.last >= 10000) miss(u);
    if (u->gps_fix && now - u->fixed_at > 10000) u->gps_fix = 0;
    places(u);
    sat_work(u);
    mail_work(u);
    if (u->tuned && u->tune_from == SC_TYPE) vfo = u->tune;
    if (u->screen == SC_START || u->screen == SC_TX || u->screen == SC_LOCKED || u->storm_say || u->pc || (u->live && u->wake)) u->lit = now;
    static uint32_t sec;
    if (now / 1000 != sec || u->hour > 23) { sec = now / 1000; keep_time(u); }
}

static int step(int v, int n, int key)
{
    if (n < 1) return 0;
    return key == KEY_DOWN ? (v + 1) % n : (v + n - 1) % n;
}

static void quick(ui_t *u, int i)                         /* does what sucker i stands for */
{
    int a = u->active, z = u->zone[a], n = u->chan[a];
    chan_t c;
    store_get(z, n, &c);
    u->cursor = (uint8_t)i;
    if ((i == 2 || i == 3) && (u->quick_zone != z || u->quick_chan != n)) {
        u->quick_zone = (uint8_t)z;                       /* another channel: the last one goes back to normal */
        u->quick_chan = (uint8_t)n;
        u->reverse = u->power = 0;
    }
    if (i == 0) u->torch ^= 1;
    if (i == 1) { u->monitor ^= 1; u->scanning = 0; }
    if (i == 2 && has_input(&c)) { u->reverse ^= 1; u->changed++; }
    if (i == 3 && ui_can_transmit(&c)) {
        int now = u->power ? u->power : c.flags & CH_LOW ? 3 : c.flags & CH_MID ? 2 : 1;
        u->power = (uint8_t)(now % 3 + 1);
    }
    if (i == 4) { u->squelch = (uint8_t)(u->squelch % 9 + 1); u->changed++; }
    if (i == 5 && !(c.flags & CH_SKIP)) {
        int k = skip_at(u, z, n);
        if (k < u->skip_n) u->skip[k] = u->skip[--u->skip_n];
        else {
            if (k == 16) { for (k = 0; k < 15; k++) u->skip[k] = u->skip[k + 1]; u->skip_n--; }
            u->skip[k].zone = (uint8_t)z;
            u->skip[k].chan = (uint8_t)n;
            u->skip_n++;
        }
    }
}

int ui_light(const ui_t *u)
{
    uint32_t t = (u->now - u->lit) / 1000;
    if ((int32_t)(u->now - u->lit) < 0) return 2;
    if (dark_s[u->dark] && t >= dark_s[u->dark] && u->screen != SC_SCOPE && u->screen != SC_SAT) return 0;      /* the waterfall and the globe only dim */
    return dim_s[u->dim] && t >= dim_s[u->dim] ? 1 : 2;
}

void ui_key(ui_t *u, int key)
{
#ifdef K5PLUS
    if (key == KEY_SIDE || key == KEY_ZONES || key == KEY_SCOPE || key == KEY_VFO) {      /* A/B, V/M and BAND work from the home screen, also during a call */
        int vfo = key == KEY_VFO && u->screen == SC_TUNED && u->tune_from == SC_TYPE;
        if (u->screen != SC_HOME && u->screen != SC_RX && !vfo) return;
        if (!ui_light(u)) key = KEY_DOWN;                                 /* only lights the screen */
        else {
            u->touched = u->now | 1;
            u->lit = u->now;
            if (key == KEY_VFO && !vfo) { vfo_start(u); return; }
            if (key == KEY_SIDE || vfo) key = KEY_BACK;
            else {
                u->menu = key == KEY_ZONES ? M_ZONES : M_SCOPE;
                u->screen = SC_MENU;
                key = KEY_OK;
            }
        }
    }
#endif
    if (key >= KEY_VFO || (key >= KEY_DIGIT && !ui_digits(u))) return;
    if (key >= KEY_1 && key < KEY_SIDE && u->screen != SC_QUICK && u->screen != SC_START && !(key == KEY_1 && u->screen == SC_STORM)) {
        if (key == KEY_2) key = KEY_UP;
        else if (key == KEY_5) key = KEY_OK;
        else return;
    }
    int a = u->active, move = key == KEY_UP || key == KEY_DOWN;
    chan_t c;
    if (key != KEY_PTT_OFF) {
        int dark = !ui_light(u);
        u->touched = u->now | 1;
        u->lit = u->now;
        u->wait.count = 0;
        if (dark && key != KEY_PTT_ON) return;            /* in the dark, the first press only lights the screen */
    }
    if (key == KEY_PTT_ON) {
        if (u->screen == SC_TX || u->screen == SC_LOCKED) return;
        u->ed_on = 0;
        ui_channel(u, a, &c);
        u->theme = u->saved_theme;
        u->scanning = 0;
        u->seconds = 0;
        u->meter = c.flags & CH_LOW ? 4 : c.flags & CH_MID ? 7 : 10;
        u->refused = REF_LOCK;
        u->screen = !u->no_transmit && (!u->no_channels || u->tuned) && !u->pc && ui_can_transmit(&c) ? SC_TX : SC_LOCKED;
        return;
    }
    if (key == KEY_PTT_OFF) {
        if (u->screen == SC_TX || u->screen == SC_LOCKED) {
            if (u->screen == SC_TX && u->tuned && u->tune_from == SC_SAT && sv.armed) { sv.armed = 0; u->tune.tone = sv.s.tone; }
            u->screen = !u->tuned ? u->fm ? SC_FM : SC_HOME : u->tune_from == SC_SAT ? SC_SAT : SC_TUNED;
        }
        return;
    }
    if (u->screen == SC_TYPE || u->screen == SC_NAME || u->screen == SC_EDIT || u->screen == SC_SAVE) {       /* the side keys and star wait until this is done */
        if (key == KEY_SCAN || key == KEY_WATCH || key == KEY_QUICK || key == KEY_AB) return;
    }
    if (u->fm && (key == KEY_SCAN || key == KEY_WATCH || key == KEY_QUICK)) u->fm = u->fm_seek = 0;
    if ((u->screen == SC_TUNED || u->screen == SC_SAT) && u->tuned && (key == KEY_BACK || key == KEY_SCAN || key == KEY_WATCH || key == KEY_QUICK)) { u->tuned = u->live = 0; u->changed++; }
    if ((key == KEY_SCAN || key == KEY_WATCH) && u->screen != SC_TX && u->screen != SC_LOCKED && u->screen != SC_START) {
        if (key == KEY_SCAN) { u->scanning ^= 1; u->monitor = 0; }   /* the side keys work from any screen */
        else { u->single ^= 1; u->flipped = u->now | 1; }
        u->theme = u->saved_theme;
        if (u->screen != SC_RX) u->screen = SC_HOME;
        return;
    }
    if (key == KEY_QUICK && u->screen != SC_TX && u->screen != SC_LOCKED && u->screen != SC_START) {
        u->theme = u->saved_theme;
        u->screen = u->screen == SC_QUICK || u->no_channels || u->pc ? SC_HOME : SC_QUICK;
        u->cursor = 0;
        return;
    }
    switch (u->screen) {
    case SC_QUICK:
        if (key >= KEY_1) quick(u, key - KEY_1);
        else if (move) u->cursor = (uint8_t)step(u->cursor, 6, key);
        else if (key == KEY_OK) quick(u, u->cursor);
        else if (key == KEY_BACK) u->screen = SC_HOME;
        return;
    case SC_SCOPE:
        if (key == KEY_OK) tune_in(u);
        else if (key == KEY_BACK) u->screen = SC_MENU;
        else if (move) {                                  /* up is higher */
            int at = (pointed(u) < SCOPE_N ? pointed(u) : SCOPE_N / 2) + (key == KEY_UP ? 1 : -1);
            u->scope_pick = (uint8_t)(at < 0 ? 0 : at >= SCOPE_N ? SCOPE_N - 1 : at);
            look_again(u);
        }
        return;
    case SC_TUNED:
        if (key == KEY_BACK) u->screen = u->tune_from == SC_TYPE ? SC_HOME : u->tune_from;
        else if (key == KEY_OK && !u->tune_find && u->tune_from != SC_STORM) edit_start(u);
        else if (u->tune_from == SC_TYPE) vfo_key(u, key);
        return;
    case SC_TYPE: type_key(u, key); return;
    case SC_EDIT: edit_key(u, key); return;
    case SC_NAME: name_key(u, key); return;
    case SC_FM: fm_key(u, key); return;
    case SC_GROUP: group_key(u, key); return;
    case SC_MATE: if (key == KEY_BACK || key == KEY_OK) u->screen = SC_GROUP; return;
    case SC_SAVE:
        if (move) u->cursor = (uint8_t)step(u->cursor, store_zones(), key);
        else if (key == KEY_OK) save_in(u, u->cursor);
        else if (key == KEY_BACK) { u->screen = SC_EDIT; u->cursor = E_SAVE; }
        return;
    case SC_NEAR:
        if (move && near_n) u->cursor = (uint8_t)step(u->cursor, near_n, key);
        else if (key == KEY_OK) tune_near(u);
        else if (key == KEY_BACK) u->screen = SC_MENU;
        return;
    case SC_SATS:
        if (move && pass_n) u->cursor = (uint8_t)step(u->cursor, pass_n, key);
        else if (key == KEY_OK && pass_n && atlas_sats) sat_open(u, pass_order[u->cursor < pass_n ? u->cursor : 0]);
        else if (key == KEY_BACK) u->screen = SC_MENU;
        return;
    case SC_SAT:                                          /* green tunes; the arrows switch globe and sky; 0 sets the waking tone for the next talk */
        if (key == KEY_OK) { if (sv.t) sat_tune(u); }
        else if (move) sv.sky ^= 1;
        else if (key == KEY_AB && u->tuned && sv.s.arm) { sv.armed ^= 1; u->tune.tone = sv.armed ? sv.s.arm : sv.s.tone; }
        else if (key == KEY_BACK) { u->screen = SC_SATS; u->cursor = 0; }
        return;
    case SC_STORM:                                        /* green changes what it warns about; 0 plays the station */
        if (key == KEY_OK) u->storm = (uint8_t)((u->storm + 1) % 3);
        else if (move && u->alerts_n) u->cursor = (uint8_t)step(u->cursor, u->alerts_n, key);
        else if (key == KEY_AB) tune_noaa(u);
        else if (key == KEY_1) ui_trial(u);
        else if (key == KEY_BACK) u->screen = SC_MENU;
        return;
    case SC_ALERT:                                        /* the first key ends the siren, and the announcer comes on */
        if (u->storm_say == 1) u->storm_say = 2;
        else if (key == KEY_BACK || key == KEY_OK) {
            u->storm_say = 0;
            u->screen = SC_HOME;
            if (u->trial) { u->trial = 0; u->alert[0] = u->kept; u->screen = SC_STORM; }
        }
        return;
    case SC_TX: case SC_LOCKED:                           /* only releasing PTT ends these */
        return;
    case SC_START:
        u->screen = SC_HOME;
        return;
    case SC_HOME: case SC_RX:
        if (key >= KEY_DIGIT) { if (key > KEY_DIGIT) { type_start(u, FOR_LISTENING); type_key(u, key); } }
        else if (key == KEY_OK) { u->screen = SC_MENU; u->menu = 0; }
        else if (key == KEY_BACK && u->scanning) u->scanning = 0;
        else if (key == KEY_BACK) { if (!u->single) u->active ^= 1; }      /* as in Baofeng's firmware */
        else if (move) u->chan[a] = (uint8_t)step(u->chan[a], store_count(u->zone[a]), key == KEY_UP ? KEY_DOWN : KEY_UP);
        return;
    case SC_MENU:
        if (move) u->menu = (uint8_t)step(u->menu, MENU_N, key);
        else if (key == KEY_BACK) u->screen = SC_HOME;
        else if (key == KEY_OK) switch (u->menu) {
            case M_CHANNELS: u->screen = SC_CHANNELS; u->cursor = u->chan[a]; break;
            case M_ZONES: u->screen = SC_ZONES; u->cursor = u->zone[a]; break;
            case M_NEAR: u->screen = SC_NEAR; u->cursor = 0; break;
            case M_STORM: u->screen = SC_STORM; u->cursor = 0; break;
            case M_SATS: u->screen = SC_SATS; u->cursor = 0; break;
            case M_SCAN: u->scanning ^= 1; u->monitor = 0; u->screen = SC_HOME; break;
            case M_SCOPE:
                store_get(u->zone[a], u->chan[a], &c);
                u->scope_mid = c.rx;                      /* in the middle */
                u->scope_hit = u->scope_pick = 255;
                for (int i = 0; i < SCOPE_N; i++) { u->scope[i] = u->peak[i] = 0; for (int k = 0; k < FALL_N; k++) u->fall[k][i] = 0; }
                u->screen = SC_SCOPE;
                break;
            case M_FM: fm_start(u); break;
            case M_GROUP: u->screen = SC_GROUP; u->cursor = 0; break;
            case M_EDIT: edit_start(u); break;
            case M_MISSED: u->screen = SC_MISSED; u->cursor = u->unseen = 0; break;
            case M_GPS:
                u->screen = SC_GPS;
#ifdef K5PLUS
                { char n[13]; u->cursor = (uint8_t)(place_at_now(u, n) & 7); }         /* none: the first */
#endif
                break;
            case M_CLOCK: u->screen = SC_CLOCK; u->cursor = (uint8_t)(CK && !u->timed ? 0 : u->tz + 1 + CK); break;
            case M_SCREEN: u->screen = SC_SCREEN; u->cursor = 0; break;
            case M_COLORS: u->screen = SC_COLORS; u->cursor = u->saved_theme; break;
            default: u->screen = SC_ABOUT; break;
        }
        return;
    case SC_CHANNELS:                                     /* 0 flips the listen-only lock */
        if (move) u->cursor = (uint8_t)step(u->cursor, store_count(u->zone[a]), key);
        else if (key == KEY_OK) { u->chan[a] = u->cursor; u->screen = SC_HOME; }
        else if (key == KEY_AB) {
            store_get(u->zone[a], u->cursor, &c);
            store_set_lock(u->zone[a], u->cursor, !(c.flags & CH_LISTEN));
        } else if (key == KEY_BACK) u->screen = SC_MENU;
        return;
    case SC_ZONES:                                        /* 0 locks or unlocks the whole zone */
        if (key == KEY_AB) {
            int lock = !zone_locked(u->cursor);
            for (int i = 0; i < store_count(u->cursor); i++) store_set_lock(u->cursor, i, lock);
        } else if (move) u->cursor = (uint8_t)step(u->cursor, store_zones(), key);
        else if (key == KEY_OK) {
            if (!store_count(u->cursor)) return;          /* nothing in it */
            u->zone[a] = u->cursor;
            u->chan[a] = 0;
            u->screen = SC_HOME;
        }
        else if (key == KEY_BACK) u->screen = SC_MENU;
        return;
#ifdef K5PLUS
    case SC_SET:
        if (key >= KEY_DIGIT && u->typed_n < 10) u->typed[u->typed_n++] = (uint8_t)(key - KEY_DIGIT);
        else if (key == KEY_BACK && u->typed_n) u->typed_n--;
        else if (key == KEY_BACK) { u->screen = SC_CLOCK; u->cursor = 0; }
        else if (key == KEY_OK) { if (set_time(u)) u->screen = SC_HOME; else u->typed_n = 0; }
        return;
    case SC_GPS:
        if (move) u->cursor = (uint8_t)step(u->cursor, atlas_places, key);
        else if (key == KEY_OK && atlas_places) {
            char s[13];
            atlas_place(u->cursor, s, &u->lat, &u->lon);
            u->placed = 1;
            u->screen = SC_MENU;
        } else if (key == KEY_BACK || key == KEY_OK) u->screen = SC_MENU;
        return;
#else
    case SC_GPS:
        if (key == KEY_AB) { u->gps_off ^= 1; u->gps_fix = u->sats = 0; u->gps_heard = 0; }
        else if (key == KEY_BACK || key == KEY_OK) u->screen = SC_MENU;
        return;
#endif
    case SC_CLOCK:
        if (move) u->cursor = (uint8_t)step(u->cursor, ZONES_TIME + 1 + CK, key);
        else if (key == KEY_BACK) u->screen = SC_MENU;
#ifdef K5PLUS
        else if (key == KEY_OK && !u->cursor) { u->typed_n = 0; u->screen = SC_SET; }
#endif
        else if (key == KEY_OK && u->cursor == CK) u->h24 ^= 1;
        else if (key == KEY_OK) { u->tz = (uint8_t)(u->cursor - 1 - CK); keep_time(u); u->screen = SC_MENU; }
        return;
    case SC_SCREEN:                                       /* green moves to the next time in the list */
        if (move) u->cursor = (uint8_t)step(u->cursor, 3, key);
        else if (key == KEY_BACK) u->screen = SC_MENU;
        else if (key == KEY_OK && !u->cursor) u->dim = (uint8_t)((u->dim + 1) % DIM_N);
        else if (key == KEY_OK && u->cursor == 1) u->dark = (uint8_t)((u->dark + 1) % DARK_N);
        else if (key == KEY_OK) u->wake ^= 1;
        return;
    case SC_MISSED:                                       /* choosing one goes to its channel; 0 empties the list */
        if (move) u->cursor = (uint8_t)step(u->cursor, u->missed_n, key);
        else if (key == KEY_BACK) u->screen = SC_MENU;
        else if (key == KEY_AB) u->missed_n = u->cursor = 0;
        else if (key == KEY_OK && u->missed_n) {
            u->zone[a] = u->missed[u->cursor].zone;
            u->chan[a] = u->missed[u->cursor].chan;
            u->screen = SC_HOME;
        }
        return;
    case SC_COLORS:                                       /* shows each scheme as you move */
        if (move) u->theme = u->cursor = (uint8_t)step(u->cursor, THEMES, key);
        else if (key == KEY_OK) { u->saved_theme = u->theme; u->screen = SC_MENU; }
        else if (key == KEY_BACK) { u->theme = u->saved_theme; u->screen = SC_MENU; }
        return;
    default:
        if (key == KEY_BACK || key == KEY_OK) u->screen = SC_MENU;
        return;
    }
}

#include "board.h"
#include "gfx.h"
#include "atlas.h"
#include "gps.h"
#include "fm.h"
#include "guard.h"
#include "link.h"
#include "radio.h"
#include "rf.h"
#include "store.h"
#include "ui.h"

#define UNKNOWN 255                      /* readings Kraken cannot take yet; the screen leaves them out */

static ui_t ui;

static void show(void)
{
    static uint8_t strip;
    int y = strip * STRIP_H;
    gfx_strip(y - DOWN);
    ui_draw(&ui);
    lcd_window(0, y, LCD_W, STRIP_H);
    lcd_pixels(gfx_buf, LCD_W * STRIP_H);
    strip = (strip + 1) % (LCD_H / STRIP_H);
}

/* Raw codes to what they do, settled by pressing each one in the original 1.03 firmware. */
static int meaning(int raw)
{
    if (ui_digits(&ui) && raw >= 6 && raw <= 16 && raw != 9) {           /* the digits themselves */
        static const uint8_t d[11] = { 1, 2, 3, 0, 4, 5, 6, 0, 7, 8, 9 };
        return KEY_DIGIT + d[raw - 6];
    }
    switch (raw) {
    case 2: return KEY_OK;                                /* green */
    case 3: return KEY_UP;
    case 4: case 15: return KEY_DOWN;                     /* down, 8 */
    case 5: return KEY_BACK;                              /* blue */
    case 6: case 7: case 8: return KEY_1 + raw - 6;       /* 1, 2, 3 */
    case 10: case 11: case 12: return KEY_4 + raw - 10;   /* 4, 5, 6 */
    case 9: return KEY_QUICK;                             /* star */
    case 13: return KEY_AB;                               /* 0: the listen-only lock, GPS on or off, empty the list */
    case 1: return KEY_SCAN;                              /* SK1, the flashlight key in the original */
    case 0: return KEY_WATCH;                             /* SK2 */
#ifdef K5PLUS
    case 18: return KEY_SIDE;
    case 19: return KEY_ZONES;
    case 20: return KEY_SCOPE;
#endif
    default: return -1;
    }
}

#define VM 19
static void keys(uint32_t now)
{
    static int8_t last = -1, sure = -1;
    static uint32_t since, again;
#ifdef K5PLUS
    static uint8_t held;                                  /* V/M: pressed, the VFO and back; held, the zones */
#endif
    static uint8_t ptt = 0xFE, free;                      /* PTT must be seen let go once before it counts */
    int k = board_key();
    if (k != last) { last = (int8_t)k; since = now; }
    else if (now - since >= 25 && k != sure) {
        sure = (int8_t)k;
        again = now + 500;
        int m = k < 0 ? -1 : meaning(k);
#ifdef K5PLUS
        if (held && k != VM) { held = 0; ui_key(&ui, KEY_VFO); }
        if (k == VM) { held = 1; m = -1; }
#endif
        if (m >= 0) ui_key(&ui, m);
#ifdef K5PLUS
    } else if (sure == VM) {
        if (held && (int32_t)(now - again) >= 0) { held = 0; ui_key(&ui, KEY_ZONES); }
#endif
    } else if (sure >= 0 && (int32_t)(now - again) >= 0) {
        int m = meaning(sure);
        again = now + 120;
        if (ui.screen == SC_FM && m > KEY_DIGIT) { ui.fm_hold = 1; ui_key(&ui, m); ui.fm_hold = 0; again = now + 60000; }      /* held: a saved station */
        if (ui_light(&ui) && (m == KEY_UP || m == KEY_DOWN || (m == KEY_2 && ui.screen != SC_QUICK))) ui_key(&ui, m);
    }
#ifdef UV22
    for (int n = board_turned(); n; n += n > 0 ? -1 : 1) {       /* the channel knob: clockwise is the next channel, and the next row of a list */
        int value = ui.screen == SC_HOME || ui.screen == SC_RX || ui.screen == SC_TUNED || ui.screen == SC_FM || ui.screen == SC_SCOPE || (ui.screen == SC_EDIT && ui.ed_on);
        ui_key(&ui, (n > 0) == value ? KEY_UP : KEY_DOWN);
    }
#endif
    if (board_cable_busy()) { ui_key(&ui, KEY_PTT_OFF); ptt = 0; return; }       /* data, not a finger */
    ptt = (uint8_t)(ptt << 1 | board_ptt());
    if (!ptt) free = 1;
    if (free && (ptt & 15) == 15 && ui.screen != SC_LOCKED) ui_key(&ui, KEY_PTT_ON);
    if (!(ptt & 7)) ui_key(&ui, KEY_PTT_OFF);
}

static void power_switch(uint32_t now)
{
    static uint32_t off;
    if (!board_switched_off()) { off = 0; return; }
    if (!off) off = now | 1;
    else if (now - off > 60) {
        radio_stop();
        store_keep(&ui);
        board_torch(0);
        board_power_cut();
        for (;;) board_service();
    }
}

static char *add(char *p, const char *s) { while (*s) *p++ = *s++; *p = 0; return p; }
static char *add_n(char *p, uint32_t v, uint32_t base)
{
    char t[11];
    int n = 0;
    do { t[n++] = "0123456789ABCDEF"[v % base]; v /= base; } while (v);
    while (n) *p++ = t[--n];
    *p = 0;
    return p;
}

static int board, found;

#ifdef K5PLUS
void link_clock(uint32_t day, uint32_t sec, uint8_t tz)
{
    if (tz < ZONES_TIME) ui.tz = tz;
    if (sec >= 86400) return;
    ui.day = (uint16_t)day;
    ui.utc = sec;
    ui.utc_at = clock_ms();
    ui.timed = 1;
}

/* The lettering is in the memory chip. Until the website has put it there, and after an update that changed it, there is nothing to
 * write with, so the screen shows a note that is a picture. */
#include "note.inc"
__attribute__((section(".art_head"), used)) const uint32_t art_head[4] = { 0x54524B4B, ART_ID, 0, 0 };
extern const uint32_t art_head[4];
static int art_there(void)
{
    uint32_t h[2];
    nor_read(0x1F0000, h, 8);
    return h[0] == 0x54524B4B && h[1] == ART_ID;
}
static void art_note(void)                                /* in Abyss: the color schemes are in that chip too */
{
    for (int y = 0; y < LCD_H; y += STRIP_H) {
        gfx_strip(y);
        gfx_clear(0x0083);
        for (int r = 0; r < NOTE_H; r++) for (int x = 0; x < NOTE_W; x++)
            if (note[r * ((NOTE_W + 7) / 8) + x / 8] >> (x & 7) & 1) gfx_px((LCD_W - NOTE_W) / 2 + x, (LCD_H - NOTE_H) / 2 + r, 16, 0x56F8);
        lcd_window(0, y, LCD_W, STRIP_H);
        lcd_pixels(gfx_buf, LCD_W * STRIP_H);
    }
}
#else
static uint32_t gps_bytes, gps_good;

/* Two messages a second are all Kraken needs, so anything else is a sign that the receiver has just started. */
static void gps(uint32_t now)
{
    static const char only[] = "$PCAS03,1,0,0,0,1,0,0,0*02\r\n";
    static uint8_t off = 1;
    static uint32_t asked;
    if (ui.gps_off != off) { off = ui.gps_off; board_gps(!off); }
    for (int c; (c = board_gps_byte()) >= 0;) {
        int k = gps_byte(&ui, (uint8_t)c);
        gps_bytes++;
        if (k) gps_good++;
        if (k == 1 && now - asked > 5000) { asked = now; board_gps_say(only); }
    }
}

#endif

/* A lithium battery's charge from its voltage: two cells, lightly loaded. */
static int percent(int mv)
{
    static const uint16_t at[][2] = { { 6300, 0 }, { 6900, 5 }, { 7360, 10 }, { 7480, 20 }, { 7540, 30 }, { 7580, 40 }, { 7640, 50 }, { 7740, 60 },
        { 7840, 70 }, { 7960, 80 }, { 8120, 90 }, { 8350, 100 } };
    if (mv <= at[0][0]) return 0;
    for (unsigned i = 1; i < sizeof at / sizeof *at; i++)
        if (mv < at[i][0]) return at[i - 1][1] + (mv - at[i - 1][0]) * (at[i][1] - at[i - 1][1]) / (at[i][0] - at[i - 1][0]);
    return 100;
}

static void battery(uint32_t now)
{
    static int32_t sum;                                   /* the average, times 16 */
    static uint32_t last, shown;
    if (ui.screen == SC_TX) { last = now + 2000; return; }                       /* it sags while transmitting, and needs a moment after */
    if ((int32_t)(now - last) < 100) return;
    int mv = board_battery();
    if (!mv) return;
    last = now;
    if (!sum) sum = mv * 16;
    else sum += (mv * 16 - sum) / 16;
    ui.volts = (uint16_t)(sum / 16);
    int p = percent(ui.volts), d = p > ui.battery ? p - ui.battery : ui.battery - p;
    if (ui.battery > 100 || (d > 1 && now - shown > 3000) || (d && now - shown > 30000)) { ui.battery = (uint8_t)p; shown = now; }
}

/* One line of facts for the PC, so a dark screen is not a dead end. */
const char *link_facts(void)
{
    static char s[256];
    static const uint8_t regs[] = { 0x00, 0x30, 0x38, 0x39, 0x67, 0x0C };
    char *p = add(s, "KRAKEN 0.14.1 board M");
    p = add_n(p, board == BOARD_M4 ? 4 : 0, 10);
    p = add(p, " mhz ");
    p = add_n(p, board_mhz(), 10);
    p = add(p, " channels ");
    p = add_n(p, (uint32_t)found, 10);
    p = add(p, " screen ");
    p = add_n(p, ui.screen, 10);
    p = add(p, " chip");
    for (unsigned i = 0; i < sizeof regs; i++) { *p++ = ' '; p = add_n(p, rf_read(regs[i]), 16); }
    p = add(p, " key ");
    p = add_n(p, (uint32_t)(board_key() + 1), 10);
#ifdef K5PLUS
#ifdef UV22
    p = add(p, " uv22 art ");
#else
    p = add(p, " k5plus art ");
#endif
    p = add_n(p, (uint32_t)art_there(), 10);
    p = add(p, " places ");
    p = add_n(p, atlas_places, 10);
    p = add(p, " time ");
    p = add_n(p, ui.timed, 10);
#else
    p = add(p, " gps ");
    p = add_n(p, gps_bytes, 10);
    *p++ = ' ';
    p = add_n(p, gps_good, 10);
    *p++ = ' ';
    p = add_n(p, ui.gps_fix, 10);
#endif
    p = add(p, " mv ");
    p = add_n(p, ui.volts, 10);
    p = add(p, " atlas ");
    p = add_n(p, atlas_reps, 10);
    *p++ = ' ';
    p = add_n(p, atlas_day, 10);
    p = add(p, " sats ");
    p = add_n(p, atlas_sats, 10);
#ifndef K5PLUS
    p = add(p, " fm ");
    p = add_n(p, fm_facts[0], 16);
    *p++ = ' ';
    p = add_n(p, fm_facts[1], 16);
    *p++ = ' ';
    p = add_n(p, fm_deaf, 10);
#endif
    p = add(p, " wx ");
    p = add_n(p, ui.wx_meter ? ui.wx_chan + 1u : 0, 10);
    for (int i = 0; i < 6; i++) { *p++ = ' '; p = add_n(p, guard_facts[i], 10); }
    add(p, "\r\n");
    return s;
}

void kraken_main(void)
{
    board = board_detect();
    if (board == BOARD_UNKNOWN) for (;;) { }              /* not one of ours: drive nothing */
    board_init(board);
    lcd_init();
    ui_init(&ui);
#ifdef K5PLUS
    if (!art_there()) {
        art_note();
        lcd_on();
        board_backlight(LIGHT_ON);
        for (;;) {
            uint32_t now = clock_ms();
            board_service();
            power_switch(now);
            if (link_poll(now) == 2) board_restart();
        }
    }
#endif
    ui.battery = ui.hour = UNKNOWN;
    for (int i = 0; i < LCD_H / STRIP_H; i++) show();
    lcd_on();
    board_backlight(LIGHT_ON);

    found = store_load();
    atlas_open();
    radio_init();
    gfx_idle = atlas_idle = board_listen;
    ui.no_transmit = !rf_can_send(14650000) || !rf_can_send(44600000);
    for (int i = 0; i < 2; i++)                           /* start in the first zone that has channels */
        while (found && !store_count(ui.zone[i])) ui.zone[i]++;
    if (store_count(ui.zone[1]) > 1) ui.chan[1] = 1;
    ui.no_channels = !found;
    store_recall(&ui);
#ifdef K5PLUS
    ui_first_place(&ui);
#endif
    while (clock_ms() < 1800) board_service();
    ui.screen = SC_HOME;

    uint32_t keyed = 0, changed = 0;
    uint8_t light = LIGHT_ON;
    for (;;) {
        uint32_t now = clock_ms();
        board_service();
        power_switch(now);
        int pc = link_poll(now);
        if (pc == 1) {
            if (!ui.pc) {
                ui.pc = 1;
                radio_stop();
                ui.screen = SC_HOME;
                ui.scanning = 0;
                for (int i = 0; i < LCD_H / STRIP_H; i++) show();
                board_backlight(light = LIGHT_ON);
            }
            continue;                                     /* the drawing buffer is in use */
        }
        if (pc == 2) board_restart();                     /* start again with the new channels */
        ui.pc = 0;
        if (now - keyed >= 8) { keyed = now; keys(now); }
        ui_tick(&ui, now);
        static uint8_t torch;
        if (torch != ui.torch) { torch = ui.torch; board_torch(torch); }
#ifndef K5PLUS
        gps(now);
#endif
        battery(now);
        fm_poll(&ui, now);
        if (store_total() || ui.tuned || ui.fm) radio_poll(&ui, now);
        if (ui.screen == SC_TX || ui.screen == SC_RX) changed = now;
        else if (now - changed > 5000) { changed = now; store_keep(&ui); }
        int want = ui_light(&ui);
        if (want && !light) for (int i = 0; i < LCD_H / STRIP_H; i++) show();      /* the right picture first, then the light */
        if (want != light) { light = (uint8_t)want; board_backlight(want); }
        if (light) show();
    }
}

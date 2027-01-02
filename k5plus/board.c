/* The Baofeng UV-K5 Plus with the 5RHNRF board: an AT32F421 processor at 120 MHz. Its wiring and start-up values are the ones
 * Capsule+ for this radio uses (github.com/w5adh/capsule-plus-k5plus), which runs, receives and transmits on a real one. */
#include "board.h"
#include "rf.h"
/* With UV22 defined, this is the UV-22 with the UV22NRF board: the same processor, screen and radio chip on other pins. Its wiring and
 * start-up values were read from Baofeng's own 0.10 firmware, copied out of the owner's radio (notes/hardware-notes.md). */

#define REG(a) (*(volatile uint32_t *)(a))
#define PIN(p, n) ((uint8_t)((p) << 4 | (n)))
enum { A, B, C, F = 5 };
#define PORT(p) (0x48000000u + (uint32_t)((p) >> 4) * 0x400u)
#define BIT(p) (1u << ((p) & 15))

#ifdef UV22
#define SPEAKER PIN(B, 2)
#define TORCH PIN(B, 7)                  /* the lamp on top; Baofeng lights it while talking */
#define LIGHT PIN(F, 7)                  /* on or off: no timer reaches this pin */
#define PTT PIN(A, 10)
#define NOR_CS PIN(A, 2)
#define RF_CS PIN(B, 3)
#define RF_CK PIN(B, 5)
#define RF_IO PIN(B, 6)
#define FM_CK PIN(A, 4)
#define UHF_IN PIN(A, 13)                /* the UHF receive path; the other three hang on the radio chip's own pins */
#define TURN_A PIN(A, 8)                 /* the channel knob */
#define TURN_B PIN(A, 15)
#define LCD_CS PIN(B, 12)
#define LCD_RST PIN(B, 8)
#define LCD_DC PIN(C, 15)
#define MHZ 108u
#else
#define SPEAKER PIN(B, 7)
#define HOLD PIN(F, 6)
#define TORCH PIN(F, 7)
#define KNOB PIN(B, 0)
#define LIGHT PIN(A, 4)
#define PTT PIN(A, 10)
#define RED PIN(A, 13)
#define GREEN PIN(A, 14)
#define SIDE2 PIN(A, 15)
#define NOR_CS PIN(A, 8)
#define RF_CS PIN(C, 13)
#define RF_CK PIN(A, 2)
#define RF_IO PIN(A, 3)
#define FM_CK PIN(C, 15)
#define LCD_CS PIN(B, 2)
#define LCD_RST PIN(B, 12)
#define LCD_DC PIN(B, 14)
#define MHZ 120u
#endif

int board_detect(void) { return REG(0xE000ED00) >> 4 == 0x410FC24 ? BOARD_M4 : BOARD_UNKNOWN; }

/* ---- pins ---- */

static void hi(uint8_t p) { REG(PORT(p) + 0x18) = BIT(p); }
static void lo(uint8_t p) { REG(PORT(p) + 0x28) = BIT(p); }
static int in(uint8_t p) { return (REG(PORT(p) + 0x10) & BIT(p)) != 0; }

enum { M_IN, M_OUT, M_PART, M_ANALOG, UP = 4 };           /* M_PART: one of the processor's own parts has the pin */
static void mode(uint8_t p, int m)
{
    uint32_t b = PORT(p), s = (p & 15) * 2u;
    REG(b + 0x0C) = (REG(b + 0x0C) & ~(3u << s)) | (m & UP ? 1u : 0u) << s;
    REG(b) = (REG(b) & ~(3u << s)) | (uint32_t)(m & 3) << s;
}
static void part(uint8_t p, uint32_t which, int up)
{
    uint32_t r = PORT(p) + (p & 8 ? 0x24 : 0x20), s = (p & 7) * 4u;
    REG(r) = (REG(r) & ~(15u << s)) | which << s;
    mode(p, M_PART | (up ? UP : 0));
}

#ifdef UV22
static void clocks(void)                                  /* as Baofeng sets it: the processor's own 8 MHz / 2 x 27. There is no crystal to count on */
{
    REG(0x40021000) |= 1;
    while (!(REG(0x40021000) >> 1 & 1)) { }
    REG(0x40021004) &= ~3u;
    while (REG(0x40021004) >> 2 & 3) { }
    REG(0x40021000) &= ~(1u << 24);
    while (REG(0x40021000) >> 25 & 1) { }
    REG(0x40022000) = 0x153;
    REG(0x40021004) = 1u << 29 | 10u << 18 | 2u << 14;    /* x 27, and the battery's converter at a sixth */
    REG(0x40021000) |= 1u << 24;
    while (!(REG(0x40021000) >> 25 & 1)) { }
    REG(0x40021004) |= 2;
    while ((REG(0x40021004) >> 2 & 3) != 2) { }
}
#else
static void clocks(void)                                  /* 16 MHz crystal / 2 x 15 */
{
    REG(0x40021004) &= ~3u;
    while (REG(0x40021004) >> 2 & 3) { }
    REG(0x40021000) &= ~(1u << 24);
    while (REG(0x40021000) >> 25 & 1) { }
    REG(0x40021000) |= 1;
    while (!(REG(0x40021000) >> 1 & 1)) { }
    REG(0x40021000) |= 1u << 16;
    while (!(REG(0x40021000) >> 17 & 1)) { }
    REG(0x40022000) = 0x153;
    REG(0x40021004) = (REG(0x40021004) & ~(15u << 18 | 3u << 29 | 3u << 14)) | 3u << 16 | 13u << 18 | 2u << 14;      /* and the battery's converter at a sixth */
    REG(0x40021000) |= 1u << 24;
    while (!(REG(0x40021000) >> 25 & 1)) { }
    REG(0x40021004) |= 2;
    while ((REG(0x40021004) >> 2 & 3) != 2) { }
}
#endif

void board_init(int board)
{
    (void)board;
    REG(0x40021014) |= 1u << 22;
    (void)REG(0x40021014);
#ifndef UV22                                             /* whose volume knob is the switch itself */
    hi(HOLD);                                             /* first of all: keep the supply on */
    mode(HOLD, M_OUT);
#endif
    clocks();
    REG(0x40021014) |= 7u << 17;
    REG(0x40021018) |= 1u << 14 | 1u << 12 | 1u << 9;     /* cable, memory chip, converter */
    REG(0x4002101C) |= 1u << 14 | 1u << 8;                /* screen, the light's timer */
    (void)REG(0x40021014);
#ifdef UV22
    static const uint8_t low[] = { SPEAKER, TORCH, LIGHT, UHF_IN, PIN(A, 14), PIN(A, 11), PIN(A, 12) },
        high[] = { NOR_CS, RF_CS, RF_CK, RF_IO, FM_CK, LCD_CS, LCD_RST, LCD_DC, PIN(A, 3), PIN(B, 0), PIN(B, 4), PIN(B, 10), PIN(B, 11) };
#else
    static const uint8_t low[] = { SPEAKER, TORCH, LIGHT, RED, GREEN }, high[] = { NOR_CS, RF_CS, RF_CK, RF_IO, FM_CK, LCD_CS, LCD_RST, LCD_DC,
        PIN(B, 8), PIN(B, 9), PIN(B, 10), PIN(B, 11) };
#endif
    for (unsigned i = 0; i < sizeof low; i++) { lo(low[i]); mode(low[i], M_OUT); }
    for (unsigned i = 0; i < sizeof high; i++) { hi(high[i]); mode(high[i], M_OUT); }
#ifdef UV22
    mode(PIN(C, 13), M_IN | UP);
    mode(PIN(C, 14), M_IN | UP);
    mode(PIN(F, 6), M_IN | UP);
    mode(PIN(B, 14), M_IN | UP);
    mode(TURN_A, M_IN | UP);
    mode(TURN_B, M_IN | UP);
#else
    for (int i = 3; i < 7; i++) mode(PIN(B, i), M_IN | UP);
    mode(KNOB, M_IN | UP);
    mode(SIDE2, M_IN | UP);
#endif
    mode(PIN(A, 0), M_ANALOG);
    mode(PIN(A, 1), M_ANALOG);
    for (int i = 5; i < 8; i++) part(PIN(A, i), 0, 0);
    part(PIN(B, 13), 0, 0);
    part(PIN(B, 15), 0, 0);
    part(PIN(A, 9), 1, 0);
    part(PTT, 1, 1);
    REG(0x40013000) = 0x344 | 3 << 3;                     /* memory chip: 7.5 MHz */
    REG(0x40003800) = 0x344 | 2 << 3;                     /* screen: 15 MHz */
    REG(0x40013808) = (MHZ * 1000000 + 57600) / 115200;
    REG(0x4001380C) = 0x200C;
#ifndef UV22
    /* the light, dimmed: 20 kHz, 15 parts in a hundred on */
    REG(0x40002018) = 0x60;
    REG(0x40002020) = 1;
    REG(0x4000202C) = MHZ * 50 - 1;
    REG(0x40002034) = MHZ * 50 * 15 / 100;
    REG(0x40002000) = 1;
#endif
    /* A watchdog of about six seconds: if Kraken ever hangs, even while transmitting, the radio restarts. */
    REG(0x40003000) = 0x5555;
    REG(0x40003004) = 4;
    REG(0x40003000) = 0xAAAA;
    REG(0x40003000) = 0xCCCC;
}

#ifdef UV22
/* The radio chip's own pins: 0x20 receives below 300 MHz, 0x08 transmits there, 0x04 transmits above, 0x10 is the green lamp. */
static uint8_t green;
static void paths(uint32_t on, int uhf_in)
{
    lo(UHF_IN);
    uint16_t v = (uint16_t)(rf_read(0x33) & ~0x3C3C);
    rf_write(0x33, v);                                    /* everything off first */
    if (on | green) rf_write(0x33, (uint16_t)(v | on | green));
    if (uhf_in) hi(UHF_IN);
}
void board_path(int path) { paths(path == PATH_VHF ? 0x20 : 0, path == PATH_UHF); }
void board_path_tx(int path) { paths(path == PATH_VHF ? 0x08 : path == PATH_UHF ? 0x04 : 0, 0); }
static uint8_t lamp_talk, lamp_torch;
static void lamp(void) { if (lamp_talk | lamp_torch) hi(TORCH); else lo(TORCH); }
void board_torch(int on) { lamp_torch = (uint8_t)on; lamp(); }
void board_lamp(int on) { lamp_talk = (uint8_t)on; lamp(); }
static void green_lamp(int on)
{
    uint8_t g = on ? 0x10 : 0;
    if (g == green) return;
    green = g;
    rf_write(0x33, (uint16_t)((rf_read(0x33) & ~0x1010) | g));
}
#else
/* The receive and transmit paths hang on the radio chip's own pins: 3 and 4 transmit, 5 and 6 receive; low band, then high. */
static void paths(uint32_t on)
{
    uint16_t v = (uint16_t)(rf_read(0x33) & ~0x7878);
    rf_write(0x33, v);                                    /* everything off first */
    if (on) rf_write(0x33, (uint16_t)(v | on));
}
void board_path(int path) { paths(path == PATH_VHF ? 0x20 : path == PATH_UHF ? 0x40 : 0); }
void board_path_tx(int path) { paths(path == PATH_VHF ? 0x08 : path == PATH_UHF ? 0x10 : 0); }

void board_torch(int on) { if (on) hi(TORCH); else lo(TORCH); }
void board_lamp(int on) { if (on) hi(RED); else lo(RED); }
static void green_lamp(int on) { if (on) hi(GREEN); else lo(GREEN); }
#endif
static uint8_t fm_loud, rf_loud;
void board_audio(int on)
{
    rf_loud = (uint8_t)on;
    green_lamp(on);
    if (on || fm_loud) hi(SPEAKER); else lo(SPEAKER);
}
void board_fm_sound(int on) { fm_loud = (uint8_t)on; board_audio(rf_loud); }

/* The data wire is the radio chip's too, which ignores it while it is not selected. */
void board_fm_wire(int ck, int d)
{
    static uint8_t was;
    if (!ck) lo(FM_CK);
    if (d == 2 && was != 2) mode(RF_IO, M_IN | UP);
    if (d == 1) hi(RF_IO); else if (!d) lo(RF_IO);
    if (d != 2 && was == 2) mode(RF_IO, M_OUT);
    was = (uint8_t)d;
    if (ck) hi(FM_CK);
}
int board_fm_read(void) { return in(RF_IO); }

#ifdef UV22
static uint8_t dimmed;                                    /* this light has no dimmer, so the picture is darkened instead */
void board_backlight(int how)
{
    dimmed = how == LIGHT_DIM;
    if (how) hi(LIGHT); else lo(LIGHT);
}

int board_ptt(void) { return !in(PTT); }
int board_switched_off(void) { return 0; }                /* the knob cuts the supply itself, so there is nothing to see */

void board_power_cut(void)
{
    board_lamp(0);
    fm_loud = 0;
    board_audio(0);
    board_path(PATH_NONE);
    board_backlight(0);
}

/* The channel knob: two contacts that change one after the other, and a click each time both have. Looked at very often. */
static int8_t turned;
static void knob(void)
{
    static uint8_t rest = 3, half, last = 3, times;
    uint8_t v = (uint8_t)(in(TURN_A) | in(TURN_B) << 1);
    if (v != last) { last = v; times = 0; return; }
    if (times < 4) { times++; return; }                   /* the contacts bounce */
    if (v == 1 || v == 2) { if (!half) half = v; }
    else {
        if (v != rest && half) turned = (int8_t)(turned + ((half == 1) == (rest == 3) ? -1 : 1));
        rest = v;
        half = 0;
    }
}
int board_turned(void) { int n = turned; turned = 0; return n; }

int board_key(void)                                       /* the same numbers as on the UV-17 Pro GPS, which has the same keys */
{
    static const uint8_t pull[5] = { 0, 0, 4, 10, 11 };
    static const uint8_t keys[20] = { 255, 0, 255, 1, 6, 10, 3, 14, 7, 11, 4, 15, 8, 12, 2, 16, 9, 13, 5, 17 };
    for (int c = 0; c < 5; c++) {
        REG(0x48000418) = 0xC11;
        if (c) lo(PIN(B, pull[c]));
        delay_us(5);
        int k = !in(PIN(C, 13)) ? 0 : !in(PIN(C, 14)) ? 1 : !in(PIN(F, 6)) ? 2 : !in(PIN(B, 14)) ? 3 : 4;
        REG(0x48000418) = 0xC11;
        if (k < 4 && keys[c * 4 + k] != 255) return keys[c * 4 + k];
    }
    return -1;
}
#else
void board_backlight(int how)
{
    if (how == LIGHT_DIM) { part(LIGHT, 4, 0); return; }
    if (how) hi(LIGHT); else lo(LIGHT);
    mode(LIGHT, M_OUT);
}

int board_ptt(void) { return !in(PTT); }
int board_switched_off(void) { return in(KNOB); }

void board_power_cut(void)
{
    board_lamp(0);
    fm_loud = 0;
    board_audio(0);
    board_path(PATH_NONE);
    board_backlight(0);
    lo(HOLD);
}

int board_key(void)                                       /* the same numbers as on the UV-17 Pro GPS; 18 A/B, 19 VFO/MR, 20 BAND */
{
    static const uint8_t keys[20] = { 18, 19, 20, 1, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 3, 4, 2, 5 };
    if (!in(SIDE2)) return 0;
    for (int r = 0; r < 5; r++) {
        REG(0x48000418) = 0xF00;
        if (r) REG(0x48000428) = 0x80u << r;
        delay_us(5);
        uint32_t v = ~REG(0x48000410) >> 3 & 15;
        REG(0x48000418) = 0xF00;
        for (int c = 0; c < 4; c++) if (v >> c & 1) return keys[r * 4 + c];
    }
    return -1;
}
#endif

/* ---- battery: pin PA1 ---- */

#define ADC(r) REG(0x40012400 + (r))
int board_battery(void)
{
    static uint8_t state;                                 /* 0 not started, 1 ready, 2 measuring */
    if (!state) {
        ADC(0x08) = 0xE0001;                              /* on, started by software */
        ADC(0x10) = 7u << 3;
        ADC(0x2C) = 0;
        ADC(0x34) = 1;
        for (uint32_t b = 8; b >= 4; b >>= 1) {
            ADC(0x08) |= b;
            for (int i = 0; i < 20000 && (ADC(0x08) & b); i++) { }
        }
        state = 1;
    }
    if (state == 1) { ADC(0x08) |= 5u << 20; state = 2; return 0; }
    if (!(ADC(0x00) & 2)) return 0;
    state = 1;
#ifdef UV22
    int mv = (int)((ADC(0x4C) & 0xFFF) * 482 / 160);      /* Baofeng's own sum: 48.2 mV for each of its 256 steps */
#else
    int mv = (int)((ADC(0x4C) & 0xFFF) * 7600 / 2537);    /* 7.60 V reads 2537 */
#endif
    return mv ? mv : 1;
}

/* ---- time: SysTick, looked at and never an interrupt ---- */

static uint32_t last, rest, ms;
static uint8_t going;
uint32_t board_mhz(void) { return MHZ; }

static uint32_t since(void)
{
    if (!going) {
        going = 1;
        REG(0xE000E010) = 0;
        REG(0xE000E014) = 0xFFFFFF;
        REG(0xE000E018) = 0;
        REG(0xE000E010) = 5;
        last = REG(0xE000E018);
    }
    uint32_t v = REG(0xE000E018), d = (last - v) & 0xFFFFFF;
    last = v;
    rest += d;
    while (rest >= MHZ * 1000) { rest -= MHZ * 1000; ms++; }
    return d;
}
uint32_t clock_ms(void) { since(); return ms; }
void delay_us(uint32_t us)
{
    since();
    for (uint32_t got = 0, want = us * MHZ; got < want;) got += since();
}
void delay_ms(uint32_t n) { while (n--) { delay_us(1000); board_service(); } }

/* ---- the cable. Its receive wire is also the talk key, so a press arrives as one long "break", which is thrown away ---- */

static uint8_t queue[128], q_in, q_out, clean;
static uint32_t t_byte;

void board_restart(void)
{
    board_audio(0);
    board_path(PATH_NONE);
    REG(0xE000ED0C) = 0x05FA0004;
    for (;;) { }
}

void board_listen(void)
{
#ifdef UV22
    knob();
#endif
    static const uint8_t ask[8] = { 0xAA, 0x42, 0, 0, 0, 0x83, 0xF4, 0xEF };      /* the flashing page wants update mode */
    static uint8_t n;
    uint32_t s = REG(0x40013800);
    if (!(s >> 5 & 1)) { if (s & 8) (void)REG(0x40013804); return; }
    uint8_t c = (uint8_t)REG(0x40013804);
    if (s & 2) { clean = 0; n = 0; return; }              /* a framing error: the talk key, not data */
    if (ms - t_byte > 100) clean = 0;
    t_byte = ms;
    if (clean < 255) clean++;
    if ((uint8_t)(q_in + 1 - q_out) < sizeof queue) queue[q_in++ & 127] = c;
    n = c == ask[n] ? n + 1 : c == ask[0];
    if (n == 8) board_restart();
}
void board_service(void) { REG(0x40003000) = 0xAAAA; board_listen(); }
int board_byte(void) { board_listen(); return q_in == q_out ? -1 : queue[q_out++ & 127]; }

void board_send(const void *p, int n)
{
    const uint8_t *b = p;
    while (n--) {
        for (uint32_t i = 0; i < 40000 && !(REG(0x40013800) >> 7 & 1); i++) { }
        REG(0x40013804) = *b++;
        board_listen();
    }
}
int board_cable_busy(void) { return clean >= 3 && ms - t_byte < 1000; }

/* ---- the radio chip ---- */

static void rf_bits(uint32_t v, int n)
{
    for (uint32_t b = 1u << (n - 1); b; b >>= 1) {
        lo(RF_CK);
        if (v & b) hi(RF_IO); else lo(RF_IO);
        delay_us(1);
        hi(RF_CK);
        delay_us(1);
    }
    lo(RF_CK);
}
static void rf_begin(void) { lo(RF_CK); lo(RF_CS); delay_us(1); }
static void rf_finish(void) { hi(RF_CS); hi(RF_IO); hi(RF_CK); delay_us(1); }

void rf_write(uint8_t reg, uint16_t v)
{
    rf_begin();
    rf_bits((uint32_t)(reg & 0x7F) << 16 | v, 24);
    delay_us(1);
    rf_finish();
}

uint16_t rf_read(uint8_t reg)
{
    uint32_t v = 0;
    rf_begin();
    rf_bits(reg | 0x80u, 8);
    mode(RF_IO, M_IN | UP);
    delay_us(1);
    for (int i = 0; i < 16; i++) {
        hi(RF_CK);
        delay_us(1);
        v = v << 1 | (uint32_t)in(RF_IO);
        lo(RF_CK);
        delay_us(1);
    }
    hi(RF_CS);
    mode(RF_IO, M_OUT);
    rf_finish();
    return (uint16_t)v;
}

/* ---- the memory chip ---- */

static uint8_t nor_byte(uint8_t o)
{
    while (!(REG(0x40013008) & 2)) { }
    REG(0x4001300C) = o;
    while (!(REG(0x40013008) & 1)) { }
    return (uint8_t)REG(0x4001300C);
}

static void nor_command(uint8_t c, uint32_t a, int with)
{
    lo(NOR_CS);
    nor_byte(c);
    for (int i = 16; with && i >= 0; i -= 8) nor_byte((uint8_t)(a >> i));
}

void nor_read(uint32_t a, void *out, int n)
{
    uint8_t *p = out;
#ifdef UV22                                              /* Baofeng's firmware can leave the chip asleep */
    static uint8_t awake;
    if (!awake) { awake = 1; nor_command(0xAB, 0, 0); hi(NOR_CS); delay_us(40); }
#endif
    nor_command(0x03, a, 1);
    for (int i = 0; i < n; i++) { p[i] = nor_byte(0xFF); if (!(i & 31)) board_listen(); }
    hi(NOR_CS);
}

int nor_may_write(uint32_t a, int n)                      /* the channels, the zones' names, and everything of Kraken's own */
{
    uint32_t e = a + (uint32_t)n;
    return n > 0 && (e <= 0x8000 || (a >= 0xA000 && e <= 0xB000) || (a >= 0x14C000 && e <= 0x1FF000));
}

static int nor_wait(void)
{
    for (int i = 0; i < 3000; i++) {
        nor_command(0x05, 0, 0);
        uint8_t s = nor_byte(0xFF);
        hi(NOR_CS);
        if (!(s & 1)) return 1;
        delay_us(500);
        board_service();
    }
    return 0;
}

int nor_erase(uint32_t a)
{
    if ((a & 0xFFF) || !nor_may_write(a, 4096)) return 0;
    nor_command(0x06, 0, 0);
    hi(NOR_CS);
    nor_command(0x20, a, 1);
    hi(NOR_CS);
    return nor_wait();
}

int nor_program(uint32_t a, const void *p, int n)
{
    const uint8_t *b = p;
    if (!nor_may_write(a, n)) return 0;
    while (n > 0) {
        int k = 256 - (int)(a & 255);
        uint8_t back[32];
        if (k > n) k = n;
        nor_command(0x06, 0, 0);
        hi(NOR_CS);
        nor_command(0x02, a, 1);
        for (int i = 0; i < k; i++) nor_byte(b[i]);
        hi(NOR_CS);
        if (!nor_wait()) return 0;
        for (int i = 0; i < k; i += 32) {
            int m = k - i < 32 ? k - i : 32;
            nor_read(a + (uint32_t)i, back, m);
            for (int j = 0; j < m; j++) if (back[j] != b[i + j]) return 0;
        }
        a += (uint32_t)k;
        b += k;
        n -= k;
    }
    return 1;
}

/* ---- the screen ---- */

static void byte_out(uint32_t v)
{
    while (!(REG(0x40003808) & 2)) { }
    REG(0x4000380C) = v & 0xFF;
}
static void lcd_end(void) { while (REG(0x40003808) >> 7 & 1) { } hi(LCD_CS); }
static void cmd(uint32_t c) { lo(LCD_DC); lo(LCD_CS); byte_out(c); lcd_end(); }
static void data(uint32_t v) { hi(LCD_DC); lo(LCD_CS); byte_out(v); lcd_end(); }

/* The panel's start-up values: command, count, data. */
static const uint8_t setup[] = {
    0xB1, 3, 0x05, 0x3A, 0x3A, 0xB2, 3, 0x05, 0x3A, 0x3A,
    0xB3, 6, 0x05, 0x3A, 0x3A, 0x05, 0x3A, 0x3A, 0xB4, 1, 0x03,
    0xC0, 3, 0x62, 0x02, 0x04, 0xC1, 1, 0xC0, 0xC2, 2, 0x0D, 0x00,
    0xC3, 2, 0x8D, 0x6A, 0xC4, 2, 0x8D, 0xEE, 0xC5, 1, 0x12,
    0xE0, 16, 0x03, 0x1B, 0x12, 0x11, 0x3F, 0x3A, 0x32, 0x34, 0x2F, 0x2B, 0x30, 0x3A, 0x00, 0x00, 0x01, 0x05,
    0xE1, 16, 0x03, 0x1B, 0x12, 0x11, 0x32, 0x2F, 0x2A, 0x2F, 0x2E, 0x2C, 0x35, 0x3F, 0x00, 0x00, 0x01, 0x05,
    0xFC, 1, 0x8C, 0x36, 1,
#ifdef UV22
    0xA0,
#else
    0x60,
#endif
     0x3A, 1, 0x05, 0
};

void lcd_init(void)
{
    delay_ms(10);
    lo(LCD_RST);
    delay_ms(10);
    hi(LCD_RST);
    delay_ms(120);
    cmd(0x11);
    delay_ms(120);
    for (const uint8_t *s = setup; *s;) {
        cmd(*s++);
        for (int n = *s++; n; n--) data(*s++);
    }
}

void lcd_window(int x, int y, int w, int h)
{
    cmd(0x2A); data(0); data((uint32_t)x); data(0); data((uint32_t)(x + w - 1));
    cmd(0x2B); data(0); data((uint32_t)y); data(0); data((uint32_t)(y + h - 1));
    cmd(0x2C);
}

void lcd_pixels(const uint16_t *p, int n)
{
    hi(LCD_DC);
    lo(LCD_CS);
    while (n--) {
        uint32_t v = *p++;
#ifdef UV22
        if (dimmed) v = v >> 2 & 0x39E7;
#endif
        if (!(n & 31)) board_listen();
        byte_out(v >> 8);
        byte_out(v);
    }
    lcd_end();
}

void lcd_on(void) { cmd(0x29); }

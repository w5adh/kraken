#include "board.h"

#define REG(a) (*(volatile uint32_t *)(a))
#define PIN(p, n) ((uint8_t)((p) << 4 | (n)))
enum { A, B, C, D, F = 5 };

/* What differs between the boards. A pin is its port in the high four bits and its number in the low. */
typedef struct {
    uint32_t base[6];
    uint8_t in, out, set, clr;                            /* port register offsets */
    uint8_t lcd_wr, rx_vhf, rx_uhf, tx_vhf, tx_uhf, audio_sel, switch_off, lamp, gps;
    uint8_t row0;                                         /* the first of four key rows on port B */
    uint8_t keys[20];                                     /* five rows of PB5, PB4, PB3, PB2 */
    uint16_t outs[6], rest[6], ups[6];                    /* outputs, their resting levels, inputs with pull-ups */
} board_t;

static const board_t boards[2] = {
    {   /* Cortex-M0 */
        { 0x48000000, 0x48000400, 0x48000800, 0x48000C00, 0, 0x48001400 }, 0x10, 0x14, 0x18, 0x28,
        PIN(F, 6), PIN(C, 13), PIN(C, 6), PIN(C, 2), PIN(C, 3), PIN(A, 12), PIN(C, 0), PIN(D, 2), PIN(C, 1), 8,
        { 255, 1, 0, 255, 9, 13, 17, 5, 8, 12, 16, 2, 7, 11, 15, 4, 6, 10, 14, 3 },
        { 0x1B14, 0xFF41, 0xFFFE, 0x0004, 0, 0x00F0 }, { 0xF7E4, 0xFFFF, 0x9CB3, 0, 0, 0x00E0 },
        { 0xC40B & ~3, 0x00BE, 0x0001, 0, 0, 0 },
    },
    {   /* Cortex-M4 */
        { 0x40010800, 0x40010C00, 0x40011000, 0x40011400, 0, 0x40011C00 }, 0x08, 0x0C, 0x10, 0x14,
        PIN(F, 6), PIN(C, 13), PIN(C, 6), PIN(C, 2), PIN(C, 3), PIN(A, 12), PIN(C, 0), PIN(D, 2), PIN(C, 1), 8,
        { 255, 1, 0, 255, 9, 13, 17, 5, 8, 12, 16, 2, 7, 11, 15, 4, 6, 10, 14, 3 },
        { 0x1B14, 0xFF41, 0xFFFE, 0x0004, 0, 0x00F0 }, { 0xF7E4, 0xFFFF, 0x9CB3, 0, 0, 0x00E0 },
        { 0xC40B & ~3, 0x00BE, 0x0001, 0, 0, 0 },
    },
};

/* the same on both */
#define SPEAKER PIN(C, 14)
#define HOLD PIN(C, 15)
#define LIGHT PIN(A, 4)
#define PTT PIN(A, 10)
#define NOR_CS PIN(A, 8)
#define NOR_CK PIN(A, 5)
#define NOR_DO PIN(A, 6)
#define NOR_DI PIN(A, 7)
#define RF_CS PIN(B, 0)
#define RF_CK PIN(C, 5)
#define RF_IO PIN(C, 4)
#define LCD_CS PIN(C, 10)
#define LCD_RST PIN(C, 11)
#define LCD_DC PIN(C, 12)

static const board_t *P;
static int m0;

int board_detect(void)
{
    uint32_t id = REG(0xE000ED00);
    if (id >> 24 != 0x41) return BOARD_UNKNOWN;
    switch (id >> 4 & 0xFFF) {
    case 0xC20: return BOARD_M0;
    case 0xC24: return BOARD_M4;
    default: return BOARD_UNKNOWN;
    }
}

/* ---- pins ---- */

static void hi(uint8_t p) { REG(P->base[p >> 4] + P->set) = 1u << (p & 15); }
static void lo(uint8_t p) { REG(P->base[p >> 4] + P->clr) = 1u << (p & 15); }
static int in(uint8_t p) { return (int)(REG(P->base[p >> 4] + P->in) >> (p & 15) & 1); }

enum { M_IN, M_UP, M_OUT, M_ANALOG };

static void mode(uint8_t p, int m)
{
    uint32_t b = P->base[p >> 4], n = p & 15;
    if (m0) {
        uint32_t s = n * 2;
        REG(b + 0x0C) = (REG(b + 0x0C) & ~(3u << s)) | (m == M_UP ? 1u : 0u) << s;
        REG(b) = (REG(b) & ~(3u << s)) | (m == M_OUT ? 1u : m == M_ANALOG ? 3u : 0u) << s;
    } else {
        uint32_t r = b + (n < 8 ? 0 : 4), s = (n & 7) * 4;
        if (m == M_UP) hi(p);
        REG(r) = (REG(r) & ~(15u << s)) | (m == M_OUT ? 3u : m == M_UP ? 8u : m == M_ANALOG ? 0u : 4u) << s;
    }
}

static int is_tx(uint8_t p) { return p == P->tx_vhf || p == P->tx_uhf; }

void board_init(int board)
{
    m0 = board == BOARD_M0;
    P = &boards[m0 ? 0 : 1];
    if (m0) REG(0x40021014) |= 0x5Eu << 16;               /* ports A, B, C, D, F */
    else {
        REG(0x40021018) |= 1u | 0xBCu;                    /* pin functions, ports A, B, C, D, F */
        /* PB3, PB4, PA14 and PA15 start as debug pins; Baofeng turns that off, so Kraken does too */
        REG(0x40010004) = (REG(0x40010004) & ~(7u << 24)) | 4u << 24;
    }
    lo(P->tx_vhf);
    lo(P->tx_uhf);
    for (int p = 0; p < 6; p++) {
        if (!P->base[p]) continue;
        for (int n = 0; n < 16; n++) {
            uint8_t q = PIN(p, n);
            if (p == A && (n == 9 || n == 10)) continue;  /* the cable's serial port: leave it as the loader set it */
            if (P->outs[p] >> n & 1) {
                if ((P->rest[p] >> n & 1) && !is_tx(q)) hi(q);
                else lo(q);
                mode(q, M_OUT);
            } else if (P->ups[p] >> n & 1) mode(q, M_UP);
        }
    }
    mode(NOR_CK, M_OUT);
    mode(NOR_DI, M_OUT);
    mode(NOR_DO, M_IN);
    hi(NOR_CK);
    /* A watchdog of about six seconds: if Kraken ever hangs, even while transmitting, the radio restarts. */
    REG(0x40003000) = 0x5555;
    REG(0x40003004) = 4;
    REG(0x40003000) = 0xAAAA;
    REG(0x40003000) = 0xCCCC;
}

void board_path(int path)
{
    lo(P->tx_vhf);
    lo(P->tx_uhf);
    lo(path == PATH_VHF ? P->rx_uhf : P->rx_vhf);
    if (path == PATH_NONE) lo(P->rx_uhf);
    else hi(path == PATH_VHF ? P->rx_vhf : P->rx_uhf);
}

void board_path_tx(int path)
{
    lo(P->rx_vhf);
    lo(P->rx_uhf);
    lo(path == PATH_VHF ? P->tx_uhf : P->tx_vhf);
    if (path == PATH_VHF) hi(P->tx_vhf);
    else if (path == PATH_UHF) hi(P->tx_uhf);
}

void board_torch(int on) { if (on) hi(PIN(F, 4)); else lo(PIN(F, 4)); }
void board_lamp(int on) { if (on) hi(P->lamp); else lo(P->lamp); }

static uint8_t fm_loud, fm_power, fm_lost, rf_loud;     /* audio_sel low: the sound comes from the broadcast chip, and that chip has power */
void board_audio(int on)
{
    rf_loud = (uint8_t)on;
    if (on && fm_power) fm_lost = 1;
    if (on || !fm_power) hi(P->audio_sel);
    else lo(P->audio_sel);
    if (on || fm_loud) hi(SPEAKER);
    else lo(SPEAKER);
}
int board_fm_lost(void) { int was = fm_lost; fm_lost = 0; return was; }
void board_fm_power(int on) { fm_power = (uint8_t)on; board_audio(rf_loud); }
void board_fm_sound(int on) { fm_loud = (uint8_t)on; board_audio(rf_loud); }

#define FM_CK PIN(C, 8)
#define FM_IO PIN(C, 7)
void board_fm_wire(int ck, int d)
{
    static uint8_t was;
    if (!ck) lo(FM_CK);
    if (d == 2 && was != 2) mode(FM_IO, M_UP);
    if (d == 1) hi(FM_IO); else if (!d) lo(FM_IO);
    if (d != 2 && was == 2) mode(FM_IO, M_OUT);
    was = (uint8_t)d;
    if (ck) hi(FM_CK);
}
int board_fm_read(void) { return in(FM_IO); }


/* The backlight's pin can only be switched, so to dim it a timer has it switched 20,000 times a second, on for two tenths of the
 * time. The timer moves the next step from this list to the port by itself, so nothing else the radio does can make it flicker.
 * Both processors have this timer, and the channel it uses, at the same addresses. */
#define TIMER 0x40000400u                                 /* TIM3: its update uses channel 3 of the copier */
#define COPIER 0x40020000u
void board_backlight(int how)
{
    static uint32_t step[10];
    static uint8_t made;
    REG(TIMER + 0x00) = 0;
    if (made) REG(COPIER + 0x30) = 0;
    if (how != LIGHT_DIM) { if (how) hi(LIGHT); else lo(LIGHT); return; }
    if (!made) {
        for (int i = 0; i < 10; i++) step[i] = 1u << ((LIGHT & 15) + (i < 2 ? 0 : 16));       /* high half of the register clears */
        REG(0x40021014) |= 1;                             /* the copier's clock */
        REG(0x4002101C) |= 2;                             /* the timer's clock */
        made = 1;
    }
    REG(COPIER + 0x38) = P->base[A] + P->set;
    REG(COPIER + 0x3C) = (uint32_t)(uintptr_t)step;
    REG(COPIER + 0x34) = 10;
    REG(COPIER + 0x30) = 0x0AB1;                          /* words, around and around, memory to port */
    REG(TIMER + 0x28) = board_mhz() / 2 - 1;              /* half a microsecond a count */
    REG(TIMER + 0x2C) = 9;                                /* ten counts a step */
    REG(TIMER + 0x0C) = 0x0100;
    REG(TIMER + 0x14) = 1;
    REG(TIMER + 0x00) = 1;
}

int board_ptt(void) { return !in(PTT); }
int board_switched_off(void) { return in(P->switch_off); }

void board_power_cut(void)
{
    board_lamp(0);
    hi(P->gps);
    fm_loud = fm_power = 0;
    board_audio(0);
    board_path(PATH_NONE);
    board_backlight(0);
    lo(HOLD);
}

/* The key rows share pins with the screen, which ignores them while it is not selected. */
int board_key(void)
{
    uint32_t b = P->base[B], rows = 15u << P->row0;
    int found = -1;
    for (int r = 0; r < 5; r++) {
        REG(b + P->set) = rows;
        if (r) REG(b + P->clr) = 8u << P->row0 >> (r - 1);
        delay_us(8);
        uint32_t v = ~REG(b + P->in) >> 2 & 15;           /* bit 0 = PB2 */
        REG(b + P->set) = rows;
        for (int c = 0; c < 4; c++)
            if (v >> (3 - c) & 1) { found = P->keys[r * 4 + c]; break; }
        if (found >= 0) break;                            /* a side key grounds its column in every row */
    }
    return found == 255 ? -1 : found;
}

/* ---- battery: pin PA1 on the processor's first converter, as in Baofeng's firmware ---- */

#define ADC(r) REG(0x40012400 + (r))

static int soon(uint32_t r, uint32_t bit, uint32_t want)  /* waits a moment for a bit of the converter */
{
    for (int i = 0; i < 20000; i++) if ((ADC(r) & bit) == want) return 1;
    return 0;
}

static int adc_start(void)
{
    mode(PIN(A, 1), M_ANALOG);
    REG(0x40021018) |= 1u << 9;
    if (m0) {
        ADC(0x10) = 2u << 30;                             /* clock: a quarter of the bus */
        ADC(0x0C) = 0;
        ADC(0x08) |= 1;
        ADC(0x14) = 7;                                    /* the longest sampling time */
        ADC(0x28) = 2;                                    /* channel 1 */
        return soon(0x00, 1, 1);
    }
    REG(0x40021004) = (REG(0x40021004) & ~(3u << 14)) | 2u << 14;    /* clock: a sixth of the bus */
    ADC(0x08) = 0xE0001;                                  /* on, started by software */
    ADC(0x10) = 7u << 3;
    ADC(0x2C) = 0;
    ADC(0x34) = 1;
    ADC(0x08) |= 8;
    if (!soon(0x08, 8, 0)) return 0;
    ADC(0x08) |= 4;
    return soon(0x08, 4, 0);
}

int board_battery(void)
{
    static uint8_t state;                                 /* 0 not started, 1 ready, 2 measuring, 3 no converter */
    if (!state) state = adc_start() ? 1 : 3;
    if (state == 3) return 0;
    if (state == 1) {
        if (m0) ADC(0x08) |= 4; else ADC(0x08) |= 5u << 20;
        state = 2;
        return 0;
    }
    if (!(ADC(0x00) & (m0 ? 4u : 2u))) return 0;
    uint32_t v = ADC(m0 ? 0x40 : 0x4C) & 0xFFF;
    if (m0) ADC(0x00) = 4;
    state = 1;
    int mv = (int)(v * 3075 / 1000) - 300;                /* Baofeng's own formula, with four more bits */
    return mv < 1 ? 1 : mv;
}

/* ---- time: SysTick, looked at and never an interrupt ---- */

static uint32_t per_us, last, part, ms;
uint32_t board_mhz(void) { return per_us; }

static uint32_t core_mhz(void)
{
    uint32_t c = REG(0x40021004), f = 8, sw = c >> 2 & 3;
    /* The loader set the cable's port to 115,200 baud from this same clock, so its divider gives the speed. */
    uint32_t div = REG(m0 ? 0x4001380C : 0x40013808) & 0xFFFF, pre = c >> (m0 ? 8 : 11) & 7;
    if (div && (!m0 || !(REG(0x40021030) & 3))) {
        f = (div * 1152 + 5000) / 10000 << (pre & 4 ? (pre & 3) + 1 : 0);
        if (f >= 4 && f <= 200) return f;
        f = 8;
    }
    if (sw == 2 && m0) {
        uint32_t src = c >> 15 & 3, mul = (c >> 18 & 15) + 2;
        f = src ? 8 / ((REG(0x4002102C) & 15) + 1) : 4;
        f *= mul > 16 ? 16 : mul;
    } else if (sw == 2) {
        uint32_t k = (c >> 18 & 15) | (c >> 25 & 0x30);
        f = c >> 16 & 1 ? c >> 17 & 1 ? 4 : 8 : 4;
        f *= k < 15 ? k + 2 : k == 15 ? 16 : k + 1;
    }
    uint32_t h = c >> 4 & 15;
    if (h >= 8) f >>= h < 12 ? h - 7 : h - 6;
    return f < 1 || f > 200 ? 48 : f;
}

static uint32_t since(void)
{
    uint32_t v = REG(0xE000E018), d = (last - v) & 0xFFFFFF;
    last = v;
    board_listen();
    part += d;
    while (part >= per_us * 1000) { part -= per_us * 1000; ms++; }
    return d;
}

static void time_init(void)
{
    per_us = core_mhz();
    REG(0xE000E010) = 0;
    REG(0xE000E014) = 0xFFFFFF;
    REG(0xE000E018) = 0;
    REG(0xE000E010) = 5;
    last = REG(0xE000E018);
}

uint32_t clock_ms(void)
{
    if (!per_us) time_init();
    since();
    return ms;
}

void delay_us(uint32_t us)
{
    if (!per_us) time_init();
    since();
    for (uint32_t got = 0, want = us * per_us; got < want;) got += since();
}

void delay_ms(uint32_t n)
{
    while (n--) { delay_us(1000); board_service(); }
}

/* The loader leaves the cable's serial port running, and Kraken uses it as it is. The port's receive
 * wire is also the talk key, so a press arrives as one long "break", which is thrown away here. */
#define U_SR (m0 ? 0x4001381Cu : 0x40013800u)
static uint8_t queue[128], q_in, q_out, clean;
static uint32_t t_byte;

/* ---- the GPS receiver, on the second serial port: PA2 out, PA3 in, 9,600 baud ---- */

#define G_SR (m0 ? 0x4000441Cu : 0x40004400u)
static uint8_t g_queue[256], g_in, g_out, g_on;
static const char *g_say;

void board_gps(int on)
{
    g_on = 0;
    g_say = 0;
    if (!on) { hi(P->gps); return; }
    uint32_t c = REG(0x40021004), a = P->base[A], div;
    REG(0x4002101C) |= 1u << 17;
    if (m0) {
        REG(a + 0x20) = (REG(a + 0x20) & ~0xFF00u) | 0x1100;                 /* PA2, PA3: the serial port */
        REG(a) = (REG(a) & ~(15u << 4)) | 10u << 4;
        div = per_us * 1000000 / 9600 >> (c >> 10 & 1 ? (c >> 8 & 3) + 1 : 0);
        REG(0x40004400) = 0;
        REG(0x4000440C) = div;
        REG(0x40004400) = 0xD;
    } else {
        REG(a) = (REG(a) & ~0xFF00u) | 0x8B00;
        hi(PIN(A, 3));
        div = per_us * 1000000 / 9600 >> (c >> 10 & 1 ? (c >> 8 & 3) + 1 : 0);
        REG(0x40004408) = div;
        REG(0x4000440C) = 0x200C;
    }
    lo(P->gps);
    g_on = 1;
}

void board_gps_say(const char *s) { g_say = s; }
int board_gps_byte(void) { return g_in == g_out ? -1 : g_queue[g_out++]; }

static void gps_port(void)
{
    uint32_t s = REG(G_SR);
    if (m0 && (s & 15)) REG(0x40004420) = 15;
    if (s >> 5 & 1) {
        uint8_t c = (uint8_t)REG(m0 ? 0x40004424 : 0x40004404);
        if ((uint8_t)(g_in + 1) != g_out) g_queue[g_in++] = c;
    }
    if (g_say && (s >> 7 & 1)) {
        REG(m0 ? 0x40004428 : 0x40004404) = (uint8_t)*g_say++;
        if (!*g_say) g_say = 0;
    }
}

void board_restart(void)
{
    hi(P->gps);
    board_audio(0);
    board_path(PATH_NONE);
    REG(0xE000ED0C) = 0x05FA0004;
    for (;;) { }
}

/* Takes in what has arrived. If the flashing page asks for update mode, restart, so that the loader
 * is listening. Same request the UV-32 family's tools send. */
static void listen(void);

void board_listen(void) { listen(); }                     /* the GPS and the cable, also while the screen is drawn: neither port keeps more than a byte or two */

static void listen(void)
{
    if (g_on) gps_port();
    static const uint8_t ask[8] = { 0xAA, 0x42, 0, 0, 0, 0x83, 0xF4, 0xEF };
    static uint8_t n;
    uint32_t s = REG(U_SR);
    if (m0 && (s & 15)) REG(0x40013820) = 15;             /* clear line errors */
    if (!(s >> 5 & 1)) return;
    uint8_t c = (uint8_t)REG(m0 ? 0x40013824 : 0x40013804);
    if (s & 2) { clean = 0; n = 0; return; }              /* a framing error: the talk key, not data */
    if (ms - t_byte > 100) clean = 0;
    t_byte = ms;
    if (clean < 255) clean++;
    if ((uint8_t)(q_in + 1 - q_out) < sizeof queue) queue[q_in++ & 127] = c;
    n = c == ask[n] ? n + 1 : c == ask[0];
    if (n == 8) board_restart();
}

void board_service(void)
{
    REG(0x40003000) = 0xAAAA;
    listen();
}

int board_byte(void)
{
    listen();
    return q_in == q_out ? -1 : queue[q_out++ & 127];
}

void board_send(const void *p, int n)
{
    const uint8_t *b = p;
    while (n--) {
        for (uint32_t i = 0; i < 20000 && !(REG(U_SR) >> 7 & 1); i++) { }
        REG(m0 ? 0x40013828 : 0x40013804) = *b++;
        listen();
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

void rf_write(uint8_t reg, uint16_t v)
{
    lo(RF_CK);
    lo(RF_CS);
    delay_us(1);
    rf_bits((uint32_t)(reg & 0x7F) << 16 | v, 24);
    delay_us(1);
    hi(RF_CS);
    hi(RF_IO);
    hi(RF_CK);
    delay_us(1);
}

uint16_t rf_read(uint8_t reg)
{
    uint32_t v = 0;
    lo(RF_CK);
    lo(RF_CS);
    delay_us(1);
    rf_bits(reg | 0x80u, 8);
    mode(RF_IO, M_UP);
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
    hi(RF_IO);
    hi(RF_CK);
    delay_us(1);
    return (uint16_t)v;
}

/* ---- the memory chip, clocked by hand ---- */

static uint8_t nor_byte(uint8_t o)
{
    uint8_t v = 0;
    for (int i = 7; i >= 0; i--) {
        lo(NOR_CK);
        if (o >> i & 1) hi(NOR_DI); else lo(NOR_DI);
        hi(NOR_CK);
        v = (uint8_t)(v << 1 | in(NOR_DO));
    }
    return v;
}

void nor_read(uint32_t a, void *out, int n)
{
    uint8_t *p = out;
    lo(NOR_CS);
    nor_byte(0xAB);                                       /* wake it, in case it was left asleep */
    hi(NOR_CS);
    delay_us(30);
    lo(NOR_CS);
    nor_byte(0x03);
    nor_byte((uint8_t)(a >> 16));
    nor_byte((uint8_t)(a >> 8));
    nor_byte((uint8_t)a);
    while (n--) *p++ = nor_byte(0xFF);
    hi(NOR_CS);
}

int nor_may_write(uint32_t a, int n)
{
    uint32_t e = a + (uint32_t)n;
    if (n > 0 && a >= 0x14C000 && e <= 0x1FF000) return 1;              /* the maps and lists from the website */
    return n > 0 && (e <= 0x8000 || (a >= 0xA000 && e <= 0xB000) || (a >= 0xC000 && e <= 0xE000));
}

static void nor_command(uint8_t c, uint32_t a, int with)
{
    lo(NOR_CS);
    nor_byte(c);
    for (int i = 16; with && i >= 0; i -= 8) nor_byte((uint8_t)(a >> i));
}

static int nor_wait(void)                                 /* until the chip has finished; 0 if it never does */
{
    for (int i = 0; i < 3000; i++) {
        lo(NOR_CS);
        nor_byte(0x05);
        uint8_t s = nor_byte(0xFF);
        hi(NOR_CS);
        if (!(s & 1)) return 1;
        delay_us(500);
        board_service();
    }
    return 0;
}

static void nor_enable(void)
{
    uint8_t b;
    nor_read(0, &b, 1);                                   /* also wakes the chip */
    nor_command(0x06, 0, 0);
    hi(NOR_CS);
}

int nor_erase(uint32_t a)
{
    if ((a & 0xFFF) || !nor_may_write(a, 4096)) return 0;
    nor_enable();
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
        nor_enable();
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

static volatile uint32_t *set_w, *clr_w, *set_b;
static uint32_t wr;

static inline void byte_out(uint32_t v)
{
    *set_b = 0xFF000000u | (v & 0xFF) << 8;               /* all eight data pins at once */
    *clr_w = wr;
    *set_w = wr;
}
static void cmd(uint32_t c) { lo(LCD_DC); lo(LCD_CS); byte_out(c); hi(LCD_CS); }
static void data(uint32_t v) { hi(LCD_DC); lo(LCD_CS); byte_out(v); hi(LCD_CS); }

/* The panel's start-up values: command, count, data. */
static const uint8_t setup[] = {
    0xB1, 3, 0x05, 0x3A, 0x3A, 0xB2, 3, 0x05, 0x3A, 0x3A,
    0xB3, 6, 0x05, 0x3A, 0x3A, 0x05, 0x3A, 0x3A, 0xB4, 1, 0x03,
    0xC0, 3, 0x62, 0x02, 0x04, 0xC1, 1, 0xC0, 0xC2, 2, 0x0D, 0x00,
    0xC3, 2, 0x8D, 0x6A, 0xC4, 2, 0x8D, 0xEE, 0xC5, 1, 0x12,
    0xE0, 16, 0x03, 0x1B, 0x12, 0x11, 0x3F, 0x3A, 0x32, 0x34, 0x2F, 0x2B, 0x30, 0x3A, 0x00, 0x01, 0x02, 0x05,
    0xE1, 16, 0x03, 0x1B, 0x12, 0x11, 0x32, 0x2F, 0x2A, 0x2F, 0x2E, 0x2C, 0x35, 0x3F, 0x00, 0x00, 0x01, 0x05,
    0xFC, 1, 0x8C, 0x36, 1, 0x60, 0x3A, 1, 0x05, 0
};

void lcd_init(void)
{
    uint32_t w = P->base[P->lcd_wr >> 4];
    set_w = &REG(w + P->set);
    clr_w = &REG(w + P->clr);
    set_b = &REG(P->base[B] + P->set);
    wr = 1u << (P->lcd_wr & 15);
    hi(P->lcd_wr);
    hi(LCD_RST);
    delay_ms(2);
    lo(LCD_RST);
    delay_ms(2);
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
        if (!(n & 31)) board_listen();
        byte_out(v >> 8);
        byte_out(v);
    }
    hi(LCD_CS);
}

void lcd_on(void) { cmd(0x29); }

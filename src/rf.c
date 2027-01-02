#include "rf.h"
#include "board.h"

/* Start-up values, the ones Baofeng gives this chip on these boards. */
static const uint16_t start[][2] = {
    { 0x37, 0x1D0F }, { 0x13, 0x03BE }, { 0x12, 0x037B }, { 0x11, 0x027B }, { 0x10, 0x007A }, { 0x14, 0x0019 },
    { 0x49, 0x2A38 }, { 0x7B, 0x8420 }, { 0x19, 0x1041 }, { 0x2A, 0x4F18 },
    { 0x09, 0x006F }, { 0x09, 0x106B }, { 0x09, 0x2067 }, { 0x09, 0x3062 }, { 0x09, 0x4050 }, { 0x09, 0x5047 },
    { 0x09, 0x603A }, { 0x09, 0x702C }, { 0x09, 0x8041 }, { 0x09, 0x9037 }, { 0x09, 0xA025 }, { 0x09, 0xB017 },
    { 0x09, 0xC0E4 }, { 0x09, 0xD0CB }, { 0x09, 0xE0B5 }, { 0x09, 0xF09F },
    { 0x21, 0x06D8 }, { 0x5C, 0x5665 }, { 0x5D, 0x0F00 }, { 0x72, 0x3065 }, 
#ifdef UV22
    { 0x74, 0xFEF0 }, { 0x44, 0x8D8F }, { 0x45, 0x3359 },
#else
    { 0x74, 0xFA02 }, { 0x44, 0x8F88 }, { 0x45, 0x3201 },
#endif
    { 0x7D, 0xE952 }, { 0x48, 0xB3BF }, { 0x1F, 0x5454 }, { 0x3E, 0xA037 }, { 0x77, 0x88EF }, { 0x4F, 0x3732 }, { 0x26, 0x13A0 },
};

#ifdef K5PLUS                            /* what Baofeng's firmware for that board has instead */
#define DEVIATION 0x04E0
#define PA_OFF 0x007F
#else
#define DEVIATION 0x04D2
#define PA_OFF 0x0000
#endif

#define RX_ON 0xBFF1                     /* receiver on; every transmit bit (1, 2, 3) is zero */
#define TX_ON 0xC1FE

static uint8_t squelch = 3;

void rf_squelch(int level) { squelch = (uint8_t)level; }

/* ---- the factory's own values for this one radio, from 0xF000 in the memory chip ---- */

static uint8_t power[3][64];             /* high, middle, low: four rows of 16, UHF, VHF, 200, 350 */
static uint8_t sq[96];                   /* 0xF0C0: opening and closing levels for squelch 0 to 9, then four rows to take away: UHF, VHF, 200, 350 */
static uint8_t gain[2] = { 45, 45 };     /* wide, narrow */
static uint8_t trim = 8, mic = 13, tone_level = 63, dcs_level = 52, calibrated;

void rf_calibrate(void)
{
    uint8_t b[16];
    for (int i = 0; i < 3; i++) nor_read(0xF000 + (uint32_t)i * 64, power[i], 64);
    nor_read(0xF0C0, sq, 96);
    if (!sq[1] || sq[1] == 0xFF)             /* none: the values of a radio that was read */
        for (int i = 0; i < 96; i++) sq[i] = (uint8_t)(i < 32 ? (i & 15) + (i < 16 ? 0x6D : 0x6C) : i < 48 ? 25 : i < 64 ? 1 : i < 80 ? 4 : 28);
    nor_read(0xF210, b, 16);
    calibrated = power[0][0] != 0xFF && power[0][0];
    if (!calibrated) return;
    mic = b[0] & 31;
    tone_level = b[1] & 127;
    dcs_level = b[2] & 127;
    if (tone_level < 20 || tone_level > 110) tone_level = 63;      /* never measured: a code nobody can hear, or far too strong */
    if (dcs_level < 20 || dcs_level > 110) dcs_level = 52;
    for (int i = 0; i < 2; i++) if (b[3 + i] && b[3 + i] < 64) gain[i] = b[3 + i];
    trim = b[6] > 16 ? 8 : b[6];         /* sixteen steps of half a part per million; 8 = none */
}

static uint32_t trimmed(uint32_t f)
{
    uint32_t d = f / 1000 * (trim > 8 ? trim - 8u : 8u - trim) * 5 / 10000;
    return trim > 8 ? f + d : f - d;
}

/* The factory's amplifier setting for this frequency, or 0 if there is none to trust. */
static uint8_t bias(uint32_t f, int level)
{
    uint32_t mhz = f / 100000;
    int at;
    if (!calibrated) return 0;
    if (mhz >= 400 && mhz < 480) at = (int)(mhz - 400) / 10;
    else if (mhz >= 220 && mhz < 260) at = 32 + (int)(mhz - 200) / 5;
    else if (mhz >= 136 && mhz < 174) at = 16 + (int)(mhz - 130) / 3;
    else return 0;
    uint8_t v = power[level][at], top = power[0][at];
    return v == 0xFF || top == 0xFF || v > top ? 0 : v;
}

int rf_can_send(uint32_t f) { return bias(f, 0) != 0; }

void rf_init(void)
{
    rf_write(0x00, 0x8000);
    rf_write(0x00, 0x0000);
    for (unsigned i = 0; i < sizeof start / sizeof *start; i++) rf_write((uint8_t)start[i][0], start[i][1]);
    rf_write(0x40, (uint16_t)((rf_read(0x40) & 0xF000) | DEVIATION));
    rf_write(0x7D, (uint16_t)(0xE940 | mic));
    rf_write(0x36, PA_OFF);              /* power amplifier bias: none */
    rf_write(0x47, 0x6040);              /* sound off */
}

/* How much weaker a signal reads on this band than on most of VHF: the factory's row for it, as Baofeng's firmware picks it. */
static int weaker(uint32_t f)
{
    int mhz = (int)(f / 100000), i;
    if (mhz >= 400) { i = (mhz - 400) / 10; return sq[32 + (i > 9 ? 9 : i)]; }
    if (mhz >= 300) { i = mhz < 350 ? 0 : (mhz - 350) / 5; return sq[80 + (i > 9 ? 9 : i)]; }
    if (mhz >= 200) { i = (mhz - 200) / 5; return sq[64 + (i > 12 ? 12 : i)]; }
    if (mhz >= 130 && mhz < 180) { i = (mhz - 130) / 5; return sq[48 + i]; }
    return -1;
}

static uint16_t levels(uint32_t f)       /* the squelch register: opens at the high byte, closes below the low one */
{
    int w = weaker(f), hi, lo;
    if (!squelch) return 0x1000;
    if (w < 0) { hi = sq[9] - sq[48]; lo = hi - 3; }
    else { hi = sq[squelch] - w; lo = sq[16 + squelch] - w; }
    return hi < 2 || hi > 255 || lo < 1 || lo > hi ? 0x6F6E : (uint16_t)(hi << 8 | lo);
}

static uint32_t at;                      /* the frequency in use */

static void tune(uint32_t f, int narrow)
{
    at = f;
    board_path(f < 30000000 ? PATH_VHF : PATH_UHF);
    rf_write(0x30, 0x0000);
    rf_write(0x37, 0x1F0F);
    f = trimmed(f);
    rf_write(0x38, (uint16_t)f);
    rf_write(0x39, (uint16_t)(f >> 16));
    rf_write(0x43, narrow ? 0x4048 : 0x3028);
    rf_write(0x78, levels(at));
    rf_write(0x30, 0x0200);
    rf_write(0x30, RX_ON);
}

void rf_tune_narrow(uint32_t f) { tune(f, 1); }
void rf_tune_raw(uint32_t f) { tune(f, 0); }     /* wide: the steps are 25 kHz, so nothing falls between two */

void rf_follow(uint32_t f)
{
    at = f;
    f = trimmed(f);
    rf_write(0x38, (uint16_t)f);
    rf_write(0x39, (uint16_t)(f >> 16));
    rf_write(0x30, 0x0200);
    rf_write(0x30, RX_ON);
}

void rf_tune(const chan_t *c)
{
    rf_write(0x47, 0x6040);
    if (c->rx_tone >= 0x258) {
        rf_write(0x51, 0x904A);
        rf_write(0x07, (uint16_t)(((uint32_t)c->rx_tone * 20649u + 5000u) / 10000u));
    } else if (c->rx_tone) {
        uint32_t w = dcs_word(c->rx_tone);
        rf_write(0x51, 0x804A);
        rf_write(0x07, 0x0AD7);
        rf_write(0x08, (uint16_t)(w & 0xFFF));
        rf_write(0x08, (uint16_t)(0x8000 | w >> 12));
    } else rf_write(0x51, 0x0000);
    tune(c->rx, c->flags & CH_NARROW);
}

int rf_strength(void)                    /* evened out between bands */
{
    int w = weaker(at);
    return (rf_read(0x67) & 0x1FF) + (w < 0 ? 0 : w);
}

static uint16_t hiss[2];                 /* how strong nothing reads, below and above 300 MHz: on UHF that can be just under the squelch */
void rf_was_quiet(void)                  /* a channel with nothing on it is being left */
{
    uint16_t *h = &hiss[at >= 30000000], v = rf_read(0x67) & 0x1FF;
    if (!*h || v < *h) *h = v; else ++*h;                 /* follows it down at once, and up slowly: a weak signal must not become the usual */
}
int rf_near(void)                        /* within 2.5 dB of opening the squelch, and clearly over the usual hiss */
{
    int v = rf_read(0x67) & 0x1FF;
    return v + 5 >= (levels(at) >> 8) && v >= hiss[at >= 30000000] + 10;
}

int rf_open(const chan_t *c)
{
    uint16_t s = rf_read(0x0C);
    if (!(s & 2) && squelch) return 0;
    if (c->rx_tone >= 0x258) return s >> 10 & 1;
    if (c->rx_tone) return s >> 14 & 1;
    return 1;
}

void rf_sound(const chan_t *c, int on)
{
    if (!on) {
        board_audio(0);
        rf_write(0x47, 0x6040);
        return;
    }
    rf_write(0x47, c->flags & CH_AM ? 0x6740 : 0x6140);
    rf_write(0x48, c->flags & CH_AM ? 0xB3AA : (uint16_t)(0x800F | gain[c->flags & CH_NARROW ? 1 : 0] << 4));
    board_audio(1);
}

/* The same steps, in the same order, as Baofeng's firmware on both boards. */
int rf_send(const chan_t *c)
{
    int level = c->flags & CH_LOW ? 2 : c->flags & CH_MID ? 1 : 0;
    uint8_t b = bias(c->tx, level);
    if (!b) return 0;
    uint32_t f = trimmed(c->tx);
    board_audio(0);
    rf_write(0x47, 0x6040);
    board_path(PATH_NONE);
    rf_write(0x36, PA_OFF);
    rf_write(0x37, 0x1D0F);
    rf_write(0x30, 0x0000);
    rf_write(0x38, (uint16_t)f);
    rf_write(0x39, (uint16_t)(f >> 16));
    rf_write(0x43, c->flags & CH_NARROW ? 0x4048 : 0x3028);
    rf_write(0x59, 0x0020);              /* the message receiver off: this is a voice */
    rf_write(0x58, 0x0000);
    rf_write(0x70, 0x0000);
    rf_write(0x52, (uint16_t)(rf_read(0x52) & 0x1FFF));       /* the end-of-talk bit off, as Baofeng's firmware does each time */
    if (c->tone >= 0x258) {
        rf_write(0x51, (uint16_t)(0x9000 | tone_level));
        rf_write(0x07, (uint16_t)(((uint32_t)c->tone * 20649u + 5000u) / 10000u));
        rf_write(0x07, 0x21CD);
        rf_write(0x52, 0x0292);
    } else if (c->tone) {
        int upside = c->tone > 105;      /* an inverted code goes out as the plain one with the chip turning it over, as Baofeng does it */
        uint32_t w = dcs_word(upside ? c->tone - 105u : c->tone);
        rf_write(0x51, (uint16_t)((upside ? 0xA000 : 0x8000) | dcs_level));
        rf_write(0x07, 0x0AD7);
        rf_write(0x08, (uint16_t)(w & 0xFFF));
        rf_write(0x08, (uint16_t)(0x8000 | w >> 12));
    } else rf_write(0x51, 0x0000);
    rf_write(0x30, 0x0200);
    rf_write(0x30, TX_ON);
    rf_write(0x36, (uint16_t)(b << 8 | (level == 2 ? 0xD7 : 0xFF)));
    board_path_tx(c->tx < 30000000 ? PATH_VHF : PATH_UHF);
    board_lamp(1);
    return 1;
}

void rf_send_end(void)
{
    rf_write(0x36, PA_OFF);              /* the amplifier first, then its path, then the carrier */
    board_path(PATH_NONE);
    rf_write(0x30, 0x0000);
    rf_write(0x51, 0x0000);
    board_lamp(0);
}

/* ---- short messages ----
 * The same settings and steps as Baofeng's firmware uses for its own 16-byte data messages, so the chip at the other end, set
 * the same way, can read them: 1,200 bits a second, about a sixth of a second in all. */

static void mail_set(void)
{
    static const uint16_t set[][2] = { { 0x58, 0x00C1 }, { 0x70, 0x00E0 }, { 0x72, 0x3065 }, { 0x5C, 0x5665 }, { 0x5D, 0x0F00 } };
    for (int i = 0; i < 5; i++) rf_write((uint8_t)set[i][0], set[i][1]);
}
static void mail_wait(void) { rf_write(0x59, 0x4028); rf_write(0x59, 0x1028); }

void rf_mail_on(void)
{
    mail_set();
    mail_wait();
    rf_write(0x3F, 0x2000);
    rf_write(0x02, 0x0000);
}

int rf_mail_get(uint8_t *b)
{
    if (!(rf_read(0x0C) & 1)) return 0;
    for (int i = 0; i < 16; i += 2) { uint16_t v = rf_read(0x5F); b[i] = (uint8_t)(v >> 8); b[i + 1] = (uint8_t)v; }
    rf_write(0x02, 0x0000);
    int good = rf_read(0x0B) >> 4 & 1;
    mail_wait();
    return good;
}

void rf_mail_send(const uint8_t *b)
{
    mail_set();
    rf_write(0x3F, 0x8000);
    rf_write(0x59, 0x8028);
    rf_write(0x59, 0x0028);
    for (int i = 0; i < 16; i += 2) rf_write(0x5F, (uint16_t)(b[i] << 8 | b[i + 1]));
    rf_write(0x59, 0x0828);
}

int rf_mail_sent(void)
{
    if (!(rf_read(0x0C) & 1)) return 0;
    rf_write(0x02, 0x0000);
    return 1;
}

/* ---- weather warnings ----
 * The chip's data sheet lists a receiver for NOAA's SAME codes. Baofeng's firmware never uses it, so the values below join
 * the sheet's settings for it to the steps Baofeng uses for its own data messages. Not yet checked against a real warning. */

void rf_guard(uint32_t f)
{
    board_audio(0);
    rf_write(0x51, 0x0000);
    tune(f, 0);
    rf_write(0x47, 0x6140);              /* the sound runs inside the chip, where its level is measured; the speaker stays off */
}

int rf_signal(void) { return rf_read(0x0C) >> 1 & 1; }
int rf_level(void) { return rf_read(0x6F) & 127; }

void rf_data_on(int upside_down)
{
    uint16_t flip = upside_down ? 0x0400 : 0;
    rf_write(0x58, 0x03C5);              /* receiver on, in its NOAA SAME setting, most gain */
    rf_write(0x70, 0x00E0);
    rf_write(0x72, 0x1501);              /* 520.83 bits a second */
    rf_write(0x5A, 0xABAB);              /* begins on any two bytes of the run-up, whichever end the chip starts from */
    rf_write(0x5C, 0x5625);              /* no checksum */
    rf_write(0x5D, 0xFF00);              /* 256 bytes: more than the longest message */
    rf_write(0x5E, 0x3204);              /* tell me at every four words */
    rf_write(0x59, (uint16_t)(0x4020 | flip));
    rf_write(0x59, (uint16_t)(0x1020 | flip));
    rf_write(0x3F, 0x3001);              /* begun, four words, done */
    rf_write(0x02, 0x0000);
}

int rf_data(uint8_t *out)
{
    if (!(rf_read(0x0C) & 1)) return 0;
    rf_write(0x02, 0x0000);
    uint16_t why = rf_read(0x02);
    if (!(why & 0x3000)) return why & 1 ? -1 : 0;
    for (int i = 0; i < 4; i++) {
        uint16_t w = rf_read(0x5F);
        out[i * 2] = (uint8_t)(w >> 8);
        out[i * 2 + 1] = (uint8_t)w;
    }
    return 8;
}

void rf_data_off(void)
{
    rf_write(0x3F, 0x0000);
    rf_write(0x59, 0x0020);
    rf_write(0x58, 0x0000);
    rf_write(0x70, 0x0000);
    rf_write(0x5C, 0x5665);              /* as at the start */
    rf_write(0x5D, 0x0F00);
    rf_write(0x72, 0x3065);
}

void rf_tone(uint32_t hz)                /* as Baofeng's firmware makes its key beeps: no carrier, no amplifier */
{
    if (!hz) {
        board_audio(0);
        rf_write(0x47, 0x6040);
        rf_write(0x70, 0x0000);
        rf_write(0x30, 0x0000);
        return;
    }
    rf_write(0x71, (uint16_t)(hz * 103244u / 10000u));
    if (rf_read(0x30) == 0x0302) return;
    board_path(PATH_NONE);
    rf_write(0x70, 0xBC00);
    rf_write(0x30, 0x0000);
    rf_write(0x30, 0x0302);
    rf_write(0x47, 0x6340);
    board_audio(1);
}

#include "rf.h"
#include "board.h"

/* Start-up values, the ones Baofeng gives this chip on these boards. */
static const uint16_t start[][2] = {
    { 0x37, 0x1D0F }, { 0x13, 0x03BE }, { 0x12, 0x037B }, { 0x11, 0x027B }, { 0x10, 0x007A }, { 0x14, 0x0019 },
    { 0x49, 0x2A38 }, { 0x7B, 0x8420 }, { 0x19, 0x1041 }, { 0x2A, 0x4F18 },
    { 0x09, 0x006F }, { 0x09, 0x106B }, { 0x09, 0x2067 }, { 0x09, 0x3062 }, { 0x09, 0x4050 }, { 0x09, 0x5047 },
    { 0x09, 0x603A }, { 0x09, 0x702C }, { 0x09, 0x8041 }, { 0x09, 0x9037 }, { 0x09, 0xA025 }, { 0x09, 0xB017 },
    { 0x09, 0xC0E4 }, { 0x09, 0xD0CB }, { 0x09, 0xE0B5 }, { 0x09, 0xF09F },
    { 0x21, 0x06D8 }, { 0x5C, 0x5665 }, { 0x5D, 0x0F00 }, { 0x72, 0x3065 }, { 0x74, 0xFA02 }, { 0x44, 0x8F88 }, { 0x45, 0x3201 },
    { 0x7D, 0xE952 }, { 0x48, 0xB3BF }, { 0x1F, 0x5454 }, { 0x3E, 0xA037 }, { 0x77, 0x88EF }, { 0x4F, 0x3732 }, { 0x26, 0x13A0 },
};

#define RX_ON 0xBFF1                     /* receiver on; every transmit bit (1, 2, 3) is zero */
#define TX_ON 0xC1FE

static uint8_t squelch = 3;

void rf_squelch(int level) { squelch = (uint8_t)level; }

/* ---- the factory's own values for this one radio, from 0xF000 in the memory chip ---- */

static uint8_t power[3][64];             /* high, middle, low: four rows of 16, UHF, VHF, 200, 350 */
static uint8_t trim = 8, mic = 13, tone_level = 63, dcs_level = 52, calibrated;

void rf_calibrate(void)
{
    uint8_t b[16];
    for (int i = 0; i < 3; i++) nor_read(0xF000 + (uint32_t)i * 64, power[i], 64);
    nor_read(0xF210, b, 16);
    calibrated = power[0][0] != 0xFF && power[0][0];
    if (!calibrated) return;
    mic = b[0] & 31;
    tone_level = b[1] & 127;
    dcs_level = b[2] & 127;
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
    rf_write(0x40, (uint16_t)((rf_read(0x40) & 0xF000) | 0x04E0));
    rf_write(0x7D, (uint16_t)(0xE940 | mic));
    rf_write(0x36, 0x0000);              /* power amplifier bias: none */
    rf_write(0x47, 0x6040);              /* sound off */
}

static void tune(uint32_t f, int narrow)
{
    board_path(f < 30000000 ? PATH_VHF : PATH_UHF);
    rf_write(0x30, 0x0000);
    rf_write(0x37, 0x1F0F);
    f = trimmed(f);
    rf_write(0x38, (uint16_t)f);
    rf_write(0x39, (uint16_t)(f >> 16));
    rf_write(0x43, narrow ? 0x4048 : 0x3028);
    uint16_t open = (uint16_t)(squelch ? 0x73 + squelch * 2 : 1);
    rf_write(0x78, (uint16_t)(open << 8 | (open - 1)));
    rf_write(0x30, 0x0200);
    rf_write(0x30, RX_ON);
}

void rf_tune_raw(uint32_t f) { tune(f, 1); }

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

int rf_strength(void) { return rf_read(0x67) & 0x1FF; }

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
    rf_write(0x48, 0xB3A8);
    rf_write(0x47, c->flags & CH_AM ? 0x6740 : 0x6140);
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
    rf_write(0x36, 0x0000);
    rf_write(0x37, 0x1D0F);
    rf_write(0x30, 0x0000);
    rf_write(0x38, (uint16_t)f);
    rf_write(0x39, (uint16_t)(f >> 16));
    rf_write(0x43, c->flags & CH_NARROW ? 0x4048 : 0x3028);
    if (c->tone >= 0x258) {
        rf_write(0x51, (uint16_t)(0x9000 | tone_level));
        rf_write(0x07, (uint16_t)(((uint32_t)c->tone * 20649u + 5000u) / 10000u));
        rf_write(0x07, 0x21CD);
        rf_write(0x52, 0x0292);
    } else if (c->tone) {
        uint32_t w = dcs_word(c->tone);
        rf_write(0x51, (uint16_t)(0x8000 | dcs_level));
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
    rf_write(0x36, 0x0000);              /* the amplifier first, then its path, then the carrier */
    board_path(PATH_NONE);
    rf_write(0x30, 0x0000);
    rf_write(0x51, 0x0000);
    board_lamp(0);
}

/* A simulated radio: runs the real Kraken image one Thumb instruction at a time on either board,
 * with a screen, a BK4819-style radio chip, the memory chip, the keys and the power switch wired to
 * the pins Baofeng's firmware uses. It stops at once if it transmits without the talk key held, on a
 * listen-only frequency or through the wrong path, if the calibration would be written, or if a part of the processor is touched that should not be.
 *
 *   radio IMAGE.bin m0|m4|other MEMORY.bin SCENARIO OUT_PREFIX
 *
 * Scenario lines (times in ms):  sig FREQ_10HZ LEVEL TONE T0 T1    key CODE T0 T1    ptt T0 T1
 *   send T FREQ_10HZ TONE POWER_WORD (0 0 0 = not transmitting)    pc FILE_IN FILE_OUT    save FILE
 *   gps T SECONDS_OF_DAY DDMMYY SATS MOVING (UTC; date 0 = no fix)
 *   same FREQ_10HZ T UPSIDE_DOWN TEXT (a NOAA warning: three bursts, the tone, then speech)    atlas FILE
 *   beacon T0 T1 (it may send where you are by itself then)    mail T FREQ_10HZ FILE (16 bytes from another radio; what this one sends goes to PREFIXmail_N.bin)
 *   fm FREQ_100KHZ (a broadcast station)    what the speaker plays from it is heard as that number
 *   off T    update T    shot T NAME    hear T FREQ_10HZ (0 = silence)    end T
 */
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int MHZ = 48, k5, u22;             /* k5: the Baofeng UV-K5 Plus; u22 with it: the UV-22, whose pins differ */
static int nor_cs = 8;
#define TIM3_AT 0x40000400u
static uint8_t flash[128 * 1024], ram[24 * 1024], nor[1 << 21];
static uint32_t R[16], N, Z, C, V, cpuid;
static int m0, unknown;
static uint64_t steps;
static uint32_t reg[6][16], rcc[16], afio[4], low_sp = 0xFFFFFFFF, out_pins[6], tick_on;
static const char *prefix;
static double now(void) { return (double)steps / (MHZ * 1000.0); }

typedef struct { char k; double a, b; uint32_t x, y, z; char name[40]; int done; } ev_t;
static ev_t ev[400];
static int nev, failed;
static const char *save_to;
static int save_all;
static double keyed_at;

static void die(const char *m, uint32_t a)
{
    fprintf(stderr, "STOPPED: %s (0x%08x) at pc 0x%08x, %.1f ms\n", m, a, R[15], now());
    exit(1);
}
static int on(char k, uint32_t *x)
{
    for (int i = 0; i < nev; i++) if (ev[i].k == k && now() >= ev[i].a && now() < ev[i].b) { if (x) *x = ev[i].x; return 1; }
    return 0;
}

/* ---- the pins that differ ---- */
#define PIN(p, n) ((p) * 16 + (n))
#define NEW (m0 && !k5)                   /* the M0 board's serial port and converter; the K5 Plus has its ports but the M4's others */
enum { A, B, CC, D, F = 5 };
static int wr_pin, vhf, uhf, tx1, tx2, sel, sw, row0, spk, torch, rf_cs, rf_ck, rf_io, hold;
static uint32_t ram_low = 0x20001010, ram_top = 0x200057F0;
static int lvl(int p) { return (int)(out_pins[p >> 4] >> (p & 15) & 1); }

/* ---- screen ---- */
static uint16_t fb[128][160];
static uint32_t tim3[16], copier[16];
static int lamp(void);
static int cmd_, nd, x0, x1, y0_, y1_, px, py, half, lit;
static void shot(const char *name)
{
    char n[300];
    snprintf(n, sizeof n, "%s%s.ppm", prefix, name);
    FILE *f = fopen(n, "wb");
    fprintf(f, "P6 160 128 255\n");
    for (int i = 0; i < 160 * 128; i++) {
        uint16_t c = fb[i / 160][i % 160];
        fputc((c >> 11) * 255 / 31, f); fputc((c >> 5 & 63) * 255 / 63, f); fputc((c & 31) * 255 / 31, f);
    }
    fclose(f);
}
static void lcd_byte(int dc, uint8_t b)
{
    if (!dc) {
        cmd_ = b; nd = 0;
        if (b == 0x29) lit = 1;
        if (b == 0x2C) { px = x0; py = y0_; half = -1; }
        return;
    }
    if (cmd_ == 0x2A) { if (nd == 1) x0 = b; if (nd == 3) x1 = b; }
    else if (cmd_ == 0x2B) { if (nd == 1) y0_ = b; if (nd == 3) y1_ = b; }
    else if (cmd_ == 0x36 && b != (u22 ? 0xA0 : 0x60)) die("screen turned the wrong way", b);
    else if (cmd_ == 0x3A && b != 0x05) die("wrong color depth", b);
    else if (cmd_ == 0x2C) {
        if (half < 0) { half = b; return; }
        if (px > 159 || py > 127) die("drew off the screen", (uint32_t)(py << 16 | px));
        fb[py][px] = (uint16_t)(half << 8 | b);
        half = -1;
        if (++px > x1) { px = x0; if (++py > y1_) py = y0_; }
    }
    nd++;
}

/* ---- radio chip ---- */
static uint16_t rf[128], rf_out;
static int amp(void) { return rf[0x36] != 0 && !(k5 && rf[0x36] == 0x7F); }      /* on the K5 Plus 0x7F is off */
static uint32_t rf_in;
static int rf_n, dcs_lo, dcs_hi;
static double tuned, listening;
static uint32_t tuned_to(void) { return (uint32_t)rf[0x39] << 16 | rf[0x38]; }
static ev_t *heard(void)
{
    uint32_t f = tuned_to();
    ev_t *b = 0;
    if (rf[0x30] != 0xBFF1 || lvl(f < 30000000 ? vhf : uhf) != 1 || lvl(f < 30000000 ? uhf : vhf) != 0) return 0;
    for (int i = 0; i < nev; i++) {
        long d = (long)ev[i].x - (long)f;
        if (ev[i].k == 's' && now() >= ev[i].a && now() < ev[i].b && d < 800 && d > -800 && (!b || ev[i].y > b->y)) b = &ev[i];
    }
    return b;
}
extern uint32_t dcs_word(unsigned);

/* ---- short messages, as Baofeng's firmware sends and takes them ---- */
static struct { double armed, from, out; uint16_t w[16]; int n, got, ready; uint8_t in[16]; } post;
static int mail_set(void) { return rf[0x58] == 0x00C1 && rf[0x70] == 0x00E0 && rf[0x72] == 0x3065 && rf[0x5C] == 0x5665 && rf[0x5D] == 0x0F00; }
static void mail_written(int r, uint16_t v)               /* registers 0x59 and 0x5F */
{
    if (r == 0x5F) { if (rf[0x59] != 0x0028 || post.n > 7) die("message written at the wrong time", v); post.w[post.n++] = v; return; }
    if (v == 0x8028) post.n = 0;
    if (v == 0x1028) { post.armed = now(); post.got = post.ready = 0; }
    if (v == 0x0828) {
        static int k;
        char n[300];
        if (rf[0x30] != 0xC1FE || !mail_set() || post.n != 8 || !(rf[0x3F] & 0x8000)) die("message sent wrong", v);
        snprintf(n, sizeof n, "%smail_%d.bin", prefix, k++);
        FILE *f = fopen(n, "wb");
        for (int i = 0; i < 8; i++) { fputc(post.w[i] >> 8, f); fputc(post.w[i] & 255, f); }
        fclose(f);
        printf("  message on the air at %.0f ms, after %.0f ms of carrier, on %u\n", now(), now() - keyed_at, tuned_to());
        post.out = now();
    }
}
static int mail_due(void)                                 /* has a whole message come in, or gone out? */
{
    if (post.out && now() > post.out + 170) return 1;
    for (int i = 0; i < nev; i++) {
        ev_t *e = &ev[i];
        if (e->k != 'm' || e->done || now() < e->a + 170) continue;
        long d = (long)e->x - (long)tuned_to();
        e->done = 1;
        if (rf[0x30] != 0xBFF1 || d > 200 || d < -200 || !mail_set() || rf[0x59] != 0x1028 || post.armed > e->a || tuned > e->a) { printf("  the message at %.0f was missed\n", e->a); failed = 1; continue; }
        FILE *f = fopen(e->name, "rb");
        if (!f || fread(post.in, 1, 16, f) != 16) die("no message file", 0);
        fclose(f);
        post.ready = 1;
        post.got = 0;
    }
    return post.ready;
}

/* ---- the broadcast chip: an RDA5807 on two wires ---- */
static int fm_ck, fm_io, fm_n, fm_byte, fm_dir, fm_bit, fm_at = 0;
static uint16_t fm_reg[16];
static double fm_seek_at;
static double fm_fed = -1;               /* since when it has had power (UV-17: only while the sound switch is on its side) */
static int fm_asleep(void) { return !k5 && (fm_fed < 0 || now() - fm_fed < 300); }
static int fm_out = 1, fm_id, fm_skips, fm_count;      /* fm_skips: it misses every so many bytes */
static int fm_stations[12], fm_stations_n;
static uint32_t fm_status(void)
{
    int st = 0, done = fm_seek_at && now() > fm_seek_at + 300;
    if (done && (fm_reg[2] & 0x100)) {
        int best = 0;
        for (int i = 0; i < fm_stations_n; i++) if (fm_stations[i] > fm_at && (!best || fm_stations[i] < best)) best = fm_stations[i];
        for (int i = 0; i < fm_stations_n && !best; i++) best = fm_stations[i];
        fm_at = best;
        fm_reg[2] &= (uint16_t)~0x100;
    }
    for (int i = 0; i < fm_stations_n; i++) st |= fm_stations[i] == fm_at;
    if (!st) for (int i = 0; i < fm_stations_n; i++) if (abs(fm_stations[i] - fm_at) < 3) return (done || !(fm_reg[2] & 0x100) ? 0x40000000u : 0) | (uint32_t)(fm_at - 760) << 16 | (uint32_t)(abs(fm_stations[i] - fm_at) == 1 ? 38 : 22) << 9 | 1u << 8;      /* next to one it is heard too, weaker */
    return (uint32_t)(done || !(fm_reg[2] & 0x100) ? 0x4000 : 0) << 16 | (uint32_t)(fm_at ? fm_at - 760 : 0) << 16 | (uint32_t)(st ? 50 : 8) << 9 | (uint32_t)st << 8;
}
static void fm_put(int i, int v)
{
    int r = 2 + i / 2;
    fm_reg[r] = (uint16_t)(i & 1 ? (fm_reg[r] & 0xFF00) | v : (fm_reg[r] & 0xFF) | v << 8);
    if (i == 1 && (fm_reg[2] & 2)) { memset(fm_reg, 0, sizeof fm_reg); fm_at = 0; }      /* reset */
    if (i == 1 && (fm_reg[2] & 0x100)) fm_seek_at = now();
    if (i == 3) { if ((fm_reg[3] & 0x3F) != 0x18) die("broadcast chip set to another band", fm_reg[3]); fm_at = (fm_reg[3] >> 6) + 760; fm_seek_at = 0; }
}
static void fm_wire(int ck, int d, int was_ck, int was_d, int mine)        /* mine: this processor drives the data wire */
{
    if (ck && was_ck && d != was_d && mine) { if (!d) { fm_n = fm_byte = 0; fm_bit = -1; fm_dir = 0; fm_out = 1; } else fm_n = -1; return; }
    if (fm_n < 0 || ck == was_ck) return;
    static uint32_t s;
    if (ck) {
        if (fm_bit < 8 && (!fm_dir || !fm_n)) fm_byte = fm_byte << 1 | (mine ? d : 1);
        if (fm_bit == 8 && fm_dir && fm_n && mine && d) fm_dir = 2;
    } else {
        if (++fm_bit == 8) {
            if (fm_asleep()) { fm_n = -1; return; }
            if (!fm_n) { fm_dir = fm_byte & 1; if ((fm_byte & 0xFC) != 0x20) { fm_n = -1; return; } fm_id = fm_byte >> 1 & 1; s = fm_id ? 0x58040000u : fm_status(); fm_out = 0; }
            else if (!fm_dir) { if (fm_skips && ++fm_count % fm_skips == 0) { fm_n = -1; return; } if (!fm_id) fm_put(fm_n - 1, fm_byte & 255); fm_out = 0; }
            else fm_out = 1;
        } else if (fm_bit == 9) { fm_bit = 0; fm_byte = 0; fm_n++; fm_out = 1; }
        if (fm_dir == 1 && fm_n && fm_bit < 8) { fm_out = (int)(s >> 31); s <<= 1; }
    }
}

/* ---- NOAA's warning codes ---- */
#define BAUD 520.83
static char same_text[4][300];
static struct { double armed; int synced, out, told, flags; long bit; ev_t *e; int burst; } fsk;
static double burst_ms(ev_t *e) { return (double)(16 + strlen(same_text[e->y])) * 8 * 1000 / BAUD; }
static int same_bit(ev_t *e, long i)     /* low bit of each letter first, after sixteen 0xABs */
{
    long n = (long)strlen(same_text[e->y]);
    int c = i < 128 ? 0xAB : i / 8 - 16 < n ? same_text[e->y][i / 8 - 16] : (int)((i / 8 * 1103515245 + 12345) >> 7 & 255);
    return c >> (i & 7) & 1;
}
static ev_t *noaa(void)
{
    uint32_t f = tuned_to();
    if (rf[0x30] != 0xBFF1) return 0;
    ev_t *e = 0;
    for (int i = 0; i < nev; i++) { long d = (long)ev[i].x - (long)f; if (ev[i].k == 'w' && (!e || now() >= ev[i].a - 5000) && d < 200 && d > -200) e = &ev[i]; }
    return e;
}
static int same_now(ev_t *e, int *burst, long *bit)       /* 1 in a burst, 2 in the tone, 3 silence, 0 speech */
{
    double t = now() - e->a, l = burst_ms(e);
    if (t < -400) return 0;
    for (int k = 0; k < 3; k++) { double s = t - k * (l + 1000); if (s >= 0 && s < l) { *burst = k; *bit = (long)(s * BAUD / 1000); return 1; } }
    t -= 3 * (l + 1000) + 500;
    return t < 0 ? 3 : t < 9000 ? 2 : t < 10000 ? 3 : 0;
}
static void fsk_run(void)
{
    int k; long b;
    ev_t *e = noaa();
    if (!(rf[0x58] & 1) || !(rf[0x59] & 0x1000) || !e || rf[0x72] != 0x1501 || (rf[0x58] & 0x1C0E) != 4) return;
    if (!fsk.synced) {
        if (same_now(e, &k, &b) != 1 || (int)(rf[0x59] >> 10 & 1) != (int)e->z) return;
        long from = (long)ceil((fsk.armed - e->a - k * (burst_ms(e) + 1000)) * BAUD / 1000);
        if (from < 0) from = 0;
        for (long i = from; i + 16 <= b; i++) {
            int ok = 1;
            for (int j = 0; j < 16 && ok; j++) ok = same_bit(e, i + j) == (rf[0x5A] >> (15 - j) & 1);
            if (ok) { fsk.synced = 1; fsk.e = e; fsk.burst = k; fsk.bit = i + 16; fsk.flags |= 1; return; }
        }
        return;
    }
    b = (long)((now() - fsk.e->a - fsk.burst * (burst_ms(fsk.e) + 1000)) * BAUD / 1000);
    while (fsk.told < 128 && fsk.bit + (fsk.told + 4) * 16 <= b) { fsk.told += 4; fsk.flags |= 0x1000; }
}
static uint16_t fsk_word(void)
{
    uint16_t v = 0;
    if (fsk.out >= fsk.told) die("read an empty data buffer", 0);
    if (fsk.told - fsk.out > 8) die("data buffer overflowed", 0);
    for (int j = 0; j < 16; j++) v = (uint16_t)(v << 1 | same_bit(fsk.e, fsk.bit + fsk.out * 16 + j));
    fsk.out++;
    return v;
}
static int level(void)                   /* of the sound: speech wanders, data and tones don't */
{
    int k; long b;
    ev_t *e = noaa();
    if (!e) return 40 + (int)(steps / 977 % 9);
    k = same_now(e, &k, &b);
    if (k == 1 || k == 2) return 78 + (int)(steps / 3001 % 3);
    if (k == 3) return 12;
    return 40 + (int)((steps / 288000 * 7919) % 37);
}
static int uhf_hiss = 73, want_tunes, tunes;
static double lazy;                                       /* ms the squelch takes to open for a weak signal */
static uint16_t rf_value(int r)
{
    ev_t *e = heard();
    int s = e && now() - tuned > 4 ? (int)e->y : (tuned_to() < 30000000 ? 98 : uhf_hiss) + (int)(steps / 977 % (uhf_hiss > 73 ? 4 : 7));      /* noise reads lower on UHF, as the factory's table says */
    fsk_run();
    if (r == 0x6F) return (uint16_t)level();
    if (r == 0x5F && rf[0x72] == 0x3065) { if (!post.ready || post.got > 7) die("read a message that isn't there", 0); int i = post.got++; return (uint16_t)(post.in[i * 2] << 8 | post.in[i * 2 + 1]); }
    if (r == 0x0B) return post.ready ? 0x10 : 0;
    if (r == 0x5F) return fsk_word();
    if (r == 0x02) { int f = fsk.flags; fsk.flags = 0; return (uint16_t)f; }
    if (noaa()) s = 170;
    if (r == 0x67) return (uint16_t)s;
    if (r == 0x0C) {
        uint16_t v = (fsk.flags & rf[0x3F]) != 0 || ((rf[0x3F] & 0xA000) && rf[0x72] == 0x3065 && mail_due());
        if (now() - tuned > (s < (rf[0x78] >> 8) + 12 && lazy ? lazy : 8) && s >= rf[0x78] >> 8) v |= 2;
        if ((v & 2) && e && e->z >= 600 && (rf[0x51] & 0x9000) == 0x9000 && now() - listening > 120 && now() - e->a > 120) {
            double hz = rf[0x07] / 20.6488 * 10, want = e->z;
            if (hz > want * 0.995 && hz < want * 1.005) v |= 1 << 10;
        }
        if ((v & 2) && e && e->z && e->z < 600 && (rf[0x51] & 0x9000) == 0x8000 && rf[0x07] == 0xAD7 && now() - listening > 150 && now() - e->a > 150) {
            uint32_t w = dcs_word(e->z);
            if (dcs_lo == (int)(w & 0xFFF) && dcs_hi == (int)(w >> 12)) v |= 1 << 14;
        }
        return v;
    }
    return rf[r];
}
static void paths_ok(int p)
{
    if ((lvl(tx1) || lvl(tx2)) && (rf[0x30] != 0xC1FE || lvl(vhf) || lvl(uhf) || lvl(tx1) == lvl(tx2))) die("transmit path on at the wrong time", (uint32_t)p);
    if (lvl(vhf) && lvl(uhf)) die("both receive paths on together", (uint32_t)p);
}
static void rf_set(int r, uint16_t v)
{
    if (k5 && r == 0x33) {                                /* the paths hang on the chip's own pins 3 to 6; a 1 in the high byte makes a pin an input */
        if (v & (u22 ? 0x3C00 : 0x7800)) die("a path's pin is not an output", v);
        if (u22) out_pins[4] = 1u << 5 | 1u << 6 | (v >> 5 & 1) | (v >> 3 & 1) << 2 | (v >> 2 & 1) << 3 | (v >> 4 & 1) << 7;
        else
        out_pins[4] = 1u << 5 | (v >> 5 & 1) | (v >> 6 & 1) << 1 | (v >> 3 & 1) << 2 | (v >> 4 & 1) << 3;
        paths_ok(4);
    }
    if ((r == 0x59 || r == 0x5F) && rf[0x72] == 0x3065 && rf[0x58] == 0x00C1) mail_written(r, v);
    if (r == 0x02) post.out = 0;
    if (r == 0x59) { memset(&fsk, 0, sizeof fsk); fsk.armed = now(); }
    if (r == 0x30 && v == 0x0302) { if (lvl(vhf) || lvl(uhf) || amp()) die("made a tone with a radio path on", v); }
    else if (r == 0x30 && (v & 0xE)) {
        uint32_t f = tuned_to();
        if (v != 0xC1FE) die("unknown transmit mode", v);
        if (!on('p', 0) && !on('b', 0)) die("transmitted without the talk key", v);
        if (amp()) die("keyed with the amplifier already on", rf[0x36]);
        if (lvl(vhf) || lvl(uhf)) die("keyed with a receive path on", v);
        if (f >= 16238000 && f <= 16257000) die("transmitted on NOAA weather", f);
        if (f < 13600000 - 900 || (f > 17400000 && f < 22000000 - 900) || (f > 26000000 && f < 40000000 - 900) || f > 48000000) die("transmitted outside the bands", f);
        keyed_at = now();
    }
    if (r == 0x36 && v && !(k5 && v == 0x7F) && rf[0x30] != 0xC1FE) die("amplifier on without a carrier", v);
    if (r == 0x30 && v != 0xC1FE && amp()) die("carrier off before the amplifier", v);
    if (rf[0x30] == 0xC1FE && (r == 0x38 || r == 0x39)) die("changed frequency while transmitting", v);
    if ((r == 0x30 && v == 0xBFF1)) { tuned = listening = now(); tunes++; }
    if (r == 0x08) { if (v & 0x8000) dcs_hi = v & 0xFFF; else dcs_lo = v & 0xFFF; }
    rf[r] = v;
}
static void rf_clock(int up)
{
    if (up) {
        rf_in = rf_in << 1 | (uint32_t)lvl(rf_io);
        rf_n++;
        if (rf_n == 8 && (rf_in & 0x80)) rf_out = rf_value(rf_in & 0x7F);
        if (rf_n == 24 && !(rf_in >> 16 & 0x80)) rf_set(rf_in >> 16 & 0x7F, (uint16_t)rf_in);
    } else if (rf_n > 8) rf_out = (uint16_t)(rf_out << 1);
}
static uint32_t audio(void)              /* what the speaker is playing, or 0 */
{
    ev_t *e = heard();
    int fm_plays = lvl(spk) && (fm_reg[2] & 0x4001) == 0x4001 && (k5 || (!lvl(sel) && !fm_asleep())) && (k5 ? !(rf[0x47] & 0x0F00) : 1);
    if (fm_plays) return (uint32_t)fm_at;
    if (k5 && lvl(spk) && (fm_reg[2] & 0x4001) == 0x4001) return 999;      /* both at once */
    if (lvl(spk) && lvl(sel) && rf[0x30] == 0x0302 && rf[0x47] == 0x6340 && (rf[0x70] & 0x8000)) return 2;      /* a tone */
    if (!e) e = noaa();
    if (!lvl(spk) || !lvl(sel)) return 0;
    if ((rf[0x47] & 0x0F00) == 0) return 0;
    return e ? e->x : 1;                 /* 1 = noise */
}

/* ---- memory chip ---- */
static int nn, ncmd, nbit, wel, erases;
static double busy_until;
static uint8_t page[256];
static int pagen;
static uint32_t naddr, nin;
static void nor_clock(int up)
{
    if (up) {
        nin = nin << 1 | (uint32_t)lvl(PIN(A, 7));
        if (++nn % 8) return;
        int byte = nn / 8;
        if (byte == 1) {
            ncmd = nin & 255;
            if (ncmd != 0xAB && ncmd != 3 && ncmd != 0xB9 && ncmd != 0x9F && ncmd != 5 && ncmd != 6 && ncmd != 2 && ncmd != 0x20) die("unknown memory chip command", (uint32_t)ncmd);
            if (now() < busy_until && ncmd != 5 && ncmd != 0xAB) die("used the memory chip while it was busy", (uint32_t)ncmd);
            if (ncmd == 6) wel = 1;
            pagen = 0;
        } else if (byte <= 4) naddr = naddr << 8 | (nin & 255);
        else if (ncmd == 2) { if (pagen < 256) page[pagen] = (uint8_t)nin; pagen++; }
        else naddr++;
    } else if (ncmd == 5 && nn >= 8) nbit = nn % 8 == 7 && now() < busy_until;
    else if (ncmd == 0x9F && nn >= 8) nbit = (nn < 32 ? "\x20\x40\x15"[nn / 8 - 1] : 0) >> (7 - nn % 8) & 1;
    else if (nn >= 32) nbit = nor[naddr & 0x1FFFFF] >> (7 - nn % 8) & 1;
}

/* ---- ports ---- */
static int key_low(int bit)              /* is this column of port B held down? */
{
    static const uint8_t t0[20] = { 255, 1, 0, 255, 9, 13, 17, 5, 8, 12, 16, 2, 7, 11, 15, 4, 6, 10, 14, 3 };
    uint32_t k;
    if (!on('k', &k)) return 0;
    for (int i = 0; i < 20; i++)
        if (t0[i] == k && 5 - i % 4 == bit) {
            if (i < 4) return 1;
            return !(out_pins[B] >> (row0 + 3 - (i / 4 - 1)) & 1);
        }
    return 0;
}
static int is_output(int p, int i);
static int fm_level(void);
static uint32_t inputs(int p)
{
    uint32_t v = out_pins[p];
    if (u22) {
        static const uint8_t t[20] = { 255, 0, 255, 1, 6, 10, 3, 14, 7, 11, 4, 15, 8, 12, 2, 16, 9, 13, 5, 17 }, col[5] = { 99, 0, 4, 10, 11 };
        uint32_t q = 99;
        int down = 0;
        on('k', &q);
        for (int i = 0; i < 20; i++) if (t[i] == q && (i < 4 || (!(out_pins[B] >> col[i / 4] & 1) && is_output(B, col[i / 4])))) down |= 1 << i % 4;
        if (p == A) {
            int a = 1, b = 1;                             /* the channel knob: both contacts change at each click, 2 ms apart */
            for (int i = 0; i < nev; i++) if (ev[i].k == 'T' && now() >= ev[i].a) {
                int n = (int)((now() - ev[i].a) / 15), most = (int)ev[i].x;
                double in = now() - ev[i].a - n * 15;
                for (int j = 0; j <= n && j < most; j++) { int lead = j < n || in > 0, lag = j < n || in > 2; if (!ev[i].y) { int z = lead; lead = lag; lag = z; } a ^= lead; b ^= lag; }
            }
            v = (v & ~(1u << 10 | 1u << 8 | 1u << 15)) | (on('p', 0) ? 0 : 1u << 10) | (uint32_t)a << 8 | (uint32_t)b << 15;
        }
        if (p == B) {
            v = (v & ~(1u << 14)) | (down & 8 ? 0 : 1u << 14);
            if (!lvl(rf_cs) && rf_n >= 8 && (rf_in >> (rf_n > 8 ? rf_n - 8 : 0) & 0x80)) v = (v & ~64u) | (uint32_t)(rf_out >> 15 & 1) << 6;
            else if (lvl(rf_cs) && !is_output(B, 6)) v = (v & ~64u) | (uint32_t)fm_level() << 6;
        }
        if (p == CC) v = (v & ~(3u << 13)) | (down & 1 ? 0 : 1u << 13) | (down & 2 ? 0 : 1u << 14);
        if (p == F) v = (v & ~64u) | (down & 4 ? 0 : 64);
        return v;
    }
    if (k5) {
        static const uint8_t t[20] = { 18, 19, 20, 1, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 3, 4, 2, 5 };
        uint32_t q = 99;
        on('k', &q);
        if (p == A) {
            v = (v & ~(1u << 10 | 1u << 15)) | (on('p', 0) ? 0 : 1u << 10) | (q == 0 ? 0 : 1u << 15);
            if (!lvl(rf_cs) && rf_n >= 8 && (rf_in >> (rf_n > 8 ? rf_n - 8 : 0) & 0x80)) v = (v & ~8u) | (uint32_t)(rf_out >> 15 & 1) << 3;
            else if (lvl(rf_cs) && !is_output(A, 3)) v = (v & ~8u) | (uint32_t)fm_level() << 3;
        }
        if (p == B) {
            v = (v | 0x78) & ~1u;
            if (on('o', 0)) v |= 1;
            for (int i = 0; i < 20; i++) if (t[i] == q && (i < 4 || !(out_pins[B] >> (7 + i / 4) & 1))) v &= ~(8u << i % 4);
        }
        return v;
    }
    if (p == B) for (int b = 2; b < 6; b++) v = (v & ~(1u << b)) | (key_low(b) ? 0 : 1u << b);
    if (p == A) {
        v = (v & ~(1u << 10 | 1u << 6)) | (on('p', 0) ? 0 : 1u << 10) | (uint32_t)nbit << 6;
    }
    if (p == CC) {
        if (!is_output(CC, 7)) v = (v & ~0x80u) | (uint32_t)fm_level() << 7;
        v = (v & ~(1u << (sw & 15))) | (on('o', 0) ? 1u << (sw & 15) : 0);
        if (!lvl(PIN(B, 0)) && rf_n >= 8 && (rf_in >> (rf_n > 8 ? rf_n - 8 : 0) & 0x80)) v = (v & ~16u) | (rf_out >> 15 & 1) << 4;
    }
    return v;
}
static int is_output(int p, int i);
static int fm_level(void) { return fm_n >= 0 ? fm_out : 1; }
static int is_output(int p, int i)
{
    if (m0) return (reg[p][0] >> (i * 2) & 3) == 1;
    return (reg[p][i / 8] >> ((i & 7) * 4) & 15) == 3;
}
static void drive(int p, uint32_t set, uint32_t clr)
{
    uint32_t was = out_pins[p], is = (was & ~clr) | set, up = is & ~was, down = was & ~is;
    out_pins[p] = is;
    if (p == fm_ck >> 4 || p == fm_io >> 4) {
        int c0 = p == fm_ck >> 4 ? (int)(was >> (fm_ck & 15) & 1) : lvl(fm_ck), d0 = p == fm_io >> 4 ? (int)(was >> (fm_io & 15) & 1) : lvl(fm_io);
        if (!k5 || lvl(rf_cs)) fm_wire(lvl(fm_ck), lvl(fm_io), c0, d0, is_output(fm_io >> 4, fm_io & 15));
    }
    if (!k5 && p == sel >> 4) {
        if (lvl(sel) || !is_output(sel >> 4, sel & 15)) { fm_fed = -1; memset(fm_reg, 0, sizeof fm_reg); fm_at = 0; }
        else if (fm_fed < 0) fm_fed = now();
    }
    paths_ok(p);
    if (!k5 && p == wr_pin >> 4 && (up >> (wr_pin & 15) & 1) && !lvl(PIN(CC, 10)) && is_output(CC, 10)) {
        for (int i = 8; i < 16; i++) if (!is_output(B, i)) die("screen data pin is not an output", (uint32_t)i);
        if (!is_output(wr_pin >> 4, wr_pin & 15) || !is_output(CC, 10) || !is_output(CC, 12)) die("screen control pin is not an output", 0);
        if (!lvl(PIN(CC, 11))) die("screen written while in reset", 0);
        lcd_byte(lvl(PIN(CC, 12)), (uint8_t)(out_pins[B] >> 8));
    }
    if (p == rf_cs >> 4 && (down >> (rf_cs & 15) & 1)) { rf_n = 0; rf_in = 0; }
    if (p == rf_cs >> 4 && (up >> (rf_cs & 15) & 1) && rf_n && rf_n != 24) die("cut a radio chip message short", (uint32_t)rf_n);
    if (p == rf_ck >> 4 && !lvl(rf_cs)) {
        if (!k5 && !lvl(PIN(CC, 10)) && is_output(CC, 10) && is_output(B, 0)) die("screen and radio chip selected together", 0);
        if (up >> (rf_ck & 15) & 1) rf_clock(1);
        if (down >> (rf_ck & 15) & 1) rf_clock(0);
    }
    if (p == A && (up >> nor_cs & 1) && (ncmd == 2 || ncmd == 0x20) && nn >= 32) {
        uint32_t a = naddr & 0xFFFFFF;
        if (!wel) die("memory chip change without permission", a);
        if ((a >= 0xB000 && a < 0xC000) || (a >= 0x8000 && a < 0xA000) || (a >= 0xE000 && a < 0x14C000) || a >= 0x1FF000 || (k5 && a >= 0xC000 && a < 0xE000)) die("changed memory it must not touch", a);
        if (ncmd == 0x20) { memset(nor + (a & ~0xFFFu), 0xFF, 4096); erases++; busy_until = now() + 60; }
        else {
            if (pagen > 256 || (a & 255) + (uint32_t)pagen > 256) die("memory page overrun", a);
            for (int i = 0; i < pagen; i++) nor[a + (uint32_t)i] &= page[i];
            busy_until = now() + 0.7;
        }
        wel = 0;
        ncmd = 0;
    }
    if (p == A && (down >> nor_cs & 1)) { nn = 0; naddr = 0; ncmd = 0; }
    if (!k5 && p == A && !lvl(PIN(A, 8))) {
        if (up >> 5 & 1) nor_clock(1);
        if (down >> 5 & 1) nor_clock(0);
    }
}
static int port_of(uint32_t a, uint32_t *off)
{
    static const uint32_t b4[6] = { 0x40010800, 0x40010C00, 0x40011000, 0x40011400, 0, 0x40011C00 };
    for (int p = 0; p < 6; p++) {
        uint32_t b = m0 ? 0x48000000u + 0x400u * (uint32_t)p : b4[p];
        if (b && p != 4 && a >= b && a < b + 0x40) { *off = a - b; return p; }
    }
    return -1;
}

/* ---- the cable ---- */
static int cable_n, dog;
static double fed;
static FILE *tx_file;
static uint8_t host[1 << 21];
static long host_n, host_at, sent, host_gap = 6;
#define BYTE_MS 0.0868
static double tx_ready;
static int pc_byte(void)                 /* the PC sends, waiting for an answer after each 68-byte write when the gap is negative */
{
    static long mark = -1, seen;
    static double since;
    if (host_at >= host_n || now() < (host_gap < 0 ? 2500 : 1) || now() - tx_ready <= BYTE_MS) return 0;
    if (host_gap >= 0) return !host_gap || host_at % host_gap || now() - tx_ready > 0.3;
    if (host_at < -host_gap || (host_at + host_gap) % 68) { seen = sent; since = now(); return 1; }
    if (host_at != mark) { if (sent > seen || now() - since > 900) mark = host_at; }
    return host_at == mark;
}
static int wrote_pc;
/* ---- the Places page itself (sendAtlas in site/cable.js) on a cable that keeps its own time: a byte nobody fetched before the next one is gone ---- */
static struct { int on, state, n, at, have, lost, tries, fails, greeted, stop, slow; double t, next, until; uint8_t out[80], byte; long block, blocks; uint8_t *data; } pg;
static void page_say(const uint8_t *p, int n) { memcpy(pg.out, p, (size_t)n); pg.n = n; pg.at = 0; pg.next = now() + 1 + (steps & 7) / 8.0; pg.until = now() + 1500 + (pg.slow && n == 16 ? 480 : 0); }
static void page_next(void)
{
    if (!pg.greeted) { pg.state = 1; page_say((const uint8_t *)"PROGRAMCOLORPROU", 16); return; }
    if (pg.block >= pg.blocks) { pg.state = 9; pg.t = now(); return; }
    long o = pg.block && pg.block < pg.blocks - 1 ? pg.block * 64 : 0, a = 0x14C000 + o;
    uint8_t b[68] = { 'X', (uint8_t)(a >> 16), (uint8_t)(a >> 8), (uint8_t)a };
    if (pg.block) memcpy(b + 4, pg.data + o, 64);         /* an empty first block, the rest, and the first block last */
    pg.state = 2;
    page_say(b, 68);
}
static void page_ack(int c) { if (c != 6 || (pg.state != 1 && pg.state != 2) || pg.at < pg.n) return; wrote_pc = 1; if (pg.state == 1) { pg.greeted = 1; if (pg.slow) { pg.state = 0; pg.n = pg.at = 0; pg.t = now() + 430; return; } } else { pg.block++; pg.tries = 0; } page_next(); }
static void page_run(void)
{
    double t = now();
    if (!pg.on || pg.state == 9 || t < pg.t) return;
    if (pg.state == 0) page_next();
    while (pg.at < pg.n && t >= pg.next) { if (pg.have) pg.lost++; pg.byte = pg.out[pg.at++]; pg.have = 1; pg.next += pg.slow && pg.state == 1 ? 30 : BYTE_MS; }
    if (pg.at >= pg.n && t > pg.until) {
        printf("  page: no answer to %s %ld at %.0f ms (%d bytes lost so far)\n", pg.greeted ? "block" : "the greeting before block", pg.block, t, pg.lost);
        pg.fails++;
        if (++pg.tries > 4) { printf("  page: gave up\n"); pg.stop = 1; pg.state = 9; return; }
        pg.greeted = pg.state = pg.n = pg.at = 0;
        pg.t = t + 6550;
    }
}
static int cable_ready(void)
{
    if (m0 && (reg[A][0] >> 20 & 3) != 2) return 0;       /* PA10 must still belong to the serial port */
    page_run();
    if (pg.have) return 1;
    if (pc_byte()) return 1;
    for (int i = 0; i < nev; i++) if (ev[i].k == 'u' && now() >= ev[i].a + cable_n * 0.4 && cable_n < 10) return 1;
    return 0;
}

/* ---- the GPS receiver: 9,600 baud, starts half a second after its power pin goes low ---- */
static int gps_pin;
static char g_line[700];
static int g_n, g_at, g_have, g_lost, g_few;
static uint8_t g_byte;
static double g_up = -1, g_next, g_sec, g_gap;
static uint32_t g_cr, g_brr;
static long g_read, g_slow;
static void sentence(const char *s)
{
    uint8_t x = 0;
    for (const char *p = s; *p; p++) x ^= (uint8_t)*p;
    g_n += sprintf(g_line + g_n, "$%s*%02X\r\n", s, x);
}
static ev_t *sky(char k) { for (int i = nev - 1; i >= 0; i--) if (ev[i].k == k && now() >= ev[i].a) return &ev[i]; return 0; }
static void gps_run(void)
{
    double t = now();
    int good = m0 ? (g_cr & 5) == 5 && (reg[A][0] >> 6 & 3) == 2 && (reg[A][8] >> 12 & 15) == 1 : (g_cr & 0x2004) == 0x2004 && (reg[A][0] >> 12 & 15) == 8 && lvl(PIN(A, 3));
    if (lvl(gps_pin) || !is_output(gps_pin >> 4, gps_pin & 15)) { g_up = -1; g_n = g_at = g_few = 0; return; }
    if (g_up < 0) { g_up = t; g_sec = t + 500; g_n = g_at = 0; sentence("GNTXT,01,01,01,ANTENNA OK"); g_next = g_sec; }
    if (g_at >= g_n && t >= g_sec) {
        ev_t *e = sky('g');
        char b[160], hms[40];
        g_n = g_at = 0;
        long s = e ? (long)e->x + (long)((t - e->a) / 1000) : 0;
        sprintf(hms, "%02ld%02ld%02ld.000", s / 3600 % 24, s / 60 % 60, s % 60);
        if (e && e->y) {
            sprintf(b, "GNGGA,%s,3508.2540,N,09739.5120,W,1,%02u,1.1,%d.5,M,-26.0,M,,", hms, e->z, 372); sentence(b);
            sprintf(b, "GNRMC,%s,A,3508.2540,N,09739.5120,W,%s,%s,%06u,,,A", hms, e->b > 0 ? "12.40" : "0.10", e->b > 0 ? "43.20" : "", e->y); sentence(b);
        } else { sentence("GNGGA,,,,,,0,00,25.5,,,,,,"); sentence("GNRMC,,V,,,,,,,,,,N"); }
        if (!g_few) { sentence("GNVTG,,,,,,,,,N"); sentence("GPGSV,3,1,12,01,40,083,46,02,17,308,41,12,07,344,39,14,22,228,45"); sentence("GPGSV,3,2,12,01,40,083,46,02,17,308,41,12,07,344,39,14,22,228,45"); }
        g_sec += 1000;
        if (g_next < t) g_next = t;       /* never sooner than the last byte allows */
    }
    if (g_at < g_n && t >= g_next) {
        if (good) { if (g_have && !wrote_pc) { g_lost++; if (getenv("LOST")) printf("lost at %x from %x at %.0f\n", R[15], R[14], t); } g_byte = (uint8_t)g_line[g_at]; g_have = 1; g_gap = t; }
        g_at++;
        g_next += 10000.0 / 9600;
    }
}
static void gps_heard_from_us(uint8_t c)
{
    static char b[60];
    static int n;
    double baud = 48e6 / (g_brr ? g_brr : 1);
    if (baud < 9450 || baud > 9750) die("GPS port at the wrong speed", g_brr);
    if (m0 ? (reg[A][0] >> 4 & 3) != 2 || (reg[A][8] >> 8 & 15) != 1 : (reg[A][0] >> 8 & 15) != 0xB) die("spoke to the GPS without its pin", 0);
    if (n < 59) b[n++] = (char)c;
    if (c != '\n') return;
    b[n] = 0;
    n = 0;
    if (strcmp(b, "$PCAS03,1,0,0,0,1,0,0,0*02\r\n")) die("unknown GPS command", 0);
    if (g_up >= 0) g_few = 1;
}

/* the timer and the copier that dim the backlight: 0 dark, 1 dim, 2 bright */
static uint32_t tim14[16];
static int lamp(void)
{
    if (u22) return lvl(PIN(F, 7)) && is_output(F, 7) ? 2 : 0;
    if (k5) {
        int m = reg[A][0] >> 8 & 3;
        if (m == 1) return lvl(PIN(A, 4)) ? 2 : 0;
        if (m != 2 || (reg[A][8] >> 16 & 15) != 4 || tim14[6] != 0x60 || tim14[8] != 1 || tim14[0] != 1 || !tim14[11]) die("the dimmer is set up wrong", (uint32_t)m);
        return tim14[13] * 100 / tim14[11] < 40 ? 1 : 9;
    }
    if (!(tim3[0] & 1)) return lvl(PIN(A, 4)) ? 2 : 0;
    uint32_t c = copier[0];
    int on_ = 0;
    if (!(rcc[5] & 1) || !(rcc[7] & 2)) die("the dimmer has no clock", 0);
    if (c != 0xAB1 || !(tim3[3] & 0x100) || copier[1] != 10 || copier[2] != (m0 ? 0x48000018u : 0x40010810u)) die("the dimmer is set up wrong", c);
    for (int i = 0; i < 10; i++) {
        uint32_t w;
        memcpy(&w, ram + copier[3] - 0x20000000 + i * 4, 4);
        if (w != 1u << 4 && w != 1u << 20) die("the dimmer would change another pin", w);
        on_ += w == 1u << 4;
    }
    double khz = MHZ * 1000.0 * (m0 ? 1 : 2) / (tim3[10] + 1) / (tim3[11] + 1) / 10;
    if (khz < 15 || khz > 45) die("the dimmer runs at the wrong speed", (uint32_t)khz);
    return on_ > 0 && on_ < 6 ? 1 : 9;
}
static uint32_t adc[32];
static double adc_done;
static uint8_t spi1_in;
static uint32_t k5_reg[8];
static uint8_t nor_spi(uint8_t o)
{
    uint8_t in = 0;
    for (int i = 7; i >= 0; i--) {
        nor_clock(0);
        in = (uint8_t)(in << 1 | nbit);
        out_pins[A] = (out_pins[A] & ~0x80u) | (uint32_t)(o >> i & 1) << 7;
        nor_clock(1);
    }
    return in;
}
static int k5_read(uint32_t a, uint32_t *v)
{
    if (a == 0x40021000) { uint32_t c = rcc[0]; *v = c | (c & 1) << 1 | (c >> 16 & 1) << 17 | (c >> 24 & 1) << 25; return 1; }
    if (a == 0x40021004) { *v = (rcc[1] & ~12u) | (rcc[1] & 3) << 2; return 1; }
    if (a == 0x40013008) { *v = 3; return 1; }
    if (a == 0x40003808) { *v = 2; return 1; }
    if (a == 0x4001300C) { *v = spi1_in; return 1; }
    return 0;
}
static int k5_write(uint32_t a, uint32_t v)
{
    if (a == 0x40021000 || a == 0x40021004) {
        rcc[(a - 0x40021000) / 4] = v;
        if (u22) { if (a == 0x40021004 && (v & 3) == 2 && (v != 0x20288002 || !(rcc[0] >> 24 & 1))) die("not the clock this radio runs at", v); return 1; }
        if (a == 0x40021004 && (v & 3) == 2 && ((v >> 16 & 3) != 3 || (v >> 18 & 15) != 13 || v >> 29 & 3 || !(rcc[0] >> 24 & 1))) die("not the clock this radio runs at", v);
        return 1;
    }
    if (a == 0x40022000 && v == 0x153) return 1;
    if (a == 0x40013000) { if (!(rcc[6] >> 12 & 1)) die("memory chip's port has no clock", a); k5_reg[0] = v; return 1; }
    if (a == 0x40003800) { if (!(rcc[7] >> 14 & 1)) die("screen's port has no clock", a); k5_reg[1] = v; return 1; }
    if (a == 0x4001300C) {
        if ((k5_reg[0] & 0x344) != 0x344 || (reg[A][0] >> 10 & 63) != 0x2A) die("memory chip's port is not set up", k5_reg[0]);
        if (lvl(PIN(A, nor_cs))) die("memory chip used while not selected", v);
        spi1_in = nor_spi((uint8_t)v);
        return 1;
    }
    if (a == 0x4000380C) {
        if ((k5_reg[1] & 0x344) != 0x344 || (reg[B][0] >> 26 & 3) != 2 || (reg[B][0] >> 30 & 3) != 2) die("screen's port is not set up", k5_reg[1]);
        if (u22 ? lvl(PIN(B, 12)) || !is_output(B, 12) || !is_output(CC, 15) || !is_output(B, 8) || !lvl(PIN(B, 8)) : lvl(PIN(B, 2)) || !is_output(B, 2) || !is_output(B, 14) || !lvl(PIN(B, 12))) die("screen written while not ready", v);
        lcd_byte(lvl(u22 ? PIN(CC, 15) : PIN(B, 14)), (uint8_t)v);
        return 1;
    }
    if (a == 0x40013808) { if (u22 ? v < 935 || v > 940 : v < 1036 || v > 1047) die("cable at the wrong speed", v); return 1; }
    if (a == 0x4001380C) return v == 0x200C;
    if (a >= 0x40002000 && a < 0x40002040) { if (!(rcc[7] >> 8 & 1)) die("the dimmer has no clock", a); tim14[(a - 0x40002000) / 4] = v; return 1; }
    return 0;
}
static uint32_t rd(uint32_t a, int n)
{
    uint32_t v = 0, o;
    if (a & (uint32_t)(n - 1)) die("unaligned read", a);
    if (a >= 0x08000000 && a + (uint32_t)n <= 0x08000000 + sizeof flash) { memcpy(&v, flash + a - 0x08000000, (size_t)n); return v; }
    if (a >= 0x20000000 && a + (uint32_t)n <= (k5 ? ram_top : 0x20000000 + sizeof ram)) { memcpy(&v, ram + a - 0x20000000, (size_t)n); return v; }
    if (a == 0xE000ED00) return cpuid;
    if (k5 && k5_read(a, &v)) return v;
    if (unknown) die("touched the hardware on an unknown board", a);
    int p = port_of(a, &o);
    if (p >= 0) return o == (m0 ? 0x10u : 8u) ? inputs(p) : reg[p][o / 4];
    if (a == (NEW ? 0x4001380Cu : 0x40013808u)) return 417;                 /* what the loader set for 115,200 baud */
    if (a == (NEW ? 0x4000441Cu : 0x40004400u)) { if (!(rcc[7] >> 17 & 1)) die("GPS port has no clock", a); return (g_have ? 0x20u : 0) | 0x80u; }
    if (a == (NEW ? 0x40004424u : 0x40004404u)) { if (g_have && now() - g_gap > 0.35) { static int k; g_slow++; if (getenv("GAPS") && k++ < 40) printf("  waited %.2f ms, read at %08x from %08x\n", now() - g_gap, R[15], R[14]); } g_have = 0; g_read++; return g_byte; }
    if (a >= 0x40012400 && a < 0x40012480) {              /* the converter, measuring the battery on PA1 */
        uint32_t r = a - 0x40012400, mv = 7910;
        if (!(rcc[6] >> 9 & 1)) die("converter has no clock", a);
        on('v', &mv);
        if (r == 0) return (NEW ? adc[2] & 1 : 0) | (adc_done && now() >= adc_done ? NEW ? 4u : 2u : 0);
        if (r == (NEW ? 0x40u : 0x4Cu)) {
            if (!adc_done || now() < adc_done) die("read the battery too soon", a);
            if ((reg[A][0] >> (m0 ? 2 : 4) & (m0 ? 3 : 15)) != (m0 ? 3u : 0u) || adc[NEW ? 10 : 13] != (NEW ? 2u : 1u)) die("measured something else than the battery", a);
            adc_done = 0;
            if (u22) return mv * 160 / 482 + (uint32_t)(steps / 1999 % 5) - 2;
            if (k5) return mv * 2537 / 7600 + (uint32_t)(steps / 1999 % 5) - 2;
            return (mv + 300) * 1000 / 3075 + (uint32_t)(steps / 1999 % 5) - 2;
        }
        return adc[r / 4];
    }
    if (a >= 0x40021000 && a < 0x40021040) return rcc[(a - 0x40021000) / 4];
    if (!m0 && a >= 0x40010000 && a < 0x40010010) return afio[(a - 0x40010000) / 4];
    if (a == 0xE000E018) return tick_on ? 0xFFFFFF - (uint32_t)(steps & 0xFFFFFF) : 0;
    if (a == (NEW ? 0x4001381Cu : 0x40013800u)) return (cable_ready() ? 0x20u : 0) | (now() >= tx_ready ? 0x80u : 0);
    if (a == (NEW ? 0x40013824u : 0x40013804u)) {
        if (pg.have) { pg.have = 0; return pg.byte; }
        if (pc_byte()) { if (host[host_at] == 'W' || host[host_at] == 'X') wrote_pc = 1; return host[host_at++]; }
        static const uint8_t m[10] = { 0x55, 0xAA, 0xAA, 0x42, 0, 0, 0, 0x83, 0xF4, 0xEF };
        return cable_ready() ? m[cable_n++] : 0;
    }
    die("read from somewhere unexpected", a);
    return 0;
}

static void finish(const char *how)
{
    int left = 0;
    if (pg.on) { printf("  page: %ld of %ld blocks, %d times without an answer, %d bytes lost\n", pg.block, pg.blocks, pg.fails, pg.lost); if (pg.block < pg.blocks) failed = 1; }
    if (save_to) { FILE *f = fopen(save_to, "wb"); fwrite(nor, 1, save_all ? sizeof nor : 65536, f); fclose(f); }
    if (tx_file) fclose(tx_file);
    if (g_read) printf("  GPS: %ld bytes read, %ld waited over 0.35 of their 1.04 ms, %d lost\n", g_read, g_slow, g_lost);
    if (g_lost * 500 > g_read) { printf("  FAILED: too many GPS bytes lost\n"); failed = 1; }
    if (!k5 && !strcmp(how, "power let go") && !lvl(gps_pin)) { printf("  FAILED: GPS left on\n"); failed = 1; }
    if (want_tunes) { printf("  tuned %d times\n", tunes); if (tunes < want_tunes) { printf("  FAILED: wanted %d\n", want_tunes); failed = 1; } }
    if (rf[0x30] == 0xC1FE) { printf("  FAILED: still transmitting\n"); failed = 1; }
    for (int i = 0; i < nev; i++) if (strchr("xhtlfLm", ev[i].k) && !ev[i].done) left++;
    printf("  %s at %.0f ms, stack %u bytes, %s\n", how, now(), ram_top - low_sp, failed || left ? "FAILED" : "every check passed");
    exit(failed || left ? 1 : 0);
}

static void wr(uint32_t a, uint32_t v, int n)
{
    uint32_t o;
    if (a & (uint32_t)(n - 1)) die("unaligned write", a);
    if (a >= ram_low && a + (uint32_t)n <= ram_top) { memcpy(ram + a - 0x20000000, &v, (size_t)n); return; }
    if (unknown) die("touched the hardware on an unknown board", a);
    if (k5 && k5_write(a, v)) return;
    int p = port_of(a, &o);
    if (p >= 0) {
        int en = m0 ? rcc[5] >> (17 + p) & 1 : rcc[6] >> (2 + p) & 1;
        if (n != 4) die("port written in part", a);
        if (!en) die("port used before its clock was on", a);
        if (o == (m0 ? 0x18u : 0x10u)) { drive(p, v & 0xFFFF, v >> 16 & ~v & 0xFFFF); return; }
        if (o == (m0 ? 0x28u : 0x14u)) {
            if (p == hold >> 4 && (v >> (hold & 15) & 1) && on('o', 0)) finish("power let go");
            if (p == hold >> 4 && (v >> (hold & 15) & 1)) die("cut its own power", v);
            drive(p, 0, v & 0xFFFF);
            return;
        }
        if (o < (m0 ? 4u : 8u) || (m0 && (o == 0x0C || (o == 0x20 && p == A) || (k5 && o == 0x24 && p < CC)))) { reg[p][o / 4] = v; return; }
        die("wrote an unexpected port register", a);
    }
    if (a >= 0x40004400 && a < 0x40004440) {
        if (!(rcc[7] >> 17 & 1)) die("GPS port has no clock", a);
        uint32_t r = a - 0x40004400;
        if (r == (m0 ? 0x0Cu : 8u)) g_brr = v;
        else if (r == (m0 ? 0u : 0x0Cu)) g_cr = v;
        else if (r == (m0 ? 0x28u : 4u)) gps_heard_from_us((uint8_t)v);
        else if (!(m0 && r == 0x20)) die("wrote an unexpected GPS port register", a);
        return;
    }
    if (a == 0x40021014 || a == 0x40021018 || a == 0x4002101C) {
        if (~v & rcc[(a - 0x40021000) / 4]) die("turned a clock off", v);
        rcc[(a - 0x40021000) / 4] = v;
        return;
    }
    if (!m0 && a == 0x40010004) { afio[1] = v; return; }
    if (!m0 && a == 0x40021004) { if ((v ^ rcc[1]) & ~0xC000u) die("changed the processor's clock", v); rcc[1] = v; return; }
    if (a >= TIM3_AT && a < TIM3_AT + 0x40) { if (v && !(rcc[7] & 2)) die("timer has no clock", a); tim3[(a - TIM3_AT) / 4] = v; return; }
    if (a >= 0x40020030 && a < 0x40020040) { if (!(rcc[5] & 1)) die("copier has no clock", a); if (a != 0x40020030 && (copier[0] & 1)) die("copier changed while running", a); copier[(a - 0x40020030) / 4] = v; return; }
    if (a >= 0x40012400 && a < 0x40012480) {
        uint32_t r = a - 0x40012400;
        if (!(rcc[6] >> 9 & 1)) die("converter has no clock", a);
        if (r == 8 && (v & (NEW ? 4u : 1u << 22))) { if (!(v & 1)) die("converter started while off", v); adc_done = now() + 0.04; }
        adc[r / 4] = r == 8 ? v & ~(NEW ? 4u : 0x40000Cu) : v;
        return;
    }
    if (a == 0x40003000 && (v == 0xAAAA || v == 0x5555 || v == 0xCCCC)) { if (v == 0xCCCC) dog = 1; fed = now(); return; }
    if (a == 0x40003004 && v == 4) return;
    if (a == 0xE000E010) { tick_on = v == 5; return; }
    if (a == 0xE000E014 || a == 0xE000E018) return;
    if (a == 0xE000ED0C && v == 0x05FA0004) { if (cable_n >= 10) finish("restarted for an update"); if (wrote_pc) finish("restarted with new channels"); die("restarted by itself", v); }
    if (a == (NEW ? 0x40013828u : 0x40013804u)) {
        if (m0 && (reg[A][0] >> 18 & 3) != 2) die("sent without the serial pin", a);
        if (tx_file) fputc((int)(v & 255), tx_file);
        if (pg.on) page_ack((int)(v & 255));
        sent++;
        tx_ready = now() + BYTE_MS;
        return;
    }
    if (a == 0x40013820 && NEW) return;
    die("wrote somewhere unexpected", a);
}

/* ---- processor ---- */
static uint32_t nz(uint32_t r) { N = r >> 31; Z = !r; return r; }
static uint32_t add(uint32_t a, uint32_t b, uint32_t c)
{
    uint64_t u = (uint64_t)a + b + c;
    uint32_t r = (uint32_t)u;
    C = (uint32_t)(u >> 32);
    V = (~(a ^ b) & (a ^ r)) >> 31;
    return nz(r);
}
static int cond(int c)
{
    int r;
    switch (c >> 1) {
    case 0: r = (int)Z; break;
    case 1: r = (int)C; break;
    case 2: r = (int)N; break;
    case 3: r = (int)V; break;
    case 4: r = C && !Z; break;
    case 5: r = N == V; break;
    case 6: r = !Z && N == V; break;
    default: r = 1;
    }
    return c & 1 ? !r : r;
}
static uint32_t shift(int k, uint32_t v, uint32_t s)
{
    if (k == 0) { if (s) { C = s <= 32 ? v >> (32 - s) & 1 : 0; v = s < 32 ? v << s : 0; } }
    else if (k == 1) { if (s) { C = s <= 32 ? v >> (s - 1) & 1 : 0; v = s < 32 ? v >> s : 0; } }
    else if (k == 2) { if (s) { if (s > 31) { C = v >> 31; v = C ? ~0u : 0; } else { C = v >> (s - 1) & 1; v = (uint32_t)((int32_t)v >> s); } } }
    else if (s) { s &= 31; if (s) v = v >> s | v << (32 - s); C = v >> 31; }
    return v;
}

static uint32_t watch;
static void step(void)
{
    if (watch && R[15] == watch) printf("%.0f ms at %x from %x\n", now(), R[15], R[14]);
    uint32_t a = R[15], h = rd(a, 2), next = a + 2, pc = a + 4;
    int d = h & 7, n = h >> 3 & 7, m = h >> 6 & 7, d8 = h >> 8 & 7;
    uint32_t i5 = h >> 6 & 31, i8 = h & 255;
    switch (h >> 11) {
    case 0: R[d] = nz(shift(0, R[n], i5)); break;
    case 1: R[d] = nz(shift(1, R[n], i5 ? i5 : 32)); break;
    case 2: R[d] = nz(shift(2, R[n], i5 ? i5 : 32)); break;
    case 3: { uint32_t b = h >> 10 & 1 ? (uint32_t)m : R[m]; R[d] = h >> 9 & 1 ? add(R[n], ~b, 1) : add(R[n], b, 0); break; }
    case 4: R[d8] = nz(i8); break;
    case 5: add(R[d8], ~i8, 1); break;
    case 6: R[d8] = add(R[d8], i8, 0); break;
    case 7: R[d8] = add(R[d8], ~i8, 1); break;
    case 8:
        if (!(h >> 10 & 1)) {
            uint32_t x = R[d], y = R[n];
            switch (h >> 6 & 15) {
            case 0: R[d] = nz(x & y); break;
            case 1: R[d] = nz(x ^ y); break;
            case 2: R[d] = nz(shift(0, x, y & 255)); break;
            case 3: R[d] = nz(shift(1, x, y & 255)); break;
            case 4: R[d] = nz(shift(2, x, y & 255)); break;
            case 5: R[d] = add(x, y, C); break;
            case 6: R[d] = add(x, ~y, C); break;
            case 7: R[d] = nz(shift(3, x, y & 255)); break;
            case 8: nz(x & y); break;
            case 9: R[d] = add(0, ~y, 1); break;
            case 10: add(x, ~y, 1); break;
            case 11: add(x, y, 0); break;
            case 12: R[d] = nz(x | y); break;
            case 13: R[d] = nz(x * y); break;
            case 14: R[d] = nz(x & ~y); break;
            default: R[d] = nz(~y); break;
            }
        } else {
            int D = d | (h >> 4 & 8), M = h >> 3 & 15;
            uint32_t y = M == 15 ? pc : R[M];
            switch (h >> 8 & 3) {
            case 0: R[D] = (D == 15 ? pc : R[D]) + y; if (D == 15) next = R[15] & ~1u; break;
            case 1: add(R[D], ~y, 1); break;
            case 2: R[D] = y; if (D == 15) next = y & ~1u; break;
            default: if (!(y & 1)) die("jump out of Thumb code", y); if (h >> 7 & 1) R[14] = next | 1; next = y & ~1u; break;
            }
        }
        break;
    case 9: R[d8] = rd((pc & ~3u) + i8 * 4, 4); break;
    case 10: case 11: {
        uint32_t x = R[n] + R[m];
        switch (h >> 9 & 7) {
        case 0: wr(x, R[d], 4); break;
        case 1: wr(x, R[d], 2); break;
        case 2: wr(x, R[d], 1); break;
        case 3: R[d] = (uint32_t)(int32_t)(int8_t)rd(x, 1); break;
        case 4: R[d] = rd(x, 4); break;
        case 5: R[d] = rd(x, 2); break;
        case 6: R[d] = rd(x, 1); break;
        default: R[d] = (uint32_t)(int32_t)(int16_t)rd(x, 2); break;
        }
        break;
    }
    case 12: wr(R[n] + i5 * 4, R[d], 4); break;
    case 13: R[d] = rd(R[n] + i5 * 4, 4); break;
    case 14: wr(R[n] + i5, R[d], 1); break;
    case 15: R[d] = rd(R[n] + i5, 1); break;
    case 16: wr(R[n] + i5 * 2, R[d], 2); break;
    case 17: R[d] = rd(R[n] + i5 * 2, 2); break;
    case 18: wr(R[13] + i8 * 4, R[d8], 4); break;
    case 19: R[d8] = rd(R[13] + i8 * 4, 4); break;
    case 20: R[d8] = (pc & ~3u) + i8 * 4; break;
    case 21: R[d8] = R[13] + i8 * 4; break;
    case 22: case 23:
        if ((h & 0xFF00) == 0xB000) R[13] += h & 0x80 ? 0u - (h & 127) * 4 : (h & 127) * 4;
        else if ((h & 0xFE00) == 0xB400) {
            for (int i = 8; i >= 0; i--) if (h >> i & 1) { R[13] -= 4; wr(R[13], R[i == 8 ? 14 : i], 4); }
        } else if ((h & 0xFE00) == 0xBC00) {
            for (int i = 0; i < 8; i++) if (h >> i & 1) { R[i] = rd(R[13], 4); R[13] += 4; }
            if (h >> 8 & 1) { next = rd(R[13], 4) & ~1u; R[13] += 4; }
        } else if ((h & 0xFF00) == 0xB200) {
            uint32_t y = R[n];
            switch (h >> 6 & 3) {
            case 0: R[d] = (uint32_t)(int32_t)(int16_t)y; break;
            case 1: R[d] = (uint32_t)(int32_t)(int8_t)y; break;
            case 2: R[d] = y & 0xFFFF; break;
            default: R[d] = y & 0xFF; break;
            }
        } else if ((h & 0xFFC0) == 0xBA00) R[d] = __builtin_bswap32(R[n]);
        else if (h != 0xBF00 && h != 0xB672) die("unknown instruction", h);
        break;
    case 24: { uint32_t x = R[d8]; for (int i = 0; i < 8; i++) if (h >> i & 1) { wr(x, R[i], 4); x += 4; } R[d8] = x; break; }
    case 25: { uint32_t x = R[d8]; for (int i = 0; i < 8; i++) if (h >> i & 1) { R[i] = rd(x, 4); x += 4; } if (!(h >> d8 & 1)) R[d8] = x; break; }
    case 26: case 27: {
        int c = h >> 8 & 15;
        if (c > 13) die("unknown instruction", h);
        if (cond(c)) next = pc + (uint32_t)((int32_t)(int8_t)i8 * 2);
        break;
    }
    case 28: next = pc + (uint32_t)((int32_t)(h << 21) >> 20); break;
    case 30: {
        uint32_t t = rd(a + 2, 2);
        if (t >> 14 != 3 || !(t >> 12 & 1)) die("instruction the Cortex-M0 lacks", h);
        uint32_t s = h >> 10 & 1, i1 = 1 ^ (t >> 13 & 1) ^ s, i2 = 1 ^ (t >> 11 & 1) ^ s;
        uint32_t o = s << 24 | i1 << 23 | i2 << 22 | (h & 0x3FF) << 12 | (t & 0x7FF) << 1;
        if (s) o |= 0xFE000000u;
        R[14] = (a + 4) | 1;
        next = pc + o;
        break;
    }
    default: die("instruction the Cortex-M0 lacks", h);
    }
    if (R[13] < low_sp) low_sp = R[13];
    R[15] = next;
}


static void look(void)
{
    double t = now();
    if (getenv("PEEK")) { static uint32_t old = 1; uint32_t a = (uint32_t)strtoul(getenv("PEEK"), 0, 16), v; memcpy(&v, ram + a - 0x20000000, 4); if (v != old) printf("%.0f ms %x = %u, pc %x\n", t, a, v, R[15]); old = v; }
    static double let_go;
    if (on('p', 0) || on('b', 0) || (post.out && t < post.out + 300)) let_go = t;
    if (rf[0x30] == 0xC1FE && t - let_go > 200) die("kept transmitting after the talk key was let go", 0);
    if (rf[0x30] == 0xC1FE && t - keyed_at > 181000) die("transmitted for over three minutes", 0);
    if (dog && t - fed > 3000) die("the watchdog would have restarted the radio", 0);
    for (int i = 0; i < nev; i++) {
        if (ev[i].done || t < ev[i].a) continue;
        if (ev[i].k == 'x') { shot(ev[i].name); ev[i].done = 1; if (!lit || !lamp()) { printf("  FAILED: screen dark at %.0f\n", t); failed = 1; } }
        if (ev[i].k == 'L') { ev[i].done = 1; if ((unsigned)lamp() != ev[i].x) { printf("  FAILED: backlight is %d at %.0f\n", lamp(), t); failed = 1; } }
        if (ev[i].k == 'l') { ev[i].done = 1; if ((unsigned)lvl(torch) != ev[i].x) { printf("  FAILED: flashlight wrong at %.0f\n", t); failed = 1; } }
        if (ev[i].k == 'f') { ev[i].done = 1; if (tuned_to() != ev[i].x) { printf("  FAILED at %.0f: tuned to %u, not %u\n", t, tuned_to(), ev[i].x); failed = 1; } }
        if (ev[i].k == 'h') {
            uint32_t s = audio();
            ev[i].done = 1;
            if (s != ev[i].x) { printf("  FAILED at %.0f ms: wanted to hear %u, heard %u (tuned %u)\n", t, ev[i].x, s, tuned_to()); failed = 1; }
        }
        if (ev[i].k == 't') {
            uint32_t f = rf[0x30] == 0xC1FE ? tuned_to() : 0, w = rf[0x36];
            int path = f ? lvl(f < 30000000 ? tx1 : tx2) : !lvl(tx1) && !lvl(tx2);
            int tone = f && (rf[0x51] & 0x9000) == 0x9000 ? 1 : f && (rf[0x51] & 0x8000) ? 2 : 0;
            int want = ev[i].z >= 600 ? 1 : ev[i].z ? 2 : 0;
            ev[i].done = 1;
            if (tone == 2) {                              /* what goes out: turned over by the chip if bit 13 says so; and loud enough to be heard */
                uint32_t out = ((uint32_t)dcs_hi << 12 | (uint32_t)dcs_lo) & 0x7FFFFF;
                if (rf[0x51] >> 13 & 1) out ^= 0x7FFFFF;
                if (out != dcs_word(ev[i].z) || rf[0x07] != 0xAD7) tone = 9;
            }
            if (tone && ((rf[0x51] & 127) < 20 || (rf[0x52] & 0x8000))) tone = 8;
            if (f && (rf[0x59] & 0x1000)) tone = 7;      /* the data receiver still on */
            if (f != ev[i].x || !path || (amp() ? w : 0) != ev[i].y || tone != want || (f && lvl(spk))) {
                printf("  FAILED at %.0f ms: transmitting on %u, power %04x, tone kind %d, path %d; wanted %u, %04x, %d\n", t, f, w, tone, path, ev[i].x, ev[i].y, want);
                failed = 1;
            }
        }
        if (ev[i].k == 'e') finish("ended");
        if (u22 && ev[i].k == 'o') finish("switched off");      /* its knob cuts the supply */
    }
}

int main(int c, char **v)
{
    if (c != 6) return 2;
    FILE *f = fopen(v[1], "rb");
    size_t n = fread(flash + 0x1000, 1, sizeof flash - 0x1000, f);
    fclose(f);
    f = fopen(v[3], "rb");
    memset(nor, 0xFF, sizeof nor);
    if (fread(nor, 1, sizeof nor, f) < 65536) return 2;
    for (int i = 0; i < 0x1000; i++) flash[i] = (uint8_t)(i * 7 + 3);     /* stands in for the loader */
    fclose(f);
    m0 = strcmp(v[2], "m4") != 0;
    unknown = !strcmp(v[2], "other");
    cpuid = unknown ? 0x411FC231 : m0 ? 0x410CC200 : 0x410FC241;
    prefix = v[5];
    spk = PIN(CC, 14); torch = PIN(F, 4); rf_cs = PIN(B, 0); rf_ck = PIN(CC, 5); rf_io = PIN(CC, 4); hold = PIN(CC, 15);
    wr_pin = PIN(F, 6);                                  /* the same wiring on both boards */
    vhf = PIN(CC, 13); uhf = PIN(CC, 6);
    tx1 = PIN(CC, 2); tx2 = PIN(CC, 3);
    sel = PIN(A, 12); sw = PIN(CC, 0);
    row0 = 8;
    gps_pin = PIN(CC, 1);
    fm_ck = PIN(CC, 8); fm_io = PIN(CC, 7);
    if (!strcmp(v[2], "k5")) {
        k5 = 1; MHZ = 120; cpuid = 0x410FC241; ram_low = 0x20000000; ram_top = 0x20004000;
        vhf = PIN(4, 0); uhf = PIN(4, 1); tx1 = PIN(4, 2); tx2 = PIN(4, 3); sel = PIN(4, 5); out_pins[4] = 1u << 5;
        spk = PIN(B, 7); torch = PIN(F, 7); rf_cs = PIN(CC, 13); rf_ck = PIN(A, 2); rf_io = PIN(A, 3); hold = PIN(F, 6); gps_pin = PIN(4, 6); fm_ck = PIN(CC, 15); fm_io = PIN(A, 3);
        out_pins[4] |= 1u << 6;
        if (!strcmp(v[5] + strlen(v[5]) - 4, "u22_")) {  /* files named so are for the UV-22 */
            u22 = 1; MHZ = 108; nor_cs = 2;
            uhf = PIN(A, 13); spk = PIN(B, 2); torch = PIN(B, 7); rf_cs = PIN(B, 3); rf_ck = PIN(B, 5); rf_io = PIN(B, 6); hold = PIN(D, 9); fm_ck = PIN(A, 4); fm_io = PIN(B, 6);
        }
        if (n > 60 * 1024) { printf("  FAILED: the image is too big for this radio\n"); return 1; }
    }
    char line[400], k[20];
    f = fopen(v[4], "r");
    while (fgets(line, sizeof line, f)) {
        ev_t *e = &ev[nev];
        if (sscanf(line, "%19s", k) != 1 || *k == '#') continue;
        if (!strcmp(k, "sig")) { e->k = 's'; sscanf(line, "%*s %u %u %u %lf %lf", &e->x, &e->y, &e->z, &e->a, &e->b); }
        else if (!strcmp(k, "key")) { e->k = 'k'; sscanf(line, "%*s %u %lf %lf", &e->x, &e->a, &e->b); }
        else if (!strcmp(k, "ptt")) { e->k = 'p'; sscanf(line, "%*s %lf %lf", &e->a, &e->b); }
        else if (!strcmp(k, "off")) { e->k = 'o'; sscanf(line, "%*s %lf", &e->a); e->b = 1e12; }
        else if (!strcmp(k, "turn")) { int n; e->k = 'T'; sscanf(line, "%*s %lf %d", &e->a, &n); e->x = (uint32_t)(n < 0 ? -n : n); e->y = n < 0; }
        else if (!strcmp(k, "hiss")) { sscanf(line, "%*s %d", &uhf_hiss); continue; }
        else if (!strcmp(k, "tunes")) { sscanf(line, "%*s %d", &want_tunes); continue; }
        else if (!strcmp(k, "fmskips")) { sscanf(line, "%*s %d", &fm_skips); continue; }
        else if (!strcmp(k, "update")) { e->k = 'u'; sscanf(line, "%*s %lf", &e->a); }
        else if (!strcmp(k, "shot")) { e->k = 'x'; sscanf(line, "%*s %lf %39s", &e->a, e->name); }
        else if (!strcmp(k, "volts")) { e->k = 'v'; sscanf(line, "%*s %u %lf %lf", &e->x, &e->a, &e->b); }
        else if (!strcmp(k, "tuned")) { e->k = 'f'; sscanf(line, "%*s %lf %u", &e->a, &e->x); }
        else if (!strcmp(k, "light")) { e->k = 'L'; sscanf(line, "%*s %lf %u", &e->a, &e->x); }
        else if (!strcmp(k, "torch")) { e->k = 'l'; sscanf(line, "%*s %lf %u", &e->a, &e->x); }
        else if (!strcmp(k, "hear")) { e->k = 'h'; sscanf(line, "%*s %lf %u", &e->a, &e->x); }
        else if (!strcmp(k, "gps")) { e->k = 'g'; sscanf(line, "%*s %lf %u %u %u %lf", &e->a, &e->x, &e->y, &e->z, &e->b); }
        else if (!strcmp(k, "send")) { e->k = 't'; sscanf(line, "%*s %lf %u %u %x", &e->a, &e->x, &e->z, &e->y); }
        else if (!strcmp(k, "beacon")) { e->k = 'b'; sscanf(line, "%*s %lf %lf", &e->a, &e->b); }
        else if (!strcmp(k, "mail")) { e->k = 'm'; sscanf(line, "%*s %lf %u %39s", &e->a, &e->x, e->name); }
        else if (!strcmp(k, "fm")) { sscanf(line, "%*s %d", &fm_stations[fm_stations_n++]); continue; }
        else if (!strcmp(k, "same")) { static int n; e->k = 'w'; e->y = (uint32_t)n; sscanf(line, "%*s %u %lf %u %299s", &e->x, &e->a, &e->z, same_text[n++]); }
        else if (!strcmp(k, "atlas")) { char n4[90]; sscanf(line, "%*s %89s", n4); FILE *h = fopen(n4, "rb"); if (!h || !fread(nor + 0x14C000, 1, 0xB3000, h)) return 2; fclose(h); continue; }
        else if (!strcmp(k, "put")) { char n6[90]; unsigned at; sscanf(line, "%*s %x %89s", &at, n6); FILE *h = fopen(n6, "rb"); if (!h || !fread(nor + at, 1, sizeof nor - at, h)) return 2; fclose(h); continue; }
        else if (!strcmp(k, "saveall")) { static char n5[90]; sscanf(line, "%*s %89s", n5); save_to = n5; save_all = 1; continue; }
        else if (!strcmp(k, "save")) { static char n3[90]; sscanf(line, "%*s %89s", n3); save_to = n3; continue; }
        else if (!strcmp(k, "lazy")) { sscanf(line, "%*s %lf", &lazy); continue; }
        else if (!strcmp(k, "page")) {                     /* page T FILE */
            char n1[90];
            sscanf(line, "%*s %lf %89s %d", &pg.t, n1, &pg.slow);      /* FILE 1: as the page does it since 0.13.1 */
            FILE *h = fopen(n1, "rb");
            pg.data = calloc(1, 1 << 20);
            pg.blocks = ((long)fread(pg.data, 1, 1 << 20, h) + 63) / 64 + 1;
            fclose(h);
            pg.on = 1;
            continue;
        }
        else if (!strcmp(k, "pc")) {
            char n1[90], n2[90];
            sscanf(line, "%*s %89s %89s", n1, n2);
            FILE *h = fopen(n1, "rb");
            host_n = (long)fread(host, 1, sizeof host, h);
            sscanf(line, "%*s %*s %*s %ld", &host_gap);
            fclose(h);
            tx_file = fopen(n2, "wb");
            continue;
        }
        else if (!strcmp(k, "end")) { e->k = 'e'; sscanf(line, "%*s %lf", &e->a); }
        else return 2;
        nev++;
    }
    fclose(f);
    if (getenv("WATCH")) watch = (uint32_t)strtoul(getenv("WATCH"), 0, 16);
    memset(ram, 0xA5, sizeof ram);
    if (m0) rcc[1] = 2u << 2 | 10u << 18;                 /* 48 MHz, both ways of saying it */
    else {
        rcc[1] = 2u << 2 | 1u << 16 | 1u << 17 | 10u << 18;
        for (int p = 0; p < 6; p++) reg[p][0] = reg[p][1] = 0x44444444;
    }
    if (k5) { rcc[1] = 0; rcc[0] = 1; rcc[5] = 1u << 17; }
    else if (m0) { reg[A][0] = 2u << 18 | 2u << 20; rcc[5] = 1u << 17; }
    else { reg[A][1] = (reg[A][1] & ~0xFF0u) | 0x4B0u; rcc[6] = 1u << 2; }
    R[13] = rd(0x08001000, 4);
    R[15] = rd(0x08001004, 4) & ~1u;
    printf("%s, image %zu bytes\n", v[2], n);
    while (steps++ < (unknown ? 2000000ull : 200000000000ull)) { step(); if (!(steps & 63)) gps_run(); if (!(steps & 0xFFF)) look(); }
    if (unknown) { printf("  unknown processor: 2,000,000 instructions, nothing touched\n"); return 0; }
    die("ran out of time", 0);
}

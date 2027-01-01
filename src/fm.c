/* Two wires, as Baofeng's firmware drives them on both boards of the UV-17 Pro GPS and as Capsule+ does on the UV-K5 Plus.
 * Written from register 2 on, read from register 10 on. */
#include "fm.h"
#include "board.h"

#define PLAY 0xD265                      /* sound on, stereo, bass, upward, the board's clock, on */
#define MUTE 0x9265
#define SEEK 0xD365
#define OFF 0x9264

#ifdef K5PLUS
#define PACE 5
#else
#define PACE 10                          /* as slow as Baofeng's firmware: at twice the speed, one of these chips missed bytes */
#endif
static void w(int ck, int d) { board_fm_wire(ck, d); delay_us(PACE); }      /* d: 2 = let go, so that the chip can answer */

uint16_t fm_facts[3];                    /* for the PC: the chip's number, and its two status registers: tuned, and how strong */
uint8_t fm_deaf;                         /* how many bytes it did not say it heard */
static uint8_t missed;                   /* and in this message */
#ifndef K5PLUS
/* What it can run from: the board's clock as Baofeng sets it, then every other one it knows. Tried one after another when it doesn't start. */
static const uint16_t clocks[FM_TRIES] = { PLAY, 0xD205, 0xD215, 0xD225, 0xD235, 0xD255, 0xD275, 0xD665, 0xD605, 0xDA65, 0xDA05, 0xD261 };
uint16_t fm_tried[FM_TRIES];             /* what came of each: how strong, a station, ready; the last bit: it finished tuning */
uint8_t fm_clock;                        /* the one in use */
#endif

static int byte(int v)                   /* 0 to 255 is sent; -1 reads one and wants more, -2 reads the last */
{
    int got = 0;
    for (int i = 7; i >= 0; i--) {
        int d = v < 0 ? 2 : v >> i & 1;
        w(0, d);
        w(1, d);
        got = got << 1 | board_fm_read();
    }
    int a = v >= 0 ? 2 : v == -2;
    w(0, a);
    w(1, a);
    if (v >= 0 && board_fm_read()) { missed = 1; if (fm_deaf < 255) fm_deaf++; }      /* it pulls the wire down to say it heard */
    w(0, a);
    board_service();                     /* the GPS and the cable wait for nobody */
    return got;
}
static void begin(int how) { w(1, 1); w(1, 0); w(0, 0); byte(how); }
static void end(void) { w(0, 0); w(1, 0); w(1, 1); }

static void chip(uint16_t how, int freq) /* freq in 0.1 MHz; 0 = only the first register */
{
    uint16_t r[4] = { how, (uint16_t)((freq - 760) << 6 | 0x18), 0x0400, 0x888F };      /* 76 to 108 MHz; most sound: the knob sets it */
#ifndef K5PLUS
    r[0] = (uint16_t)((how & ~0x0C74) | (clocks[fm_clock] & 0x0C74));
#endif
    for (int t = 0; t < 3; t++) {        /* again if it missed any of it */
        missed = 0;
        begin(0x20);
        for (int i = 0; i < (freq ? 4 : 1); i++) { byte(r[i] >> 8); byte(r[i] & 255); }
        end();
        if (!missed) return;
    }
}

#ifndef K5PLUS
static void wake(void)                   /* whatever it was in the middle of is over, and it starts afresh */
{
    for (int i = 0; i < 10; i++) { w(0, 1); w(1, 1); }
    begin(0x20);
    byte(0);
    byte(2);                             /* reset, in register 2 */
    end();
}

static void number(void)                 /* register 0, by its other address: read only to be told */
{
    begin(0x22);
    byte(0);
    w(0, 1);
    begin(0x23);
    int v = byte(-1) << 8;
    fm_facts[0] = (uint16_t)(v | byte(-2));
    end();
}
#endif

static uint32_t status(void)
{
    uint32_t v = 0;
    begin(0x21);
    for (int i = 0; i < 4; i++) v = v << 8 | (uint32_t)byte(i < 3 ? -1 : -2);
    end();
    return v;
}

#ifdef K5PLUS
#define TRYING 0
#else
#define TRYING (trying && on == 2)
#endif
void fm_poll(ui_t *u, uint32_t now)
{
    static uint8_t on, loud, seeking;    /* on: 1 just switched on, 2 settled */
    static uint16_t at;
    static uint32_t t, looked;
    int play = u->fm && u->screen == SC_FM && !u->live;
    if (!play && !on) return;
    if (!u->fm) {
#ifndef K5PLUS
        u->fm_trying = 0;
#endif
        board_fm_sound(0);
        chip(OFF, 0);
        on = loud = seeking = 0;
        at = 0;
        return;
    }
#ifndef K5PLUS
    static uint8_t trying, done;         /* trying: 1 to FM_TRIES, one more than the clock being tried */
    static uint16_t top;
    static uint8_t best;
    if (!on && !trying) fm_deaf = 0;
    if (trying && on == 2 && now - t > 400) {
        uint32_t s = status();
        fm_facts[1] = (uint16_t)(s >> 16);
        fm_facts[2] = (uint16_t)s;
        int k = trying - 1, score = (int)(s >> 9 & 127) + (s & 0x100 ? 128 : 0) + (s & 0x80 ? 32 : 0) + (s >> 30 & 1 ? 32 : 0);
        fm_tried[k] = (uint16_t)((s & 0xFF80) | (s >> 30 & 1));
        if (!k) number();
        if (!k || score > top) { top = (uint16_t)score; best = (uint8_t)k; }
        if ((!k && (s >> 30 & 1)) || ++trying > FM_TRIES) { fm_clock = best; trying = 0; done = 1; u->fm_dead = !top; }
        else fm_clock = (uint8_t)(trying - 1);
        if (k || trying) { on = 0; at = 0; }                     /* start again, with the next one or the best */
        u->changed++;
    }
    if (!on && !done && !trying) { trying = 1; fm_clock = 0; }
    u->fm_trying = trying > 1;
    if (!on) { wake(); on = 3; t = now; return; }
    if (on == 3) { if (now - t < 60) return; on = 0; }
#endif
    if (!on || (on == 1 && now - t > 100) || (on == 2 && at != u->fm_at)) {      /* twice at the start: its clock needs a moment */
        at = u->fm_at;
        chip(loud ? PLAY : MUTE, at);
        on = on ? 2 : 1;
        seeking = 0;
        t = now;
    }
    if (TRYING) return;
    if (on == 2 && u->fm_seek && !seeking) { board_fm_sound(0); loud = 0; chip(SEEK, 0); seeking = 1; t = now; }
    int want = play && on == 2 && !seeking && now - t > 60 && !TRYING;
    if (want != loud) { loud = (uint8_t)want; chip(loud ? PLAY : MUTE, at); board_fm_sound(loud); }
    if (on != 2 || now - looked < 100) return;
    looked = now;
    uint32_t s = status();
    fm_facts[1] = (uint16_t)(s >> 16);
    fm_facts[2] = (uint16_t)s;
    int m = (int)(s >> 9 & 127) / 6;
    u->fm_meter = (uint8_t)(m > 10 ? 10 : m);
    u->fm_station = s >> 8 & 1;
    if (!seeking) return;
    if ((s >> 30 & 1) || now - t > 6000) {
        int f = (int)(s >> 16 & 1023) + 760;
        if ((s >> 30 & 1) && f >= FM_LOW && f <= FM_HIGH) u->fm_at = (uint16_t)f;
        u->fm_seek = 0;
        at = 0;                          /* tune to it the plain way */
    }
}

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
#define FM_POWER(on)
#else
#define PACE 10                          /* as Baofeng's firmware does it */
#define WARM 600                         /* ms from power to the first word: the pin that picks the sound also feeds this chip */
#define FM_POWER(on) board_fm_power(on)
#endif
static void w(int ck, int d) { board_fm_wire(ck, d); delay_us(PACE); }      /* d: 2 = let go, so that the chip can answer */

uint16_t fm_facts[2];                    /* for the PC: its two status registers: tuned, and how strong */
uint8_t fm_deaf;                         /* how many bytes it did not say it heard */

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
    if (v >= 0 && board_fm_read() && fm_deaf < 255) fm_deaf++;      /* it pulls the wire down to say it heard */
    w(0, a);
    board_service();                     /* the GPS and the cable wait for nobody */
    return got;
}
static void begin(int how) { w(1, 1); w(1, 0); w(0, 0); byte(how); }
static void end(void) { w(0, 0); w(1, 0); w(1, 1); }

static void chip(uint16_t how, int freq) /* freq in 0.1 MHz; 0 = only the first register */
{
    uint16_t r[4] = { how, (uint16_t)((freq - 760) << 6 | 0x18), 0x0400, 0x888F };      /* 76 to 108 MHz; most sound: the knob sets it */
    for (int t = 0; t < 3; t++) {        /* again if it missed any of it */
        int was = fm_deaf;
        begin(0x20);
        for (int i = 0; i < (freq ? 4 : 1); i++) { byte(r[i] >> 8); byte(r[i] & 255); }
        end();
        if (fm_deaf == was) return;
    }
}

static uint32_t status(void)
{
    uint32_t v = 0;
    begin(0x21);
    for (int i = 0; i < 4; i++) v = v << 8 | (uint32_t)byte(i < 3 ? -1 : -2);
    end();
    return v;
}

void fm_poll(ui_t *u, uint32_t now)
{
    static uint8_t on, loud, seeking, finding;    /* on: 1 just switched on, 2 settled */
    static uint16_t at;
    static uint32_t t, looked;
    int play = u->fm && u->screen == SC_FM && !u->live;
    if (!play && !on) return;
    if (!u->fm) {
        board_fm_sound(0);
        chip(OFF, 0);
        FM_POWER(0);
        on = loud = seeking = 0;
        at = 0;
        return;
    }
#ifndef K5PLUS
    if (!play) {                         /* a call, or talking: the sound switch goes to the radio chip, and this one loses its power */
        board_fm_sound(0);
        board_fm_power(0);
        on = loud = seeking = 0;
        return;
    }
    if (board_fm_lost() && on) on = loud = seeking = 0;
    if (!on) { fm_deaf = 0; board_fm_power(1); on = 3; t = now; return; }
    if (on == 3) { if (now - t < WARM) return; on = 0; }
#endif
    if (!on || (on == 1 && now - t > 100) || (on == 2 && at != u->fm_at)) {      /* twice at the start: its clock needs a moment */
        at = u->fm_at;
        chip(loud ? PLAY : MUTE, at);
        on = on ? 2 : 1;
        seeking = 0;
        t = now;
    }
#ifndef UV22
    if (on == 2 && u->fm_seek && !seeking) { board_fm_sound(0); loud = 0; chip(SEEK, 0); seeking = 1; t = now; }
#endif
    int want = play && on == 2 && !seeking && now - t > 60 && !finding;
    if (want != loud) { loud = (uint8_t)want; chip(loud ? PLAY : MUTE, at); board_fm_sound(loud); }
    if (on != 2 || now - looked < 100 || (finding && now - t < 70)) return;
    looked = now;
    uint32_t s = status();
    fm_facts[0] = (uint16_t)(s >> 16);
    fm_facts[1] = (uint16_t)s;
    int m = (int)(s >> 9 & 127) / 6;
    u->fm_meter = (uint8_t)(m > 10 ? 10 : m);
    u->fm_station = s >> 8 & 1;
#ifdef UV22
    /* The owner's radio didn't seek when the chip was asked to, so Kraken looks for itself: a tenth at a time, until the signal has
     * risen to a station and begins to fall again. */
    static uint16_t from;
    static uint8_t was, rose;
    int r = (int)(s >> 9 & 127), up = u->fm_at >= FM_HIGH ? FM_LOW : u->fm_at + 1;
    if (!u->fm_seek) { finding = 0; return; }
    if (!finding) { finding = 1; from = u->fm_at; rose = 0; }
    else if (rose && r <= was) { u->fm_at = u->fm_at <= FM_LOW ? FM_HIGH : (uint16_t)(u->fm_at - 1); u->fm_seek = finding = 0; return; }
    else {
        rose = r > was && r >= 20 && (u->fm_station || r >= 35);
        if (u->fm_at == from) { u->fm_seek = finding = 0; return; }       /* all the way round */
    }
    was = (uint8_t)r;
    u->fm_at = (uint16_t)up;
#else
    if (!seeking) return;
    if ((s >> 30 & 1) || now - t > 6000) {
        int f = (int)(s >> 16 & 1023) + 760;
        if ((s >> 30 & 1) && f >= FM_LOW && f <= FM_HIGH) u->fm_at = (uint16_t)f;
        u->fm_seek = 0;
        at = 0;                          /* tune to it the plain way */
    }
#endif
}

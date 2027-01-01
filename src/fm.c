/* Two wires, as Baofeng's firmware drives them on both boards of the UV-17 Pro GPS and as Capsule+ does on the UV-K5 Plus.
 * Written from register 2 on, read from register 10 on. */
#include "fm.h"
#include "board.h"

#define PLAY 0xD265                      /* sound on, stereo, bass, upward, the board's clock, on */
#define MUTE 0x9265
#define SEEK 0xD365
#define OFF 0x9264

static void w(int ck, int d) { board_fm_wire(ck, d); delay_us(5); }      /* d: 2 = let go, so that the chip can answer */

uint16_t fm_facts[3];                    /* for the PC: the chip's number, and its two status registers: tuned, and how strong */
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
    begin(0x20);
    for (int i = 0; i < (freq ? 4 : 1); i++) { byte(r[i] >> 8); byte(r[i] & 255); }
    end();
}

#ifndef K5PLUS
static void wake(void)                   /* whatever it was in the middle of is over, and it starts afresh */
{
    fm_deaf = 0;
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

void fm_poll(ui_t *u, uint32_t now)
{
    static uint8_t on, loud, seeking;    /* on: 1 just switched on, 2 settled */
    static uint16_t at;
    static uint32_t t, looked;
    int play = u->fm && u->screen == SC_FM && !u->live;
    if (!play && !on) return;
    if (!u->fm) {
        board_fm_sound(0);
        chip(OFF, 0);
        on = loud = seeking = 0;
        at = 0;
        return;
    }
#ifndef K5PLUS
    if (!on) { wake(); on = 3; t = now; return; }
    if (on == 3) { if (now - t < 60) return; number(); on = 0; }
#endif
    if (!on || (on == 1 && now - t > 100) || (on == 2 && at != u->fm_at)) {      /* twice at the start: its clock needs a moment */
        at = u->fm_at;
        chip(loud ? PLAY : MUTE, at);
        on = on ? 2 : 1;
        seeking = 0;
        t = now;
    }
    if (on == 2 && u->fm_seek && !seeking) { board_fm_sound(0); loud = 0; chip(SEEK, 0); seeking = 1; t = now; }
    int want = play && on == 2 && !seeking && now - t > 60;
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

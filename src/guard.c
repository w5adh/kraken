/* A warning starts with three bursts of data, each about a second long and a second apart, then a 1050 Hz tone for
 * 8 to 10 seconds, then the voice. Data and tone are both loud and perfectly even, which speech never is for long. So the
 * radio looks in about once a second for a twelfth of a second, and stays only when the sound is loud and even. Catching
 * the first or second burst leaves another one to read. If all three are missed, the tone alone still raises the alarm. */
#include "guard.h"
#include "atlas.h"
#include "board.h"
#include "rf.h"
#include "storm.h"

#define LOOK_EVERY 1000                  /* with the look itself this is short enough that the first burst or the second is always caught */
#define EVEN 3                           /* decibels between the loudest and quietest of eight readings */

enum { OFF, SURVEY, LOOK, STAY, SIREN, VOICE };
static struct {
    uint8_t stage, chan, best, misses, clean, n, begun, had, ready, loud, warm, known;
    uint8_t lv[8];
    uint8_t peak;
    int16_t best_v;
    uint32_t next, t0, t_lv, run, even, burst, surveyed;
} g;
uint16_t guard_facts[6];

static uint32_t freq_of(int c) { return 16240000u + (uint32_t)c * 2500u; }

int guard_busy(void) { return g.stage != OFF; }

static int leave(uint32_t next)
{
    if (g.stage == SIREN) rf_tone(0);
    else if (g.stage > SURVEY) rf_data_off();
    board_audio(0);
    g.stage = OFF;
    g.next = next;
    return 0;
}

void guard_stop(ui_t *u)
{
    if (g.stage == OFF) return;
    leave(u->now + LOOK_EVERY);
    u->storm_say = 0;
}

static void sample(uint32_t now)         /* keeps the last eight readings, and how long they have been loud and even */
{
    if (now - g.t_lv < 6) return;
    g.t_lv = now;
    for (int i = 7; i; i--) g.lv[i] = g.lv[i - 1];
    g.lv[0] = (uint8_t)rf_level();
    if (g.n < 8) g.n++;
    guard_facts[4] = g.lv[0];
    if (g.n < 8) return;
    int lo = 127, hi = 0;
    for (int i = 0; i < 8; i++) { if (g.lv[i] < lo) lo = g.lv[i]; if (g.lv[i] > hi) hi = g.lv[i]; }
    if (hi > g.peak) g.peak = (uint8_t)hi;
    guard_facts[5] = g.peak;
    if (hi - lo <= EVEN && hi + 9 >= g.peak && hi > 8) { if (!g.run) g.run = now ? now : 1; g.even = now; }
    else g.run = 0;
}

static void arm(const ui_t *u) { rf_data_on(u->wx_flip == 2); storm_burst(); g.begun = 0; }

static int finish(ui_t *u, uint32_t now) /* the code or the tone is in: say so */
{
    alert_t a;
    char *p = (char *)&a;
    for (unsigned i = 0; i < sizeof a; i++) p[i] = 0;
    if (!storm_ready() || !storm_result(county, &a)) { a.kind = AL_WARNING; a.mine = 1; }
    else guard_facts[3]++;
    a.at = now;
    int sound = ui_alert(u, &a);
    if (!sound) return leave(now + 15000);
    rf_data_off();
    g.stage = SIREN;
    g.loud = a.kind == AL_WARNING;
    g.t0 = now;
    u->storm_say = 1;
    return 1;
}

int guard_poll(ui_t *u, uint32_t now)
{
    if (u->trial == 1) {                 /* the alarm, to hear what it is like */
        u->trial = 2;
        if (g.stage == OFF) rf_guard(freq_of(g.best)); else if (g.stage > SURVEY) rf_data_off();
        g.stage = SIREN;
        g.loud = 1;
        g.t0 = now;
        u->storm_say = 1;
        return 1;
    }
    if (g.stage == OFF) {
        if (!u->storm) { g.surveyed = 0; u->wx_meter = 0; return 0; }
        if ((int32_t)(now - g.next) < 0) return 0;
        if (!g.surveyed || now - g.surveyed > 600000 || g.misses > 4) {
            g.stage = SURVEY;
            g.chan = 0;
            g.best_v = -1;
            g.surveyed = now ? now : 1;
            g.misses = 0;
            g.peak = 0;
            rf_guard(freq_of(0));
        } else if (g.best_v < 0) { g.next = now + 1000; if (now - g.surveyed > 30000) g.surveyed = 0; return 0; }
        else {
            g.stage = LOOK;
            g.n = 0;
            g.run = 0;
            if (++g.warm > 60) { g.warm = 0; if (g.peak) g.peak--; }
            guard_facts[0]++;
            rf_guard(freq_of(g.best));
            storm_new();
            arm(u);
        }
        g.t0 = g.t_lv = now;
        return 1;
    }
    if (!u->storm && g.stage < SIREN) return leave(now);

    if (g.stage == SURVEY) {             /* the strongest of the seven */
        if (now - g.t0 < 14) return 1;
        if (rf_signal() && rf_strength() > g.best_v) { g.best_v = (int16_t)rf_strength(); g.best = g.chan; }
        if (++g.chan < 7) { rf_guard(freq_of(g.chan)); g.t0 = now; return 1; }
        u->wx_chan = g.best;
        u->wx_meter = (uint8_t)(g.best_v < 0 ? 0 : ui_bars(g.best_v) + 1);
        return leave(now + 300);
    }

    if (g.stage == SIREN) {
        uint32_t t = now - g.t0;
        int on = g.loud ? 1 : (t < 200 || (t > 350 && t < 550));
        if (u->storm_say != 1 || t > (g.loud ? 9000u : 800u)) {
            chan_t c;
            char *p = (char *)&c;
            for (unsigned i = 0; i < sizeof c; i++) p[i] = 0;
            rf_tone(0);
            rf_guard(freq_of(g.best));
            g.stage = VOICE;
            if (!u->storm_say || (u->trial && !u->wx_meter)) { u->storm_say = 0; return leave(now + 15000); }
            c.rx = freq_of(g.best);
            rf_sound(&c, 1);
            u->storm_say = 2;
            g.t0 = now;
            return 1;
        }
        rf_tone(!on ? 0 : t / 300 & 1 ? 1500 : 1000);
        return 1;
    }
    if (g.stage == VOICE) {              /* the announcer, until a key or three minutes */
        if (u->storm_say == 2 && now - g.t0 < 180000) return 1;
        u->storm_say = 0;
        return leave(now + 1000);
    }

    uint8_t b[16];
    int k = now - g.t0 < 12 ? 0 : rf_data(b);
    if (now - g.t0 >= 20) sample(now);
    if (k < 0) { guard_facts[2]++; storm_burst(); g.begun = 1; }
    if (k > 0) { g.begun = 1; storm_bytes(b, k); }

    if (g.stage == LOOK) {
        if (now - g.t0 < 20) return 1;
        if (g.n < 2 && !rf_signal()) { g.misses++; return leave(now + LOOK_EVERY); }
        if (!g.run && !g.begun) {
            if (g.n < 8) return 1;
            g.misses = 0;
            return leave(now + LOOK_EVERY);
        }
        g.misses = 0;
        guard_facts[1]++;
        g.stage = STAY;
        g.t0 = g.even = g.burst = now;
        g.had = g.ready = g.clean = 0;
        return 1;
    }

    /* STAY */
    uint32_t run = g.run ? now - g.run : 0;
    if (run > 250) g.had = 1;
    if (storm_ready() > g.ready) { g.ready = (uint8_t)storm_ready(); g.burst = now; g.known = 1; arm(u); }
    if (g.had && !g.run && now - g.even > 150) {          /* a burst went by */
        if (!g.begun && g.clean && !g.known) u->wx_flip = u->wx_flip == 2 ? 1 : 2;   /* it was all there but didn't begin: try the other way up */
        g.had = 0;
        g.clean = 1;                     /* listening since before the next one */
        arm(u);
    }
    int tone = run > 2500 && (g.ready || run > 4800);
    if (g.ready == 3 || tone || (g.ready && now - g.burst > 2200 + (g.begun ? 2500 : 0))) return finish(u, now);
    if (!g.ready && !g.clean && now - g.t0 > 450 && !g.had && !g.begun && now - g.even > 250 && now - g.t0 < 900) return leave(now + LOOK_EVERY);
    if (now - g.even > 1900 || now - g.t0 > 30000) return leave(now + LOOK_EVERY);
    return 1;
}

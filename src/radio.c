/* What the radio does from moment to moment: listen, dual watch, scan, band scope. */
#include "radio.h"
#include "board.h"
#include "rf.h"

#define SETTLE 14                        /* ms from tuning to a trustworthy reading */
#define TONE_WAIT 260                    /* ms to let a tone be recognized once there is a signal */
#define DWELL 60                         /* ms on a quiet side in dual watch */
#define HANG 2500                        /* ms to stay after a call before moving on */
#define TALK_MAX 180000                  /* ms: the longest single transmission */
#define FADE 180                         /* ms without signal that ends a call */

static struct {
    chan_t c;
    uint8_t side, live, tuned, sending;
    uint32_t t_send;
    uint8_t zone, chan;
    uint32_t t_tune, t_signal, t_start, t_end;
    uint8_t scope_at, changed, open;
    int16_t strength;
} r;

static void go(ui_t *u, int side, uint32_t now)
{
    r.side = (uint8_t)side;
    r.zone = u->zone[side];
    r.chan = u->chan[side];
    ui_channel(u, side, &r.c);
    rf_squelch(u->squelch);
    r.changed = u->changed;
    r.open = 0;
    rf_sound(&r.c, 0);
    rf_tune(&r.c);
    r.t_tune = now;
    r.t_signal = 0;
    r.live = 0;
    r.tuned = 1;
}

static void quiet(ui_t *u, uint32_t now)
{
    if (r.live) { rf_sound(&r.c, 0); r.t_end = now; ui_heard(u, r.zone, r.chan, r.t_start, r.t_signal); }
    r.live = 0;
    if (u->screen == SC_RX) u->screen = SC_HOME;
}

static int bars(int s)                   /* a rough S reading; not yet checked against a real signal */
{
    int v = (s - 104) / 7;
    return v < 0 ? 0 : v > 10 ? 10 : v;
}

static void scope(ui_t *u, uint32_t now)
{
    static uint8_t waiting;
    if (r.tuned) { quiet(u, now); if (r.open) rf_sound(&r.c, 0); r.open = 0; r.tuned = 0; r.scope_at = 0; waiting = 0; for (int i = 0; i < SCOPE_N; i++) u->scope[i] = 0; }
    if (!waiting) {
        rf_tune_raw(u->scope_mid - SCOPE_HALF + r.scope_at * 2500u);
        r.t_tune = now;
        waiting = 1;
        return;
    }
    if (now - r.t_tune < 10) return;
    int v = (rf_strength() - 90) * 54 / 160;
    u->scope[r.scope_at] = (uint8_t)(v < 0 ? 0 : v > 54 ? 54 : v);
    r.scope_at = (r.scope_at + 1) % SCOPE_N;
    if (!r.scope_at) ui_scope_done(u);
    waiting = 0;
}

static int scan_on(ui_t *u)              /* the next channel that isn't left out; 0 = there is none */
{
    int a = u->active, n = store_count(u->zone[a]);
    for (int i = 0; i < n; i++) {
        u->chan[a] = (uint8_t)((u->chan[a] + 1) % n);
        if (!ui_skipped(u, u->zone[a], u->chan[a])) return 1;
    }
    return 0;
}

void radio_init(void)
{
    rf_calibrate();
    rf_init();
    r.tuned = 0;
}

static int send(ui_t *u, uint32_t now)   /* 1 while transmitting, or while PTT is held for nothing */
{
    if (r.sending && u->screen != SC_TX) {
        rf_send_end();
        r.sending = 0;
        r.tuned = 0;
        r.t_end = now | 1;               /* stay on this side for the reply */
    }
    if (u->screen == SC_LOCKED && u->refused == REF_TIME) return 1;
    if (u->screen != SC_TX) return 0;
    if (!r.sending) {
        chan_t c;
        quiet(u, now);
        u->screen = SC_TX;
        ui_channel(u, u->active, &c);
        if (!ui_can_transmit(&c) || !rf_send(&c)) {
            u->refused = REF_BAND;
            u->screen = SC_LOCKED;
            return 0;
        }
        r.sending = 1;
        r.t_send = now;
    }
    u->seconds = (uint16_t)((now - r.t_send) / 1000);
    if (now - r.t_send >= TALK_MAX) { u->refused = REF_TIME; u->screen = SC_LOCKED; return send(u, now); }
    return 1;
}

void radio_stop(void)
{
    if (r.sending) rf_send_end();
    r.sending = 0;
    if (r.live || r.open) rf_sound(&r.c, 0);
    r.live = r.open = 0;
    r.tuned = 0;
}

void radio_poll(ui_t *u, uint32_t now)
{
    ui_tick(u, now);
    if (send(u, now)) return;
    if (u->screen == SC_START) return;
    if (u->screen == SC_SCOPE) { scope(u, now); return; }

    if (!r.tuned) { go(u, u->active, now); return; }
    if (u->single && r.side != u->active) { quiet(u, now); go(u, u->active, now); return; }
    if (r.zone != u->zone[r.side] || r.chan != u->chan[r.side]) {     /* the user moved this side */
        quiet(u, now);
        go(u, r.side, now);
        return;
    }
    if (r.changed != u->changed) { int s = r.side; quiet(u, now); go(u, s, now); return; }
    if (u->scanning && !u->monitor && ui_skipped(u, u->zone[u->active], u->chan[u->active]) && scan_on(u)) { quiet(u, now); go(u, u->active, now); return; }
    if (u->monitor && r.side != u->active) { quiet(u, now); go(u, u->active, now); return; }
    if (now - r.t_tune < SETTLE) return;
    if (u->monitor) {                                     /* whatever is there, noise too; not a call */
        if (!r.open) { quiet(u, now); rf_sound(&r.c, 1); r.open = 1; }
        return;
    }
    if (r.open) { rf_sound(&r.c, 0); r.open = 0; r.t_tune = now; return; }

    int open = rf_open(&r.c);
    r.strength = (int16_t)rf_strength();
    if (r.live) {
        if (open) r.t_signal = now;
        else if (now - r.t_signal > FADE) { quiet(u, now); return; }
        u->meter = (uint8_t)bars(r.strength);
        u->seconds = (uint16_t)((now - r.t_start) / 1000);
        if (u->screen == SC_HOME) { u->screen = SC_RX; u->rx_side = r.side; }
        return;
    }
    if (open) {
        r.live = 1;
        r.t_start = r.t_signal = now;
        rf_sound(&r.c, 1);
        return;
    }
    /* A carrier whose tone is not known yet earns a longer look. */
    if (r.c.rx_tone && (rf_read(0x0C) & 2) && now - r.t_tune < TONE_WAIT) return;
    if (now - r.t_tune < DWELL || (r.t_end && now - r.t_end < HANG)) return;
    r.t_end = 0;
    if (u->scanning) {
        scan_on(u);
        go(u, u->active, now);
    } else if (!u->single) go(u, r.side ^ 1, now);
}

int radio_live(void) { return r.live; }

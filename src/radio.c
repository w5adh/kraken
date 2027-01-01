/* What the radio does from moment to moment: listen, dual watch, scan, band scope. */
#include "radio.h"
#include "board.h"
#include "rf.h"
#include "guard.h"

#define SETTLE 14                        /* ms from tuning to a trustworthy reading */
#define TONE_WAIT 260                    /* ms to let a tone be recognized once there is a signal */
#define DWELL 60                         /* ms on a quiet channel in a scan */
#define WATCH 120                        /* ms on a quiet side in dual watch */
#define LOOK 400                         /* ms where something is nearly strong enough: the squelch takes its time to open for a weak signal */
#define HANG 2500                        /* ms to stay after a call before moving on */
#ifdef K5PLUS
#define FM_STILL 0
#else
#define FM_STILL u->fm                   /* on this board every retuning is heard as a pop in the broadcast sound, so it stays on the side in use */
#endif
#define TALK_MAX 180000                  /* ms: the longest single transmission */
#define FADE 180                         /* ms without signal that ends a call */

static struct {
    chan_t c;
    uint8_t side, live, tuned, sending;
    uint32_t t_send;
    uint8_t zone, chan;
    uint32_t t_tune, t_signal, t_start, t_end;
    uint8_t scope_at, changed, open, guest;
    int16_t strength;
    uint8_t mail;                        /* sending where you are: 1 the carrier alone, 2 the message, 3 done */
    uint32_t t_mail, t_last;
    ui_t *ui;
} r;

static void go(ui_t *u, int side, uint32_t now)
{
    r.side = (uint8_t)side;
    r.zone = u->zone[side];
    r.chan = u->chan[side];
    ui_channel(u, side, &r.c);
    rf_squelch(u->tuned && u->tune_from == SC_SAT && u->squelch > 1 ? 1 : u->squelch);      /* satellites are faint */
    r.changed = u->changed;
    r.guest = u->tuned;
    r.open = 0;
    rf_sound(&r.c, 0);
    rf_tune(&r.c);
    if (u->me && !(u->tuned && u->tune_from == SC_SAT)) rf_mail_on();
    r.t_tune = now;
    r.t_signal = 0;
    r.live = 0;
    r.tuned = 1;
}

static void quiet(ui_t *u, uint32_t now)
{
    if (r.live) { rf_sound(&r.c, 0); r.t_end = now; if (!r.guest) ui_heard(u, r.zone, r.chan, r.t_start, r.t_signal); }
    r.live = u->live = 0;
    if (u->screen == SC_RX) u->screen = SC_HOME;
}

int ui_bars(int s)                       /* a rough S reading; not yet checked against a real signal */
{
    int v = (s - 104) / 7;
    return v < 0 ? 0 : v > 10 ? 10 : v;
}

static void scope(ui_t *u, uint32_t now)
{
    static uint8_t waiting;
    if (r.tuned) { quiet(u, now); if (r.open) rf_sound(&r.c, 0); r.open = 0; r.tuned = 0; r.scope_at = 0; waiting = 0; }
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
    else if (r.scope_at == SCOPE_N / 2) ui_scope_row(u);
    waiting = 0;
}

/* The bars are 25 kHz apart. This measures around one in steps of 2.5 kHz with the narrow filter, takes the middle of
 * the strong part and rounds it to a frequency people use. */
static void pinpoint(ui_t *u, uint32_t now)
{
    static int16_t v[17];
    static uint8_t at, waiting;
    static uint32_t mid;
    static uint8_t job;
    if (r.tuned) { quiet(u, now); if (r.open) rf_sound(&r.c, 0); r.open = r.tuned = 0; }
    if (!mid || job != u->changed) { job = u->changed; at = waiting = 0; mid = u->tune.rx; }
    if (!waiting) {
        rf_tune_narrow(mid - 2000u + at * 250u);
        r.t_tune = now;
        waiting = 1;
        return;
    }
    if (now - r.t_tune < 10) return;
    v[at] = (int16_t)rf_strength();
    waiting = 0;
    if (++at < 17) return;
    at = 0;
    uint32_t was = mid;
    mid = 0;
    int top = 3;                                          /* within 12.5 kHz of the bar */
    for (int i = 4; i < 14; i++) if (v[i] > v[top]) top = i;
    int lo = top, hi = top;
    while (lo > 0 && v[lo - 1] > v[top] - 12) lo--;
    while (hi < 16 && v[hi + 1] > v[top] - 12) hi++;
    uint32_t f = was - 2000u + (uint32_t)(lo + hi) * 125u, five = (f + 250) / 500 * 500, twelve = (f + 625) / 1250 * 1250;
    uint32_t d5 = f > five ? f - five : five - f, d12 = f > twelve ? f - twelve : twelve - f;
    ui_tuned(u, f > 40000000 && d12 < d5 ? twelve : five);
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

/* ---- where you are, as a short message to your group ---- */

#define LEAD 800                         /* ms of carrier first: the others may be looking at another channel, or for storms */

static void mail_next(int step, uint32_t now) { r.mail = (uint8_t)step; r.t_mail = now; }

static void mail_out(ui_t *u, uint32_t now)
{
    uint8_t b[16];
    ui_mail_out(u, b);
    rf_mail_send(b);
    mail_next(2, now);
}

static void mail_done(ui_t *u, uint32_t now)
{
    rf_send_end();
    rf_data_off();
    r.mail = r.tuned = 0;
    r.t_last = now | 1;
    r.t_end = now | 1;
    ui_mail_state(u, MAIL_SENT);
}

static int mail(ui_t *u, uint32_t now)   /* 1 while it is transmitting */
{
    uint32_t t = now - r.t_mail;
    if (r.mail == 1) { if (t >= LEAD) mail_out(u, now); return 1; }
    if (r.mail == 2) { if (rf_mail_sent() || t > 600) mail_next(3, now); return 1; }
    if (r.mail == 3) { if (t >= 40) mail_done(u, now); return 1; }
    if (u->mail != MAIL_WAIT) return 0;
    if (now - u->mail_at > 20000) { ui_mail_state(u, MAIL_BUSY); return 0; }
    if (!r.tuned || r.live || u->tuned || u->scanning || u->monitor || r.side != u->active || r.changed != u->changed || now - r.t_tune < 30 || rf_signal()) return 0;
    chan_t c;
    ui_channel(u, u->active, &c);
    if (u->no_transmit || !ui_can_transmit(&c) || !rf_send(&c)) { ui_mail_state(u, MAIL_NO); return 0; }
    ui_mail_state(u, MAIL_GOING);
    mail_next(1, now);
    return 1;
}

static int send(ui_t *u, uint32_t now)   /* 1 while transmitting, or while PTT is held for nothing */
{
    if (r.sending && u->screen != SC_TX) {
        if (u->share == 1 && u->me && u->placed && !u->tuned && u->refused != REF_TIME && u->mail == MAIL_IDLE && (!r.t_last || now - r.t_last > 30000)) {
            r.sending = 0;               /* still on the air: where you are goes out at the end of what you said */
            ui_mail_state(u, MAIL_GOING);
            mail_out(u, now);
            return 1;
        }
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
    if (r.sending || r.mail) rf_send_end();
    if (r.mail) ui_mail_state(r.ui, MAIL_IDLE);
    r.mail = 0;
    if (guard_busy()) guard_stop(r.ui);
    r.sending = 0;
    if (r.live || r.open) rf_sound(&r.c, 0);
    r.live = r.open = 0;
    r.tuned = 0;
}

void radio_poll(ui_t *u, uint32_t now)
{
    ui_tick(u, now);
    r.ui = u;
    if (r.mail) { mail(u, now); return; }
    if (guard_busy()) {
        int other = u->screen == SC_TX || u->screen == SC_LOCKED || u->screen == SC_SCOPE || u->monitor || (u->tuned && u->tune_find);
        if (other) guard_stop(u);
        else if (guard_poll(u, now)) return;
        r.tuned = 0;
        if (!u->single && !u->scanning && !u->tuned && !FM_STILL && !other) { go(u, r.side ^ 1, now); return; }
    }
    if (send(u, now)) return;
    if (u->screen == SC_START) return;
    if (u->screen == SC_SCOPE) { scope(u, now); return; }
    if (u->tuned && u->tune_find) { pinpoint(u, now); return; }

    if (u->trial == 1) { quiet(u, now); if (guard_poll(u, now)) { r.tuned = 0; return; } }
    if (!r.tuned) { go(u, u->active, now); return; }
    if ((u->single || u->tuned || FM_STILL) && r.side != u->active) { quiet(u, now); go(u, u->active, now); return; }
    if (r.zone != u->zone[r.side] || r.chan != u->chan[r.side]) {     /* the user moved this side */
        quiet(u, now);
        go(u, r.side, now);
        return;
    }
    if (u->tuned && r.guest && r.changed == u->changed && r.c.rx != u->tune.rx) { r.c.rx = u->tune.rx; rf_follow(r.c.rx); return; }
    if (r.changed != u->changed) { int s = r.side; quiet(u, now); go(u, s, now); return; }
    if (u->scanning && !u->monitor && ui_skipped(u, u->zone[u->active], u->chan[u->active]) && scan_on(u)) { quiet(u, now); go(u, u->active, now); return; }
    if (u->monitor && r.side != u->active) { quiet(u, now); go(u, u->active, now); return; }
    if (now - r.t_tune < SETTLE) return;
    if (u->me) { uint8_t b[16]; if (rf_mail_get(b)) ui_mail_in(u, b); if (mail(u, now)) return; }
    if (u->monitor) {                                     /* whatever is there, noise too; not a call */
        if (!r.open) { quiet(u, now); rf_sound(&r.c, 1); r.open = 1; }
        return;
    }
    if (r.open) { rf_sound(&r.c, 0); r.open = 0; r.t_tune = now; return; }

    int open = rf_open(&r.c);
    r.strength = (int16_t)rf_strength();
    if (u->tuned) u->meter = (uint8_t)ui_bars(r.strength);
    if (r.live) {
        if (open) r.t_signal = now;
        else if (now - r.t_signal > FADE) { quiet(u, now); return; }
        u->meter = (uint8_t)ui_bars(r.strength);
        u->seconds = (uint16_t)((now - r.t_start) / 1000);
        if (u->screen == SC_HOME) { u->screen = SC_RX; u->rx_side = r.side; }
        return;
    }
    if (open) {
        r.live = u->live = 1;
        r.t_start = r.t_signal = now;
        rf_sound(&r.c, 1);
        return;
    }
    /* A carrier whose tone is not known yet earns a longer look. */
    if (r.c.rx_tone && (rf_read(0x0C) & 2) && now - r.t_tune < TONE_WAIT) return;
    if (now - r.t_tune < (rf_near() ? LOOK : u->scanning ? DWELL : WATCH) || (r.t_end && now - r.t_end < HANG)) return;
    r.t_end = 0;
    if (!(u->tuned && u->tune_from == SC_SAT) && guard_poll(u, now)) { r.tuned = 0; return; }
    if (u->scanning) {
        scan_on(u);
        go(u, u->active, now);
    } else if (!u->single && !u->tuned && !FM_STILL) go(u, r.side ^ 1, now);
}

int radio_live(void) { return r.live; }

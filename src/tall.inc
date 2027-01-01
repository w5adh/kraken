/* The screens for a radio whose screen stands on end, 128 by 160 (UV-21). Each takes the place of the function of the same name in ui.c
 * or sats.inc. The extra height goes to the names: a town gets a line of its own, so callsigns always keep the largest letters. */

/*@logo*/
static void logo_at(int y)
{
    gfx_mask(0, y + 1, BODY_SIZE, kraken_body, T->acc);
    gfx_mask(2, y + 29, DARK_SIZE, kraken_dark, T->bg);
    gfx_mask(54, y + 36, EYE_SIZE, kraken_eye, T->hot);
}
static void logo(void) { logo_at(18); }

/* a name on two lines, 46 high: callsign and town, or one name in the middle of them */
static void name_two(int y, uint16_t c, uint16_t soft, const char *name)
{
    char call[NAME_LEN + 1], place[NAME_LEN + 1];
    if (ui_split(name, call, place)) {
        gfx_text(gfx_width(&font_name, call) <= INK_W ? &font_name : &font_long, INK, y, c, call);
        gfx_text(&font_town, INK, y + 28, soft, place);
    } else name_line(INK, INK_W, y + 7, c, name);
}

/*@draw_start*/
static void draw_start(void)
{
    logo_at(20);
    gfx_mask(MID - WORD_W / 2, 102, WORD_W, WORD_H, kraken_word, T->text);
    gfx_textc(&font_small, MID, 134, T->acc, KRAKEN_VERSION);
}

/*@home_panel*/
static void home_panel(const ui_t *u, int i, int y)
{
    chan_t c;
    char s[24];
    int on = u->active == i;
    uint16_t ink = on ? T->text : T->mut;
    ui_channel(u, i, &c);
    y = i ? 89 : 17;
    gfx_frame(LEFT, y, WIDE, 70, 9, on ? T->acc : T->line, on ? T->panel : T->low);
    name_two(y + 6, ink, on ? T->acc : T->mut, c.name);
    gfx_disc((INK + 6) * 16 + 8, (y + 58) * 16 + 8, 7 * 16, on ? T->acc : T->line);
    gfx_textc(&font_small, INK + 7, y + 53, on ? T->bg : T->text, i ? "B" : "A");
    freq(s, c.rx);
    gfx_text(&font_small, INK + 18, y + 53, ink, s);
    char *p = put(s, c.flags & CH_AM ? "AM " : reversed(u, i) ? "Rev " : "");
    put(p, !ui_can_transmit(&c) ? "Listen" : c.flags & CH_LOW ? "Low" : c.flags & CH_MID ? "Mid" : "High");
    gfx_textr(&font_small, INK + INK_W, y + 53, ink, s);
}

/*@home_single*/
static void home_single(const ui_t *u)
{
    chan_t c;
    char s[24];
    int i = u->active;
    ui_channel(u, i, &c);
    gfx_frame(LEFT, 17, WIDE, 142, 9, T->acc, T->panel);
    gfx_disc((INK + 6) * 16 + 8, 30 * 16 + 8, 7 * 16, T->acc);
    gfx_textc(&font_small, INK + 7, 25, T->bg, i ? "B" : "A");
    gfx_textr(&font_small, INK + INK_W, 25, T->mut, "Single watch");
    name_two(45, T->text, T->acc, c.name);
    freq(s, c.rx);
    gfx_rect(INK, 98, INK_W, 1, T->line);
    gfx_text(&font_town, INK, 104, T->text, s);
    gfx_textr(&font_small, INK + INK_W, 106, T->text, !ui_can_transmit(&c) ? "Listen" : c.flags & CH_LOW ? "Low" : c.flags & CH_MID ? "Mid" : "High");
    tone_text(s, &c);
    gfx_text(&font_small, INK, 124, T->mut, s);
    gfx_textr(&font_small, INK + INK_W, 124, T->mut, c.flags & CH_AM ? "AM" : reversed(u, i) ? "Rev" : "FM");
    gfx_text(&font_small, INK, 141, T->mut, store_zone_name(u->zone[i]));
}

/*@draw_call*/
static void draw_call(const ui_t *u)
{
    chan_t c;
    char s[24];
    int tx = u->screen == SC_TX, locked = u->screen == SC_LOCKED, side = u->screen == SC_RX ? u->rx_side : u->active;
    ui_channel(u, side, &c);
    status_bar(u);
    gfx_rrect(LEFT, 17, WIDE, 92, 9, tx || locked ? T->hot : T->acc);
    char *p = put(s, tx ? "Transmitting " : locked ? u->refused == REF_TIME ? "Stopped " : "Listen only " : "Receiving ");
    put(p, side ? "B" : "A");
    if (!tx && !locked && u->flipped && u->now - u->flipped < 2500) put(s, u->single ? "Single watch" : "Dual watch");
    gfx_text(&font_small, INK, 20, T->bg, s);
    if (!locked) { clock2(s, u->seconds / 60, u->seconds % 60, 1); gfx_textr(&font_small, INK + INK_W, 20, T->bg, s); }
    name_two(36, T->bg, T->bg, c.name);
    freq(s, tx ? c.tx : c.rx);
    gfx_text(&font_town, INK, 88, T->bg, s);
    tone_text(s, &c);
    gfx_textr(&font_small, INK + INK_W, 90, T->bg, s);
    if (locked) {
        gfx_textc(&font_town, MID, 118, T->text, "Not transmitting");
        gfx_textc(&font_small, MID, 138, T->mut, u->refused == REF_TIME ? "Talked over 3 minutes" : u->no_transmit ? "Calibration not found" : c.flags & CH_LISTEN ? "Unlock it in Channels" : "Receive-only channel");
        return;
    }
    meter(113, u->meter, tx ? T->hotarm : T->arm, tx ? T->hot : T->acc);
    gfx_text(&font_town, LEFT + 3, 138, T->text, tx ? "Power" : "Signal");
    if (tx) put(s, c.flags & CH_LOW ? "Low" : c.flags & CH_MID ? "Mid" : "High");
    else if (u->meter > 9) put(s, "S9+");
    else { s[0] = 'S'; num(s + 1, u->meter, 1); }
    gfx_textr(&font_town, LEFT + WIDE - 3, 138, tx ? T->hot2 : T->acc, s);
}

/*@draw_scope*/
static int bars(const uint8_t *v, int x)                  /* 48 bars over 124 pixels, in thirds */
{
    int t = x * 47 * 256 / 123, i = t >> 8, n = i < SCOPE_N - 1 ? i + 1 : i;
    return (v[i] * (256 - (t & 255)) + v[n] * (t & 255)) * 3 >> 8;
}
static void draw_scope(const ui_t *u)
{
    enum { FOOT = 92, HIGH = 44 };
    chan_t c;
    char s[16];
    int hit = pointed(u), real = hit < SCOPE_N, named = real && u->scope_zone < 254;
    mix_glow(u);
    if (named) store_get(u->scope_zone, u->scope_chan, &c);
    else store_get(u->zone[u->active], u->chan[u->active], &c);
    if (!named) freq(s, u->scope_mid + (uint32_t)(hit * 2500) - SCOPE_HALF);
    else freq(s, c.rx);
    if (real && !named) gfx_text(&font_name, LEFT + 3, 1, T->text, s);
    else name_line(LEFT + 3, WIDE - 6, 1, real ? T->text : T->mut, c.name);
    gfx_text(&font_small, LEFT + 3, 29, real ? T->acc : T->mut, !real ? "No signals" : named ? s : "Not saved");
    gfx_rrect(LEFT + WIDE - 40, 29, 40, 14, 7, T->acc);
    gfx_textc(&font_small, LEFT + WIDE - 20, 29, T->bg, "Tune");
    for (int y = FOOT - HIGH; y < FOOT; y++) {
        uint16_t *p = gfx_line(y);
        if (!p) continue;
        int up = FOOT - y, k = up * 22 / HIGH;
        for (int x = 0; x < 124; x++) {
            int at = (bars(u->scope, x) * HIGH * 2 / 290) + 1, top = (bars(u->peak, x) * HIGH * 2 / 290) + 1;
            if (up < at) p[LEFT + x] = glow[k * 2 + 10];
            else if (up == at) p[LEFT + x] = glow[k + 39];
            else if (up == top && up > 3) p[LEFT + x] = gfx_mix(T->bg, T->text, 9);
        }
    }
    for (int r = 0; r < FALL_N; r++) {
        uint16_t *p = gfx_line(FOOT + 1 + r);
        if (!p) continue;
        int k = u->fall_at - r;
        for (int x = 0; x < 124; x++) p[LEFT + x] = glow[bars(u->fall[k < 0 ? k + FALL_N : k], x) * 171 >> 8];
    }
    gfx_rect(LEFT, FOOT, WIDE, 1, T->line);
    if (real) for (int i = 0; i < 4; i++) gfx_rect(LEFT + hit * 123 / 47 - 3 + i, FOOT - 1 + i, 7 - 2 * i, 1, T->hot);
    freq(s, u->scope_mid - SCOPE_HALF);
    gfx_text(&font_small, LEFT, 146, T->mut, s);
    freq(s, u->scope_mid);
    gfx_textc(&font_small, MID, 146, T->acc, s);
    freq(s, u->scope_mid + SCOPE_HALF);
    gfx_textr(&font_small, LEFT + WIDE, 146, T->mut, s);
}

/*@draw_near*/
static void draw_near(const ui_t *u)
{
    char s[24], *p;
    rep_t r;
    if (!near_n) { header("Near me", 0); gfx_textc(&font_town, MID, 70, T->text, !atlas_reps ? "No list yet" : !u->placed ? WAITING : near_busy ? "Looking" : "None in 100 mi"); return; }
    int cur = u->cursor < near_n ? u->cursor : 0;
    p = put(num(s, (uint32_t)cur + 1, 1), " of ");
    num(p, near_n, 1);
    header("Near me", s);
    atlas_rep(near[cur].id, &r);
    gfx_rrect(LEFT, 17, WIDE, 88, 9, T->hot);
    gfx_text(gfx_width(&font_name, r.call) <= INK_W ? &font_name : &font_long, INK, 20, T->bg, r.call);
    miles(s, near[cur].tenths);
    gfx_text(&font_town, INK, 50, T->bg, s);
    gfx_text(&font_small, INK, 68, T->bg, r.town);
    compass(LEFT + WIDE - 26, 66, 18, near[cur].bearing, T->bg, T->hot, T->bg, T->text);
    freq(s, r.rx);
    gfx_text(&font_town, INK, 85, T->bg, s);
    if (r.tone >= 600) {
        p = num(s, r.tone / 10, 1);
        *p++ = '.';
        num(p, r.tone % 10, 1);
        gfx_textr(&font_small, INK + INK_W, 88, T->bg, s);
    }
    for (int i = 1; i < 3 && i < near_n; i++) {
        int k = (cur + i) % near_n, y = 107 + (i - 1) * 27;
        atlas_rep(near[k].id, &r);
        gfx_rrect(LEFT, y, WIDE, 25, 6, T->panel);
        gfx_text(&font_town, INK, y + 5, T->text, r.call);
        miles(s, near[k].tenths);
        gfx_textr(&font_small, INK + INK_W, y + 7, T->acc, s);
    }
}

/*@draw_alert*/
static void draw_alert(const ui_t *u)
{
    char s[44], *cut = 0;
    const alert_t *a = &u->alert[0];
    int night = u->theme == NIGHT, red = a->kind == AL_WARNING, flash = u->storm_say == 1 && u->now / 400 & 1;
    uint16_t fill = red ? WARN_RED : night ? T->hot2 : WARN_AMBER, ink = red && !night ? 0xFFFF : 0, band = red ? WARN_DARK : 0;
    uint16_t on_band = red && !night ? 0xFFFF : fill;
    if (night && red) on_band = 0xF800;
    if (flash) { uint16_t was = fill; fill = night ? 0 : 0xFFFF; ink = night ? T->text : was; band = was; on_band = fill; }
    gfx_clear(fill);
    if (!a->code[0]) put(s, "Listen to the radio");
    else if (!county_name(a->fips, s, 40)) put(s, "Your county");
    gfx_textc(gfx_width(&font_town, s) <= WIDE ? &font_town : &font_small, MID, 3, ink, s);
    loud(s, storm_what(a));
    int twister = s[0] == 'T' && s[1] == 'O';
    for (char *q = s; *q; q++) if (*q == ' ') cut = q;
    if (cut) *cut++ = 0;
    if (twister) {                                        /* a funnel over the word */
        static const int8_t f[6][2] = { { -25, 50 }, { -17, 38 }, { -14, 28 }, { -5, 19 }, { -4, 12 }, { -6, 7 } };
        for (int i = 0; i < 6; i++) gfx_rrect(MID + f[i][0], 21 + i * 6, f[i][1], 4, 2, ink);
    }
    for (int i = 0; i < (cut ? 2 : 1); i++) {
        const char *w = i ? cut : s;
        int y = cut ? 28 + i * 34 : 61;
        if (gfx_width(&font_huge, w) <= SEEN_W - 2) gfx_textc(&font_huge, MID, y - 1, ink, w);
        else fitted(MID, y, SEEN_W - 2, ink, w);
    }
    loud(s, storm_kind(a));
    gfx_rect(0, 97, LCD_W, 22, band);
    gfx_textc(&font_long, MID, 99, on_band, *s ? s : "ALERT");
    if (u->trial) put(s, "ONLY A TEST");
    else until(u, s, a);
    gfx_textc(&font_town, MID, 122, ink, s);
    gfx_textc(&font_small, MID, 143, ink, u->storm_say == 1 ? "Any key: stop siren" : u->storm_say ? "NOAA   " NO ": close" : NO ": close");
}

/*@draw_sat*/
static void draw_sat(const ui_t *u)
{
    char s[24], *p;
    const pass_t *q = &pass[sv.i];
    int mine = u->tuned && u->tune_from == SC_SAT, xr = LEFT + WIDE;
    sat_name(s, &sv.s);
    gfx_text(&font_name, LEFT + 2, 2, T->text, s);
    freq(s, mine ? u->tune.rx / 100 * 100 : sv.s.rx);
    gfx_text(&font_small, LEFT + 3, 30, mine ? T->acc : T->mut, s);
    if (mine) gfx_rrect(xr - 42, 30, 42, 14, 7, sv.armed ? T->hot : u->live ? T->acc : T->arm);
    gfx_textr(&font_small, xr - (mine ? 6 : 1), 30, !mine ? T->acc : sv.armed || u->live ? T->bg : T->text, sv.armed ? "Arm" : mine ? u->live ? "Heard" : "Tuned" : "Tune");
    if (!sv.t || (!sv.sky && !gl.fresh)) { gfx_textc(&font_town, MID, 80, T->text, !u->placed ? WAITING : "Working it out"); return; }
    if (sv.sky) draw_dome(); else draw_globe(u);
    int up = q->aos > 1 && sv.t >= q->aos && sv.t <= q->los;
    uint16_t ink = up ? T->bg : T->text;
    uint32_t n = up ? q->los - sv.t : q->aos - sv.t;
    gfx_rrect(LEFT, 133, WIDE, 26, 8, up ? n < 60 ? T->hot : T->acc : T->panel);
    if (q->aos < 2) { gfx_textc(&font_small, MID, 139, T->mut, q->aos ? "No pass for 2 days" : "Looking"); return; }
    gfx_text(&font_small, LEFT + 6, 139, ink, up ? "Ends" : "Starts");
    left(s, n);
    gfx_text(&font_town, LEFT + 10 + gfx_width(&font_small, up ? "Ends" : "Starts"), 137, ink, s);
    p = put(s, point((up ? sv.look.az / 100 : q->az_up) % 360));
    *p++ = ' ';
    num(p, (uint32_t)(up ? sv.look.el < 0 ? 0 : sv.look.el / 100 : q->peak), 1);
    int w = gfx_width(&font_town, s);
    gfx_text(&font_town, xr - 11 - w, 137, ink, s);
    degree(xr - 11, 137, ink, up ? n < 60 ? T->hot : T->acc : T->panel);
}

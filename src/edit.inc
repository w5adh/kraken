/* Typing a frequency, changing a channel, the broadcast radio, and your group: the screens and what the keys do there. */

int ui_digits(const ui_t *u)
{
    return (u->screen == SC_HOME && !u->pc) || u->screen == SC_TYPE || u->screen == SC_NAME || u->screen == SC_FM || u->screen == SC_SET || (u->screen == SC_TUNED && u->tune_from == SC_TYPE);
}

/* ---- a frequency, digit by digit ---- */

static int before_point(const ui_t *u) { return u->typed_n && u->typed[0] > 5 ? 2 : 3; }      /* 98.1, or 146.52 */

static int can_hear(uint32_t f)
{
    return (f >= 10800000 && f < 17400000) || (f >= 20000000 && f < 26000000) || (f >= 35000000 && f < 52000000);
}

static uint32_t typed_freq(const ui_t *u)                 /* in 10 Hz; 0 = not enough of it */
{
    uint32_t f = 0;
    int n = u->typed_n, m = before_point(u);
    if (n < m) return 0;
    for (int i = 0; i < m + 5; i++) f = f * 10 + (i < n ? u->typed[i] : 0);
    int last = u->typed[n - 1];
    return n == m + 3 && (last == 2 || last == 7) ? f + 50 : f;           /* 462.562 is short for 462.5625 */
}

static void type_start(ui_t *u, int what)
{
    u->type_for = (uint8_t)what;
    u->typed_n = u->type_bad = 0;
    u->screen = SC_TYPE;
}

static void draw_type(const ui_t *u)
{
    static const char *const title[] = { "Frequency", "Receive", "Transmit" };
    char s[12], *p = s;
    int m = before_point(u);
    for (int i = 0; i < m + 3 || i < u->typed_n; i++) {
        if (i == m) *p++ = '.';
        *p++ = i < u->typed_n ? (char)('0' + u->typed[i]) : '-';
    }
    *p = 0;
    header(title[u->type_for], 0);
    gfx_rrect(LEFT, 17, WIDE, 55, 8, T->panel);
    fitted(MID, 31, INK_W, T->text, s);
    gfx_textc(&font_small, MID, 78, u->type_bad ? T->hot2 : T->mut, u->type_bad ? "This radio can't hear that" : u->type_for == FOR_LISTENING ? "FM radio works too: 101.7" : u->type_for == FOR_TX ? "Up, Down: repeater offset" : "");
    gfx_textc(&font_small, MID, 94, T->mut, u->type_for == FOR_TX ? GO " alone: never talk" : "");
    gfx_textc(&font_small, MID, 110, T->mut, GO ": done   " NO ": erase");
}

static void clear_tune(ui_t *u)
{
    char *p = (char *)&u->tune;
    for (unsigned k = 0; k < sizeof u->tune; k++) p[k] = 0;
    u->tune_find = 0;
}

static chan_t vfo;                                        /* the last frequency typed or stepped to, with its offset and tone, until the radio is switched off */

static void vfo_at(ui_t *u, uint32_t f)
{
    clear_tune(u);
    freq(u->tune.name, f);
    u->tune.rx = u->tune.tx = f;
    u->tune.flags = f < 13600000 ? CH_AM : 0;
    listen_to(u, SC_TYPE);
}

static void fm_start(ui_t *u)
{
    if (u->tuned) { u->tuned = u->live = 0; u->changed++; }
    u->fm = 1;
    u->fm_seek = u->fm_save = u->typed_n = 0;
    u->scanning = u->monitor = 0;
    u->screen = SC_FM;
}

static void type_key(ui_t *u, int key)
{
    u->type_bad = 0;
    if (key >= KEY_DIGIT) {
        if (u->typed_n < (u->typed_n ? before_point(u) + 5 : 1)) u->typed[u->typed_n++] = (uint8_t)(key - KEY_DIGIT);
        return;
    }
    if (key == KEY_BACK) {
        if (u->typed_n) u->typed_n--;
        if (!u->typed_n) u->screen = u->type_for ? SC_EDIT : u->tuned ? SC_TUNED : SC_HOME;
        return;
    }
    if (u->type_for == FOR_TX && (key == KEY_UP || key == KEY_DOWN)) {    /* the usual offsets in the US */
        uint32_t f = u->ed.rx, off = f >= 40000000 ? 500000 : f >= 20000000 ? 160000 : 60000;
        f = key == KEY_UP ? f + off : f - off;
        if (!ui_in_band(f)) { u->type_bad = 1; return; }
        u->ed.tx = f;
        u->screen = SC_EDIT;
        return;
    }
    if (key != KEY_OK) return;
    uint32_t f = typed_freq(u);
    if (u->type_for == FOR_TX && !u->typed_n) { u->ed.tx = 0; u->screen = SC_EDIT; return; }
    if (u->type_for == FOR_LISTENING && f >= FM_LOW * 10000u && f <= FM_HIGH * 10000u) {
        u->fm_at = (uint16_t)((f + 5000) / 10000);
        fm_start(u);
        return;
    }
    if (!can_hear(f)) { u->typed_n = 0; u->type_bad = 1; return; }
    if (u->type_for == FOR_TX) { u->ed.tx = f; u->screen = SC_EDIT; return; }
    if (u->type_for == FOR_RX) {
        if (u->ed.tx == u->ed.rx) u->ed.tx = f;
        u->ed.rx = f;
        u->screen = SC_EDIT;
        return;
    }
    vfo_at(u, f);
}

static void vfo_key(ui_t *u, int key)                     /* on the VFO screen: the arrows step, and a number begins another frequency */
{
    chan_t *c = &u->tune;
    if (key > KEY_DIGIT) { type_start(u, FOR_LISTENING); type_key(u, key); return; }
    if (key != KEY_UP && key != KEY_DOWN) return;
    uint32_t by = c->rx < 30000000 ? 500 : 1250, f = key == KEY_UP ? c->rx + by : c->rx - by;
    if (!can_hear(f)) return;
    if (c->tx) c->tx += f - c->rx;                        /* the offset stays */
    c->rx = f;
    c->flags = (uint8_t)((c->flags & ~CH_AM) | (f < 13600000 ? CH_AM : 0));
    freq(c->name, f);
    u->live = 0;
    u->changed++;
}

#ifdef K5PLUS
static void vfo_start(ui_t *u)                            /* where it was last, or on the channel in use */
{
    chan_t c;
    if (vfo.rx) { u->tune = vfo; u->tune_find = 0; listen_to(u, SC_TYPE); return; }
    store_get(u->zone[u->active], u->chan[u->active], &c);
    vfo_at(u, can_hear(c.rx) ? c.rx : 14652000);
}
#endif

/* ---- a channel ---- */

enum { E_NAME, E_RX, E_TX, E_TONE, E_RXTONE, E_POWER, E_WIDTH, E_SCAN, E_SAVE, E_DELETE };
#define TONES 261                                         /* none, 50 of one kind, 105 digital codes, and those upside down */

static uint16_t tone_at(int i)
{
    static const uint16_t hz[50] = { 670, 693, 719, 744, 770, 797, 825, 854, 885, 915, 948, 974, 1000, 1035, 1072, 1109, 1148, 1188, 1230, 1273, 1318, 1365, 1413, 1462,
        1514, 1567, 1598, 1622, 1655, 1679, 1713, 1738, 1773, 1799, 1835, 1862, 1899, 1928, 1966, 1995, 2035, 2065, 2107, 2181, 2257, 2291, 2336, 2418, 2503, 2541 };
    return !i ? 0 : i <= 50 ? hz[i - 1] : (uint16_t)(i - 50);
}

static void turn_tone(uint16_t *t, int key)
{
    int i = 0;
    while (i < TONES && tone_at(i) < *t && i <= 50) i++;
    if (*t && *t < 600) i = *t + 50;
    if (i > 50 && *t >= 600) i = 50;
    *t = tone_at((i + (key == KEY_UP ? 1 : TONES - 1)) % TONES);
}

static int edit_rows(const ui_t *u) { return u->ed_chan == 255 ? E_SAVE + 1 : E_DELETE + 1; }

static const char *edit_row(const ui_t *u, int k, char *s, const char **r)
{
    static const char *const names[] = { "Name", "Receive", "Transmit", "Tone sent", "Tone heard", "Power", "Width", "In the scan", "Save", "Delete" };
    const chan_t *c = &u->ed;
    chan_t t = *c;
    *r = s;
    switch (k) {
    case E_NAME: *r = c->name; break;
    case E_RX: freq(s, c->rx); break;
    case E_TX: if (c->tx) freq(s, c->tx); else *r = "Never"; break;
    case E_RXTONE: t.tone = c->rx_tone; /* fall through */
    case E_TONE: if (t.tone) { tone_text(s, &t); *r = t.tone < 600 ? s + 4 : s + 5; } else *r = "None"; break;
    case E_POWER: *r = c->flags & CH_LOW ? "Low" : c->flags & CH_MID ? "Mid" : "High"; break;
    case E_WIDTH: *r = c->flags & CH_NARROW ? "Narrow" : "Wide"; break;
    case E_SCAN: *r = c->flags & CH_SKIP ? "No" : "Yes"; break;
    default: *r = 0;
    }
    return names[k];
}

static void edit_start(ui_t *u)                           /* what is being heard, or the channel in use */
{
    int a = u->active;
    u->ed_zone = u->zone[a];
    if (u->tuned) { u->ed = u->tune; u->ed_chan = 255; }
    else if (!store_total()) return;
    else { store_get(u->zone[a], u->chan[a], &u->ed); u->ed_chan = u->chan[a]; }
    u->cursor = u->ed_on = 0;
    u->screen = SC_EDIT;
}

/* Channels are counted by the filled places in a zone, so one more or one less moves the others along. */
static void moved(ui_t *u, int z, int i, int more)
{
    u->quick_zone = 255;
    u->reverse = u->power = u->skip_n = u->missed_n = u->unseen = 0;
    u->wait.count = 0;
    for (int s = 0; s < 2; s++) {
        if (u->zone[s] == z && (more ? u->chan[s] >= i : u->chan[s] > i)) u->chan[s] = (uint8_t)(u->chan[s] + more * 2 - 1);
        if (u->chan[s] >= store_count(u->zone[s])) u->chan[s] = 0;
        for (int k = 0; k < store_zones() && !store_count(u->zone[s]); k++) u->zone[s] = (uint8_t)((u->zone[s] + 1) % store_zones());
    }
    u->no_channels = !store_total();
    u->changed++;
}

static void save_in(ui_t *u, int z)
{
    int i = store_write(z, -1, &u->ed), a = u->active;
    if (i < 0) return;                                    /* full */
    moved(u, z, i, 1);
    u->tuned = u->live = 0;
    u->zone[a] = (uint8_t)z;
    u->chan[a] = (uint8_t)i;
    u->screen = SC_HOME;
}

static void edit_key(ui_t *u, int key)
{
    chan_t *c = &u->ed;
    int move = key == KEY_UP || key == KEY_DOWN, k = u->cursor;
    if (u->ed_on) {
        if (move) turn_tone(k == E_TONE ? &c->tone : &c->rx_tone, key);
        else if (key == KEY_OK || key == KEY_BACK) u->ed_on = 0;
        return;
    }
    if (move) { u->cursor = (uint8_t)step(k, edit_rows(u), key); return; }
    if (key == KEY_BACK) {
        if (u->tuned && u->ed_chan == 255) { u->tune = *c; u->changed++; u->screen = SC_TUNED; }      /* changed for now, though not saved */
        else u->screen = SC_HOME;
        return;
    }
    if (key != KEY_OK) return;
    switch (k) {
    case E_NAME:
        u->word_n = 0;
        if (c->name[0] < '1' || c->name[0] > '9' || (c->name[2] != '.' && c->name[3] != '.'))       /* a frequency standing in for a name makes way */
            for (; c->name[u->word_n]; u->word_n++) u->word[u->word_n] = c->name[u->word_n];
        u->word[u->word_n] = 0;
        u->word_key = 255;
        u->word_call = 0;
        u->screen = SC_NAME;
        break;
    case E_RX: type_start(u, FOR_RX); break;
    case E_TX: type_start(u, FOR_TX); break;
    case E_TONE: case E_RXTONE: u->ed_on = 1; break;
    case E_POWER: c->flags = (uint8_t)((c->flags & ~(CH_LOW | CH_MID)) | (c->flags & CH_LOW ? 0 : c->flags & CH_MID ? CH_LOW : CH_MID)); break;
    case E_WIDTH: c->flags ^= CH_NARROW; break;
    case E_SCAN: c->flags ^= CH_SKIP; break;
    case E_SAVE:
        if (u->ed_chan == 255) { u->screen = SC_SAVE; u->cursor = u->ed_zone; }
        else if (store_write(u->ed_zone, u->ed_chan, c) >= 0) { u->quick_zone = 255; u->changed++; u->screen = SC_HOME; }
        break;
    default:
        if (store_write(u->ed_zone, u->ed_chan, 0) >= 0) { moved(u, u->ed_zone, u->ed_chan, 0); u->screen = SC_HOME; }
    }
}

/* ---- a name, on the number keys as on an old telephone ---- */

static const char *const taps[10] = { " 0", "1/-.", "ABC2", "DEF3", "GHI4", "JKL5", "MNO6", "PQRS7", "TUV8", "WXYZ9" };
#define CALL_LEN 6
#define TAP 1200                                          /* ms to press the same key again for its next letter */

static void draw_name(const ui_t *u)
{
    char s[NAME_LEN + 2];
    char *p = put(s, u->word);
    if (u->word_n < (u->word_call ? CALL_LEN : NAME_LEN)) put(p, "_");
    header(u->word_call ? "Your callsign" : "Name", 0);
    gfx_rrect(LEFT, 17, WIDE, 38, 8, T->panel);
    fitted(MID, 23, INK_W, T->text, s);
    for (int i = 0; i < 10; i++) {                        /* what each key gives */
        int x = i == 9 ? 1 : i % 3, y = 58 + i / 3 * 14, k = (i + 1) % 10;
        gfx_textc(&font_small, MID + (x - 1) * 48, y, u->word_key == k ? T->hot2 : T->mut, k ? taps[k] : "0");
    }
    gfx_textc(&font_small, MID, 115, T->mut, GO ": done   " NO ": erase");
}

static uint32_t pack_call(const char *s)
{
    uint32_t v = 0;
    for (int i = 0, end = 0; i < CALL_LEN; i++) {
        end |= !s[i];
        char c = end ? 0 : s[i];
        v = v * 40 + (c >= 'A' && c <= 'Z' ? (uint32_t)(c - 'A') + 1 : c >= '0' && c <= '9' ? (uint32_t)(c - '0') + 27 : 0);
    }
    return v;
}

static void call_of(uint32_t v, char *s)
{
    for (int i = CALL_LEN - 1; i >= 0; i--) { uint32_t k = v % 40; v /= 40; s[i] = (char)(k && k < 27 ? 'A' + k - 1 : k >= 27 && k < 37 ? '0' + k - 27 : 0); }
    s[CALL_LEN] = 0;
}

static void name_key(ui_t *u, int key)
{
    int most = u->word_call ? CALL_LEN : NAME_LEN;
    if (key >= KEY_DIGIT) {
        int k = key - KEY_DIGIT;
        const char *t = taps[k];
        if (k == u->word_key && u->word_n && u->now - u->word_at < TAP) {
            char *c = &u->word[u->word_n - 1];
            while (ch(t) != *c) t++;
            *c = ch(t + 1);
            if (!*c) *c = ch(taps[k]);
        } else if (u->word_n < most) u->word[u->word_n++] = ch(t);
        else k = 255;                                     /* full: this key gave nothing */
        u->word[u->word_n] = 0;
        u->word_key = (uint8_t)k;
        u->word_at = u->now;
        return;
    }
    u->word_key = 255;
    if (key == KEY_BACK && u->word_n) u->word[--u->word_n] = 0;
    else if (key == KEY_BACK) u->screen = u->word_call ? SC_GROUP : SC_EDIT;
    else if (key == KEY_OK && u->word_call) { u->me = pack_call(u->word); u->changed++; u->screen = SC_GROUP; u->cursor = 0; }
    else if (key == KEY_OK) { put(u->ed.name, u->word); u->screen = SC_EDIT; }
}

/* ---- the broadcast radio ---- */

static int fm_digits(const ui_t *u) { return u->typed[0] == 1 ? 4 : u->typed[0] > 7 ? 3 : 1; }      /* nothing on this band begins with 2 to 7 */

static void draw_fm(const ui_t *u)
{
    char s[24], *p = num(s, u->fm_at / 10u, 1);
    *p++ = '.';
    num(p, u->fm_at % 10u, 1);
    if (u->typed_n) {
        int n = fm_digits(u);
        p = s;
        for (int i = 0; i < n; i++) { if (i == n - 1) *p++ = '.'; *p++ = i < u->typed_n ? (char)('0' + u->typed[i]) : '-'; }
        *p = 0;
    }
    header("FM radio", u->fm_save ? "Save as 1 to 9" : u->fm_seek ? "Seeking" : u->fm_station ? "Station" : 0);
    gfx_rrect(LEFT, 17, WIDE, 38, 8, T->acc);
    gfx_textc(&font_name, MID, 23, T->bg, s);
    /* the dial slides under the needle: five pixels to a tenth */
    gfx_rrect(LEFT, 59, WIDE, 35, 6, T->panel);
    for (int i = -WIDE / 10 + 1, ten = (int)((uint32_t)(u->fm_at + i) % 10); i < WIDE / 10 && gfx_sees(59, 35); i++, ten = ten == 9 ? 0 : ten + 1) {
        int f = u->fm_at + i, x = MID + i * 5, mine = 0;
        gfx_line(0);                                      /* lets the GPS be heard */
        if (f < FM_LOW || f > FM_HIGH) continue;
        gfx_rect(x, 61, ten ? 1 : 2, ten == 0 ? 14 : ten == 5 ? 10 : 6, ten ? T->mut : T->text);
        if (!ten && x > LEFT + 10 && x < LEFT + WIDE - 10) { num(s, (uint32_t)f / 10, 1); gfx_textc(&font_small, x + 1, 78, T->text, s); }
        for (int k = 0; k < 9; k++) mine |= u->fm_set[k] == f;
        if (mine) gfx_disc(x * 16 + 8, 73 * 16, 4 * 16, T->hot2);
    }
    gfx_rect(MID - 1, 59, 3, 21, T->hot);
    if (u->live) {
        chan_t c;
        ui_channel(u, u->rx_side, &c);
        gfx_rrect(LEFT, 97, WIDE, 29, 7, T->hot);
        gfx_textc(gfx_width(&font_town, c.name) <= INK_W ? &font_town : &font_small, MID, 104, T->bg, c.name);
        return;
    }
    int k = 0;
    while (k < 9 && u->fm_set[k] != u->fm_at) k++;
    p = put(s, "Signal ");
    num(p, u->fm_meter, 1);
    gfx_text(&font_small, LEFT + 3, 97, T->acc, s);
    if (k < 9) { num(put(s, "Saved as "), (uint32_t)k + 1, 1); gfx_textr(&font_small, LEFT + WIDE - 3, 97, T->hot2, s); }
    else gfx_textr(&font_small, LEFT + WIDE - 3, 97, T->mut, "0: save");
    gfx_textc(&font_small, MID, 113, T->mut, GO ": seek  Hold 1-9");
}

static void fm_key(ui_t *u, int key)
{
    if (key > KEY_DIGIT && (u->fm_save || u->fm_hold)) {  /* after 0: save it there; held: go to the one saved there */
        uint16_t *s = &u->fm_set[key - KEY_DIGIT - 1];
        if (u->fm_save) *s = u->fm_at;
        else if (*s) { u->fm_at = *s; u->fm_seek = 0; }
        u->fm_save = u->typed_n = 0;
        return;
    }
    if (key == KEY_DIGIT && !u->typed_n) { u->fm_save ^= 1; return; }
    if (key >= KEY_DIGIT || (key == KEY_OK && u->typed_n)) {      /* typed: 98.1 or 101.9; green fills in what is missing */
        int f = 0;
        u->fm_seek = 0;
        do {
            u->typed[u->typed_n++] = key == KEY_OK ? 0 : (uint8_t)(key - KEY_DIGIT);
            if (u->typed_n < fm_digits(u)) continue;
            for (int i = 0; i < u->typed_n; i++) f = f * 10 + u->typed[i];
            u->typed_n = 0;
            if (f >= FM_LOW && f <= FM_HIGH) u->fm_at = (uint16_t)f;
        } while (key == KEY_OK && u->typed_n);
        return;
    }
    if (key == KEY_BACK && u->typed_n) { u->typed_n--; return; }
    u->fm_save = u->typed_n = 0;
    if (key == KEY_OK) u->fm_seek = !u->fm_seek;
    else if (key == KEY_BACK) { u->fm = u->fm_seek = 0; u->screen = SC_MENU; }
    else if (key == KEY_UP || key == KEY_DOWN) {
        u->fm_seek = 0;
        u->fm_at = (uint16_t)(key == KEY_UP ? u->fm_at >= FM_HIGH ? FM_LOW : u->fm_at + 1 : u->fm_at <= FM_LOW ? FM_HIGH : u->fm_at - 1);
    }
}

/* ---- your group ---- */

/* 16 bytes: 'K', 1, your callsign packed into four, latitude and longitude in ten-thousandths of a degree, three bytes each,
 * the group, 1 if that isn't where you are now, the battery, and a sum. Anyone may read or send these: it is described in the README. */
static uint8_t mail_sum(const uint8_t *b)
{
    uint8_t s = 0x5A;
    for (int i = 0; i < 15; i++) s = (uint8_t)((s << 1 | s >> 7) ^ b[i]);
    return s;
}

void ui_mail_out(const ui_t *u, uint8_t *b)
{
    b[0] = 'K';
    b[1] = 1;
    for (int i = 0; i < 4; i++) b[2 + i] = (uint8_t)(u->me >> i * 8);
    for (int i = 0; i < 3; i++) { b[6 + i] = (uint8_t)(u->lat >> i * 8); b[9 + i] = (uint8_t)(u->lon >> i * 8); }
    b[12] = u->group;
#ifdef K5PLUS
    b[13] = 1;                                            /* a place that was chosen, not measured */
#else
    b[13] = !u->gps_fix;
#endif
    b[14] = u->battery;
    b[15] = mail_sum(b);
}

static int32_t three(const uint8_t *b) { return (int32_t)((uint32_t)b[0] << 8 | (uint32_t)b[1] << 16 | (uint32_t)b[2] << 24) >> 8; }

void ui_mail_in(ui_t *u, const uint8_t *b)
{
    mate_t m;
    int i = 0;
    if (b[0] != 'K' || b[1] != 1 || b[15] != mail_sum(b) || b[12] != u->group) return;
    m.call = b[2] | (uint32_t)b[3] << 8 | (uint32_t)b[4] << 16 | (uint32_t)b[5] << 24;
    m.lat = three(b + 6);
    m.lon = three(b + 9);
    m.old = b[13];
    m.battery = b[14];
    m.at = u->now;
    if (!m.call || m.call == u->me || m.lat > 900000 || m.lat < -900000 || m.lon > 1800000 || m.lon < -1800000) return;
    while (i < u->mates_n && u->mates[i].call != m.call) i++;
    if (i == u->mates_n) { if (i == MATES) i--; else u->mates_n++; }
    for (; i > 0; i--) u->mates[i] = u->mates[i - 1];
    u->mates[0] = m;
    if (u->screen == SC_MATE) u->mate = 0;
    u->mate_at = u->now | 1;
}

void ui_mail_state(ui_t *u, int state)
{
    u->mail = (uint8_t)state;
    u->mail_at = u->now;
    if (state == MAIL_SENT) u->shared = u->now;
}

static void mail_work(ui_t *u)
{
    if (u->mail > MAIL_GOING && u->now - u->mail_at > 5000) u->mail = MAIL_IDLE;
    if (u->share == 2 && u->me && u->placed && u->mail == MAIL_IDLE && u->screen != SC_TX && u->now - u->shared > 300000) { ui_mail_state(u, MAIL_WAIT); u->shared = u->now; }
}

static int mate_way(const ui_t *u, const mate_t *m, char *s)      /* how far, as text; gives the direction, or -1 */
{
    int way = -1;
    if (!u->placed) { *s = 0; return -1; }
    uint32_t d = apart(u->lat, u->lon, m->lat, m->lon, &way);
    miles(s, (int)d);
    return d ? way : -1;
}

static const char *group_row(const ui_t *u, int k, char *s, const char **r)
{
    static const char *const names[] = { "Send my place", "Send it", "Group", "Callsign" };
    static const char *const state[] = { "Now", "Waiting", "Sending", "Sent", "Channel busy", "Can't here" };
    static const char *const often[] = { "When I ask", "After I talk", "Every 5 min" };
    *r = s;
    if (k < u->mates_n) {                                 /* the people first */
        int way = mate_way(u, &u->mates[k], s);
        if (way >= 0) { char *p = s; while (*p) p++; *p++ = ' '; put(p, point(way)); }
        call_of(u->mates[k].call, s + 16);
        return s + 16;
    }
    k -= u->mates_n;
    if (k == G_SEND) *r = !u->me ? "Callsign first" : !u->placed ? WAITING : state[u->mail];
    if (k == G_SHARE) *r = often[u->share];
    if (k == G_GROUP) num(s, u->group, 1);
    if (k == G_CALL) { call_of(u->me, s); if (!*s) *r = "None"; }
    return names[k];
}

static void draw_mate(const ui_t *u)
{
    char s[24];
    const mate_t *m = &u->mates[u->mate < u->mates_n ? u->mate : 0];
    uint32_t min = (u->now - m->at) / 60000;
    header("My group", NO ": back");
    gfx_rrect(LEFT, 17, WIDE, 73, 8, T->hot);
    call_of(m->call, s);
    gfx_text(&font_name, INK, 20, T->bg, s);
    int way = mate_way(u, m, s);
    gfx_text(&font_long, INK, 50, T->bg, s);
    if (way >= 0) compass(LEFT + WIDE - 25, 62, 17, way, T->bg, T->hot, T->bg, T->text);
    if (!min) put(s, "Just now"); else put(num(s, min, 1), " min ago");
    gfx_text(&font_small, INK, 72, T->bg, s);
    if (m->old) gfx_textc(&font_small, MID, 94, T->mut, "Their last known place");
    if (m->battery <= 100) { put(num(put(s, "Their battery "), m->battery, 1), "%"); gfx_textc(&font_small, MID, 110, T->mut, s); }
}

static void group_key(ui_t *u, int key)
{
    int k = u->cursor - u->mates_n;
    if (key == KEY_UP || key == KEY_DOWN) { u->cursor = (uint8_t)step(u->cursor, u->mates_n + G_N, key); return; }
    if (key == KEY_BACK) { u->screen = SC_MENU; return; }
    if (key != KEY_OK) return;
    if (k < 0) { u->mate = u->cursor; u->screen = SC_MATE; return; }
    if (k == G_SHARE) { u->share = (uint8_t)((u->share + 1) % 3); u->shared = u->now; }
    else if (k == G_GROUP) u->group = (uint8_t)(u->group % 9 + 1);
    else if (k == G_CALL || !u->me) {
        call_of(u->me, u->word);
        for (u->word_n = 0; u->word[u->word_n]; u->word_n++) { }
        u->word_key = 255;
        u->word_call = 1;
        u->screen = SC_NAME;
    } else if (u->placed && u->mail != MAIL_GOING) ui_mail_state(u, MAIL_WAIT);
}

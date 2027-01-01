#include "storm.h"
#include "art.h"

static uint8_t raw[TEXT_N + 24];
static char text[3][TEXT_N];
static uint16_t got, start, chars, tried;
static uint8_t texts, way, found, full;

static int digit(char c) { return c >= '0' && c <= '9'; }

void storm_new(void) { texts = 0; storm_burst(); }
void storm_burst(void) { got = chars = tried = 0; found = full = 0; }
int storm_ready(void) { return texts; }

/* How the chip hands over its bits has not been seen yet, so every way is tried: upside down, either end first, and
 * either half of a word first. Each letter is then sent low bit first. */
static int letter(int pos, int w)
{
    int c = 0;
    for (int k = 0; k < 8; k++, pos++) {
        uint8_t b = raw[(pos >> 3) ^ (w >> 2 & 1)];
        c |= ((w >> 1 & 1 ? b >> (pos & 7) : b >> (7 - (pos & 7))) & 1) << k;
    }
    return w & 1 ? c ^ 255 : c;
}

static int whole(const char *s, int n)                    /* where the message ends, or 0 */
{
    int i = 12;
    static const char head[] = "ZCZC-";
    if (n < 40) return 0;
    for (int k = 0; k < 5; k++) if (s[k] != ch(head + k)) return 0;
    if (s[8] != '-') return 0;
    for (;; i += 7) {
        if (i + 7 > n) return 0;
        if (s[i] == '+') break;
        if (s[i] != '-') return 0;
        for (int k = 1; k < 7; k++) if (!digit(s[i + k])) return 0;
    }
    if (i < 19 || i + 23 > n) return 0;
    for (int k = 1; k < 5; k++) if (!digit(s[i + k])) return 0;
    for (int k = 6; k < 13; k++) if (!digit(s[i + k])) return 0;
    return s[i + 5] == '-' && s[i + 13] == '-' && s[i + 22] == '-' ? i + 23 : 0;
}

void storm_bytes(const uint8_t *p, int n)
{
    while (n-- && got < sizeof raw) raw[got++] = *p++;
    if (full || texts > 2) return;
    int bits = (got & ~1) * 8;
    char *t = text[texts];
    for (int w = 0; !found && w < 8; w++)
        for (int i = tried; i < 192 && i + 32 <= bits; i++)                /* only what is new: the older processor is slow at this */
            if (letter(i, w) == 'Z' && letter(i + 8, w) == 'C' && letter(i + 16, w) == 'Z' && letter(i + 24, w) == 'C') { found = 1; way = (uint8_t)w; start = (uint16_t)i; break; }
    if (!found) { if (bits >= 32) tried = (uint16_t)(bits - 31); return; }
    while (start + chars * 8 + 8 <= bits && chars < TEXT_N - 1) {
        t[chars] = (char)(letter(start + chars * 8, way) & 127);
        chars++;
        int e = t[chars - 1] == '-' ? whole(t, chars) : 0;
        if (e) { t[e] = 0; full = 1; texts++; return; }
    }
}

/* ---- what it says ---- */

static const struct { char code[4]; const char *name; } names[] = {
    { "TOR", "Tornado" }, { "SVR", "Severe Storm" }, { "FFW", "Flash Flood" }, { "EWW", "Extreme Wind" }, { "TOA", "Tornado" }, { "SVA", "Severe Storm" },
    { "FFA", "Flash Flood" }, { "FLW", "Flood" }, { "FLA", "Flood" }, { "FLS", "Flood" }, { "FFS", "Flash Flood" }, { "SVS", "Severe Weather" }, { "SPS", "Special Weather" },
    { "WSW", "Winter Storm" }, { "WSA", "Winter Storm" }, { "BZW", "Blizzard" }, { "SQW", "Snow Squall" }, { "HWW", "High Wind" }, { "HWA", "High Wind" }, { "DSW", "Dust Storm" },
    { "HUW", "Hurricane" }, { "HUA", "Hurricane" }, { "TRW", "Tropical Storm" }, { "TRA", "Tropical Storm" }, { "SSW", "Storm Surge" }, { "SSA", "Storm Surge" }, { "HLS", "Hurricane" },
    { "TSW", "Tsunami" }, { "TSA", "Tsunami" }, { "CFW", "Coastal Flood" }, { "CFA", "Coastal Flood" }, { "SMW", "Marine" }, { "EQW", "Earthquake" }, { "VOW", "Volcano" }, { "AVW", "Avalanche" },
    { "AVA", "Avalanche" }, { "FRW", "Fire" }, { "CDW", "Civil Danger" }, { "CEM", "Civil" }, { "CAE", "Child Abduction" }, { "BLU", "Blue Alert" }, { "MEP", "Missing Person" }, { "EAN", "National" }, { "EVI", "Evacuate Now" }, { "HMW", "Hazmat" },
    { "LAE", "Local Area" }, { "LEW", "Police" }, { "NUW", "Nuclear Plant" }, { "RHW", "Radiation" }, { "SPW", "Shelter in Place" }, { "TOE", "911 Outage" },
    { "RWT", "Weekly Test" }, { "RMT", "Monthly Test" }, { "NPT", "National Test" }, { "DMO", "Practice" }, { "ADR", "Notice" }, { "NMN", "Notice" }, { "NIC", "Notice" },
};

static int is(const char *a, const char *b) { for (int i = 0; i < 3; i++) if (a[i] != ch(b + i)) return 0; return 1; }      /* b may be in the memory chip on the UV-K5 Plus */

const char *storm_what(const alert_t *a)
{
    for (unsigned i = 0; i < sizeof names / sizeof *names; i++) if (is(a->code, names[i].code)) return names[i].name;
    return a->code[0] ? a->code : "Weather";
}

static int kind(const char *c)
{
    static const char test[][4] = { "RWT", "RMT", "NPT", "DMO", "ADR", "NMN", "NIC" }, loud[][4] = { "TOR", "SVR", "CEM", "CAE", "EAN", "EVI", "LAE", "TOE", "BLU", "MEP" };
    for (unsigned i = 0; i < sizeof test / sizeof *test; i++) if (is(c, test[i])) return AL_TEST;
    for (unsigned i = 0; i < sizeof loud / sizeof *loud; i++) if (is(c, loud[i])) return AL_WARNING;
    return c[2] == 'W' || c[2] == 'E' ? AL_WARNING : c[2] == 'A' ? AL_WATCH : c[2] == 'S' ? AL_NOTE : AL_WARNING;   /* one not known yet is loud */
}

const char *storm_kind(const alert_t *a)
{
    static const char own[][4] = { "RWT", "RMT", "NPT", "ADR", "NMN", "NIC", "BLU", "EVI", "MEP" };
    if (!a->code[0]) return "Alert";
    for (unsigned i = 0; i < sizeof own / sizeof *own; i++) if (is(a->code, own[i])) return "";
    if (is(a->code, "DMO")) return "Warning";
    if (a->code[2] == 'E' || is(a->code, "CEM") || is(a->code, "EAN")) return "Emergency";
    return a->kind == AL_WATCH ? "Watch" : a->kind == AL_NOTE ? "Statement" : "Warning";
}

static uint32_t number(const char *s, int n) { uint32_t v = 0; while (n--) v = v * 10 + (uint32_t)(*s++ - '0'); return v; }

int storm_parse(const char *s, const uint32_t *mine, alert_t *a)
{
    int n = 0, known = 0;
    while (s[n]) n++;
    if (!whole(s, n)) return 0;
    for (int i = 0; i < 3; i++) a->code[i] = s[9 + i];
    a->code[3] = 0;
    a->kind = (uint8_t)kind(a->code);
    a->mine = a->places = 0;
    a->fips = 0;
    for (int i = 0; i < 5; i++) known |= mine[i] != 0;
    s += 12;
    for (; *s == '-'; s += 7) {
        uint32_t f = number(s + 2, 5);                    /* the digit before it says which part of the county */
        if (!a->places++) a->fips = f;
        for (int i = 0; i < 5 && !a->mine; i++) {
            if (!mine[i]) continue;
            int all = f % 1000 == 0 && (!f || f == mine[i] / 1000 * 1000);               /* a whole state, or the country */
            int ct = f / 1000 == 9 && mine[i] / 1000 == 9;       /* Connecticut's new regions have other numbers than NOAA's */
            if (f == mine[i] || all || ct) { a->mine = 1; a->fips = f == mine[i] ? f : mine[i]; }
        }
    }
    if (!known) a->mine = 1;
    for (const char *q = s - 7 * a->places; a->mine && q < s; q += 7) if (number(q + 2, 5) == mine[0]) a->fips = mine[0];      /* your own, rather than one next door */
    a->lasts = (uint16_t)(number(s + 1, 2) * 60 + number(s + 3, 2));
    a->issued = (uint16_t)(number(s + 9, 2) * 60 + number(s + 11, 2));
    return a->issued < 1440;
}

int storm_result(const uint32_t *mine, alert_t *a)
{
    if (!texts) return 0;
    if (texts == 3) {                                     /* two out of three, letter by letter */
        char *x = text[0], *y = text[1], *z = text[2];
        int i = 0;
        for (; x[i] && y[i] && z[i]; i++) if (x[i] != y[i]) x[i] = z[i] == y[i] ? z[i] : x[i];
    }
    for (int i = 0; i < texts; i++) if (storm_parse(text[i], mine, a)) return 1;
    return 0;
}

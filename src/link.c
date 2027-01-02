#include "link.h"
#include "board.h"
#include "gfx.h"
#include "store.h"
#include "atlas.h"

static const char hello[] = "PROGRAMCOLORPROU";
static uint8_t in[70], have, on, wrote;
static uint32_t t_last;

/* Writes are gathered a sector at a time in the screen's drawing buffer, which is free meanwhile. */
#define BUF ((uint8_t *)gfx_buf)
static uint32_t sector = ~0u;
static uint8_t dirty;

static int flush(void)
{
    int ok = 1;
    if (dirty) {
        ok = nor_erase(sector) && nor_program(sector, BUF, 4096);
        if (!ok) ok = nor_erase(sector) && nor_program(sector, BUF, 4096);
    }
    dirty = 0;
    sector = ~0u;
    return ok;
}

static void scramble(uint8_t *p)
{
    for (int i = 0; i < 64; i++) {
        uint8_t k = (uint8_t)"CO 7"[i & 3];
        if (k != ' ' && p[i] && p[i] != 0xFF && p[i] != k && p[i] != (k ^ 0xFF)) p[i] ^= k;
    }
}

static int put(uint32_t a, const uint8_t *p)
{
    if (sector != (a & ~0xFFFu)) {
        if (!flush()) return 0;
        sector = a & ~0xFFFu;
        nor_read(sector, BUF, 4096);
    }
    for (uint32_t i = 0; i < 64; i++)
        if (BUF[(a & 0xFFF) + i] != p[i]) { BUF[(a & 0xFFF) + i] = p[i]; dirty = wrote = 1; }
    return 1;
}

static int command(void)                 /* 0 = more to come, else how many bytes were used up */
{
    static const uint8_t ack = 6;
    uint8_t out[68];
    uint32_t a = (uint32_t)in[1] << 8 | in[2];
    switch (in[0]) {
    case 'F':                            /* the band limits, as the original answers */
        nor_read(0xF230, out, 16);
        board_send(out, 16);
        return 1;
    case 'M':
#ifdef UV22
        board_send("UV22KRK", 7);
#elif defined K5PLUS
        board_send("UVK5PLS", 7);
#else
        board_send("UV17PRO", 7);
#endif
        return 1;
    case 'S':
        if (have < 25) return 0;
        board_send(&ack, 1);
        return 25;
    case 'R':
        if (have < 4) return 0;
        if (in[3] != 64 || a > 0xFFC0) return 4;
        if (!flush()) return 4;
        for (int i = 0; i < 4; i++) out[i] = in[i];
        uint32_t from = a == 0x8000 || a == 0x9000 ? store_baofeng(a) : a;
        if (from || !a) nor_read(from, out + 4, 64);
        else for (int i = 0; i < 64; i++) out[4 + i] = 0xFF;
        if (a < 0xF000) scramble(out + 4);
        board_send(out, 68);
        return 4;
    case 'W':
        if (have < 4) return 0;
        if (in[3] != 64) return 4;
        if (have < 68) return 0;
        if (a == 0x8000 || a == 0x9000) { board_send(&ack, 1); return 68; }      /* Baofeng's settings: taken, not kept */
        if ((a & 63) || !nor_may_write(a, 64)) return 68;            /* no answer: refused */
        scramble(in + 4);
        if (!put(a, in + 4)) return 68;
        board_send(&ack, 1);
        return 68;
    case 'X':                            /* Kraken's own: the maps and lists, with a three-byte address */
    case 'Y':
        if (have < 4) return 0;
        a = a << 8 | in[3];
#ifdef K5PLUS
        if ((a & 63) || a < ATLAS || a >= 0x1FF000 || a >> 12 == ATLAS_END >> 12) return
#else
        if ((a & 63) || a < ATLAS || a >= ATLAS_END) return
#endif
            in[0] == 'X' ? have < 68 ? 0 : 68 : 4;
        if (in[0] == 'Y') {
            if (!flush()) return 4;
            for (int i = 0; i < 4; i++) out[i] = in[i];
            nor_read(a, out + 4, 64);
            board_send(out, 68);
            return 4;
        }
        if (have < 68) return 0;
        if (!put(a, in + 4)) return 68;
        board_send(&ack, 1);
        return 68;
#ifdef K5PLUS
    case 'T':                            /* the time: days since 2000 (2), seconds (3), low byte first, and a row of the zone list */
        if (have < 7) return 0;
        link_clock(in[1] | (uint32_t)in[2] << 8, in[3] | (uint32_t)in[4] << 8 | (uint32_t)in[5] << 16, in[6]);
        board_send(&ack, 1);
        return 7;
#endif
    default:
        return 1;
    }
}

int link_poll(uint32_t now)
{
    int c;
    static uint8_t n;
    while ((c = board_byte()) >= 0) {
        t_last = now;
        if (!on) {
            if (c == '?' && !n) {        /* the flashing page asks how things are */
                const char *s = link_facts();
                int k = 0;
                while (s[k]) k++;
                board_send(s, k);
                continue;
            }
            n = c == hello[n] ? n + 1 : c == hello[0];
            if (n < 16) continue;
            n = 0;
            on = 1;
            have = 0;
            wrote = 0;
            sector = ~0u;
            dirty = 0;
            board_send("\x06", 1);
            return 1;                    /* the screen is drawn now, before its buffer is borrowed */
        }
        if (have < sizeof in) in[have++] = (uint8_t)c;
        int k = command();
        if (k) {
            for (int i = k; i < have; i++) in[i - k] = in[i];
            have = have > k ? (uint8_t)(have - k) : 0;
        }
        now = clock_ms();
        t_last = now;
        board_service();
    }
    if (!on) return 0;
    if (now - t_last > 300 && dirty) flush();
    if (now - t_last < 2500) return 1;
    on = 0;
    return wrote ? 2 : 3;
}

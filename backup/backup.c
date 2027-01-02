/* The backup tool: one 1 KB page that lets a PC read the radio's own firmware and memory chip over
 * the programming cable. It takes the place of the first page of the radio's program, because only
 * code running inside the chip may read it.
 *
 * It never writes or erases anything, and touches no pin but the serial port (used as the loader
 * left it) and the memory chip's four. One file works on both boards.
 *
 * The PC sends  4B cmd a0 a1 a2 x   (x = cmd ^ a0 ^ a1 ^ a2).  Answers are
 *   4B 44 cmd a0 a1 a2  data...  crc16 (XMODEM, high byte first, over cmd to data)
 * cmd 'i': 24 bytes: "KRAKEN BACKUP 1", 0, processor ID (4), memory chip ID (3), 0
 * cmd 'f': 256 bytes of the processor's flash (128 KB)      cmd 's': 256 bytes of the memory chip
 * A lone 42 byte restarts the radio, so the loader's "update mode" request works while this runs. */
#include <stdint.h>
/* With UV22 defined: for the UV-22's AT32F421, whose serial port is set up from scratch and whose memory chip is selected with PA2. */
#ifdef UV22
#define CS 2
#define F421 1
#else
#define CS 8
#define F421 0
#endif

#define REG(a) (*(volatile uint32_t *)(a))

static uint32_t m0, pa, stat, crc;

static void kick(void) { REG(0x40003000) = 0xAAAA; }

static uint32_t get(void)
{
    for (;;) {
        kick();
        uint32_t s = REG(stat);
        if (m0 && (s & 15)) REG(stat + 4) = 15;           /* clear line errors */
        if (s & 0x20) return REG(stat + (m0 ? 8 : 4)) & 255;
    }
}

static void put(uint32_t b)
{
    while (!(REG(stat) & 0x80)) { }
    REG(stat + (m0 ? 12 : 4)) = b & 255;
}

static void putc_(uint32_t b)
{
    b &= 255;
    uint32_t c = crc ^ b << 8;
    for (int i = 0; i < 8; i++) c = c & 0x8000 ? c << 1 ^ 0x1021 : c << 1;
    crc = c & 0xFFFF;
    put(b);
}

static void pin(uint32_t n, uint32_t high) { REG(pa + (m0 || F421 ? high ? 0x18 : 0x28 : high ? 0x10 : 0x14)) = 1u << n; }

static uint32_t spi(uint32_t o)
{
    uint32_t v = 0;
    for (int i = 7; i >= 0; i--) {
        pin(5, 0);
        pin(7, o >> i & 1);
        pin(5, 1);
        v = v << 1 | (REG(pa + (m0 || F421 ? 0x10 : 8)) >> 6 & 1);
    }
    return v;
}

static void nor(uint32_t cmd)            /* wake the chip, then start a command */
{
    pin(CS, 0);
    spi(0xAB);
    pin(CS, 1);
    for (int i = 0; i < 8; i++) spi(0);                   /* about 30 us, not selected */
    pin(CS, 0);
    spi(cmd);
}

__attribute__((noreturn)) void reset(void)
{
    __asm__ volatile("cpsid i");
    uint32_t id = REG(0xE000ED00), part = id >> 4 & 0xFFF;
    m0 = part == 0xC20;
    if (!m0 && part != 0xC24) for (;;) { }
#ifdef UV22
    if (m0 || REG(0xE0042000) >> 16 != 0x5002) for (;;) { }
    REG(0x40021000) |= 1;                                 /* its own 8 MHz clock */
    while (!(REG(0x40021000) & 2)) { }
    REG(0x40021004) = 0;
    while (REG(0x40021004) & 12) { }
    REG(0x40021014) |= 1u << 17;
    REG(0x40021018) |= 1u << 14;
    (void)REG(0x40021018);
    REG(0x48000018) = 1u << 2 | 1u << 5;
    REG(0x48000024) = (REG(0x48000024) & ~0xFF0u) | 0x110;
    REG(0x4800000C) = (REG(0x4800000C) & ~(15u << 18)) | 1u << 20;
    REG(0x48000000) = (REG(0x48000000) & ~(15u << 18 | 63u << 10 | 3u << 4)) | 10u << 18 | 0x11u << 10 | 1u << 4;      /* PA9, 10 the cable; PA2, 5, 7 out, PA6 in */
    REG(0x4001380C) = 0;
    REG(0x40013808) = 69;
    REG(0x4001380C) = 0x200C;
    pa = 0x48000000;
    stat = 0x40013800;
#else
    pa = m0 ? 0x48000000 : 0x40010800;
    stat = m0 ? 0x4001381C : 0x40013800;
    pin(CS, 1);
    pin(5, 1);
    if (m0) REG(pa) = (REG(pa) & ~(0xFFu << 10)) | 0x45u << 10;     /* PA5, 7, 8 out, PA6 in */
    else {
        REG(pa) = (REG(pa) & ~(0xFFFu << 20)) | 0x343u << 20;
        REG(pa + 4) = (REG(pa + 4) & ~15u) | 3;
    }
#endif
    for (;;) {
        uint32_t b = get(), c, a0, a1, a2;
        if (b == 0x42) { REG(0xE000ED0C) = 0x05FA0004; for (;;) { } }
        if (b != 0x4B) continue;
        c = get();
        a0 = get();
        a1 = get();
        a2 = get();
        if (get() != (c ^ a0 ^ a1 ^ a2)) continue;
        if (c != 'i' && c != 'f' && c != 's') continue;
        uint32_t a = a0 | a1 << 8 | a2 << 16;
        crc = 0;
        put(0x4B);
        put(0x44);
        putc_(c);
        putc_(a0);
        putc_(a1);
        putc_(a2);
        if (c == 'i') {
            static const char name[16] = "KRAKEN BACKUP 1";
            for (int i = 0; i < 16; i++) putc_((uint8_t)name[i]);
            for (int i = 0; i < 32; i += 8) putc_(id >> i);
            nor(0x9F);
            for (int i = 0; i < 3; i++) putc_(spi(0));
            putc_(0);
        } else {
            if (c == 's') {
                nor(0x03);
                spi(a2);
                spi(a1);
                spi(a0);
            }
            for (uint32_t i = 0; i < 256; i++)
                putc_(c == 's' ? spi(0) : *(volatile uint8_t *)(0x08000000 + ((a + i) & (F421 ? 0xFFFF : 0x1FFFF))));
        }
        pin(CS, 1);
        uint32_t k = crc;
        put(k >> 8);
        put(k);
    }
}

__attribute__((section(".vectors"), used)) static const void *const vectors[2] = { (void *)0x20002000, (void *)reset };

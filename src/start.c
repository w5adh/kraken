/* Start-up for both processors, plus the few helpers the compiler expects. */
#include <stddef.h>
#include <stdint.h>

extern uint32_t _stack_top, _data_load, _data_start, _data_end, _bss_start, _bss_end;
void kraken_main(void);

__attribute__((noreturn)) void reset(void)
{
    __asm__ volatile("cpsid i");                          /* Kraken 0.1 uses no interrupts */
    uint32_t *s = &_data_load, *d = &_data_start;
    while (d < &_data_end) *d++ = *s++;
    for (d = &_bss_start; d < &_bss_end;) *d++ = 0;
    kraken_main();
    for (;;) { }
}

static void stop(void) { for (;;) { } }

typedef void (*vec_t)(void);
__attribute__((section(".vectors"), used)) static const struct { uint32_t *sp; vec_t v[47]; } vectors = {
    &_stack_top, { reset, stop, stop, [3 ... 46] = stop }
};

void *memcpy(void *d, const void *s, size_t n)
{
    uint8_t *a = d;
    const uint8_t *b = s;
    while (n--) { *a++ = *b++; __asm__ volatile(""); }
    return d;
}
void *memset(void *d, int c, size_t n)
{
    uint8_t *a = d;
    while (n--) { *a++ = (uint8_t)c; __asm__ volatile(""); }
    return d;
}
void __aeabi_memcpy(void *d, const void *s, size_t n) { memcpy(d, s, n); }
void __aeabi_memcpy4(void *d, const void *s, size_t n) { memcpy(d, s, n); }
void __aeabi_memclr(void *d, size_t n) { memset(d, 0, n); }
void __aeabi_memclr4(void *d, size_t n) { memset(d, 0, n); }

/* The Cortex-M0 cannot divide, so it is done by shifting. Returns quotient and remainder in r0, r1. */
uint64_t __aeabi_uidivmod(uint32_t n, uint32_t d)
{
    uint32_t q = 0, r = 0;
    for (int i = 31; i >= 0; i--) {
        r = r << 1 | (n >> i & 1);
        if (r >= d) { r -= d; q |= 1u << i; }
    }
    return (uint64_t)r << 32 | q;
}
uint32_t __aeabi_uidiv(uint32_t n, uint32_t d) { return (uint32_t)__aeabi_uidivmod(n, d); }
uint64_t __aeabi_idivmod(int32_t n, int32_t d)
{
    uint64_t v = __aeabi_uidivmod((uint32_t)(n < 0 ? -n : n), (uint32_t)(d < 0 ? -d : d));
    int32_t q = (int32_t)(uint32_t)v, r = (int32_t)(uint32_t)(v >> 32);
    if ((n < 0) != (d < 0)) q = -q;
    if (n < 0) r = -r;
    return (uint64_t)(uint32_t)r << 32 | (uint32_t)q;
}
int32_t __aeabi_idiv(int32_t n, int32_t d) { return (int32_t)(uint32_t)__aeabi_idivmod(n, d); }

/* 64-bit help for the older processor, which multiplies and shifts 32 bits at a time. */
uint64_t __aeabi_lmul(uint64_t a, uint64_t b)
{
    uint32_t al = (uint32_t)a, bl = (uint32_t)b, a0 = al & 0xFFFF, a1 = al >> 16, b0 = bl & 0xFFFF, b1 = bl >> 16;
    uint32_t lo = a0 * b0, m1 = a1 * b0, m2 = a0 * b1, hi = a1 * b1, t = (lo >> 16) + (m1 & 0xFFFF) + (m2 & 0xFFFF);
    hi += (m1 >> 16) + (m2 >> 16) + (t >> 16) + (uint32_t)(a >> 32) * bl + al * (uint32_t)(b >> 32);
    union { uint32_t w[2]; uint64_t v; } r = { { (lo & 0xFFFF) | t << 16, hi } };
    return r.v;
}
union two { uint32_t w[2]; uint64_t v; };
uint64_t __aeabi_llsr(uint64_t v, int n)
{
    union two x = { .v = v };
    if (n >= 32) { x.w[0] = n > 63 ? 0 : x.w[1] >> (n - 32); x.w[1] = 0; }
    else if (n) { x.w[0] = x.w[0] >> n | x.w[1] << (32 - n); x.w[1] >>= n; }
    return x.v;
}
int64_t __aeabi_lasr(int64_t v, int n)
{
    union two x = { .v = (uint64_t)v };
    int32_t h = (int32_t)x.w[1];
    if (n >= 32) { x.w[0] = (uint32_t)(h >> (n > 63 ? 31 : n - 32)); x.w[1] = (uint32_t)(h >> 31); }
    else if (n) { x.w[0] = x.w[0] >> n | x.w[1] << (32 - n); x.w[1] = (uint32_t)(h >> n); }
    return (int64_t)x.v;
}
uint64_t __aeabi_llsl(uint64_t v, int n)
{
    union two x = { .v = v };
    if (n >= 32) { x.w[1] = n > 63 ? 0 : x.w[0] << (n - 32); x.w[0] = 0; }
    else if (n) { x.w[1] = x.w[1] << n | x.w[0] >> (32 - n); x.w[0] <<= n; }
    return x.v;
}

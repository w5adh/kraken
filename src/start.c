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

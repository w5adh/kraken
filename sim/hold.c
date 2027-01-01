/* On the UV-K5 Plus the words and the pictures are in the memory chip, where a plain read stops the radio. Here they get pages of
 * their own that nobody may read, and art.h reads a copy, so that the key test stops at any code that forgets. */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include "hold.h"
extern const char __start_hold[], __stop_hold[];
#ifdef FIRST
__attribute__((section("hold"), used)) static const char room_before[8192] = { 1 };      /* linked first and last, so that whole pages can be closed */
#else
__attribute__((section("hold"), used)) static const char room_after[8192] = { 1 };
static char *copy;
char held(const char *s) { return s >= __start_hold && s < __stop_hold ? copy[s - __start_hold] : *s; }
__attribute__((constructor)) static void close_it(void)
{
    size_t n = (size_t)(__stop_hold - __start_hold);
    copy = malloc(n);
    memcpy(copy, __start_hold, n);
    char *from = (char *)(((size_t)__start_hold + 4095) & ~4095ul), *to = (char *)((size_t)__stop_hold & ~4095ul);
    if (mprotect(from, (size_t)(to - from), PROT_NONE)) { puts("the pages can't be closed"); exit(1); }
    fprintf(stderr, "%zu bytes closed\n", n);
}
#endif

/* Lettering and pictures. On the UV-K5 Plus they are in the memory chip, and their addresses are places in that chip. */
#ifndef KRAKEN_ART_H
#define KRAKEN_ART_H
#include <stdint.h>
#ifdef KRAKEN_HOLD                                        /* a test: that memory may only be read through here (sim/hold.c) */
#include "hold.h"
#include "board.h"
static inline const uint8_t *art(const uint8_t *p, int n, uint8_t *room) { for (int i = 0; i < n; i++) room[i] = (uint8_t)held((const char *)p + i); return room; }
#define ART_ROOM(name, n) uint8_t name[n]
static inline char ch(const char *s) { return held(s); }
#elif defined K5PLUS && !defined KRAKEN_WEB
#include "board.h"
static inline const uint8_t *art(const uint8_t *p, int n, uint8_t *room) { nor_read((uint32_t)(uintptr_t)p, room, n); return room; }
#define ART_ROOM(name, n) uint8_t name[n]
/* The words on the screens are there too. One letter, wherever it is. */
static inline char ch(const char *s) { if ((uint32_t)(uintptr_t)s >= 0x08000000) return *s; char c; nor_read((uint32_t)(uintptr_t)s, &c, 1); return c; }
#else
static inline char ch(const char *s) { return *s; }
static inline const uint8_t *art(const uint8_t *p, int n, uint8_t *room) { (void)n; (void)room; return p; }
#define ART_ROOM(name, n) uint8_t name[1]
#endif
#endif

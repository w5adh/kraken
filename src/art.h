/* Lettering and pictures. On the UV-K5 Plus they are in the memory chip, and their addresses are places in that chip. */
#ifndef KRAKEN_ART_H
#define KRAKEN_ART_H
#include <stdint.h>
#if defined K5PLUS && !defined KRAKEN_WEB
#include "board.h"
static inline const uint8_t *art(const uint8_t *p, int n, uint8_t *room) { nor_read((uint32_t)(uintptr_t)p, room, n); return room; }
#define ART_ROOM(name, n) uint8_t name[n]
#else
static inline const uint8_t *art(const uint8_t *p, int n, uint8_t *room) { (void)n; (void)room; return p; }
#define ART_ROOM(name, n) uint8_t name[1]
#endif
#endif

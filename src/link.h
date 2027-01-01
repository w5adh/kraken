/* The programming cable: speaks the same language as Baofeng's firmware, so the same software works. */
#ifndef KRAKEN_LINK_H
#define KRAKEN_LINK_H
#include <stdint.h>

const char *link_facts(void);            /* one line about this radio, supplied by main.c */
int link_poll(uint32_t now);             /* 1 while a PC is reading or writing; 2 once when it has finished */

#endif

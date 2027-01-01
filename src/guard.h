/* Storm Watch: looks in on the nearest NOAA weather station between calls. */
#ifndef KRAKEN_GUARD_H
#define KRAKEN_GUARD_H
#include "ui.h"

int guard_poll(ui_t *u, uint32_t now);   /* call when nothing is being heard, and always while it has the radio chip; 1 = it has it */
int guard_busy(void);
void guard_stop(ui_t *u);                /* gives the chip back at once */
extern uint16_t guard_facts[6];          /* for the PC: looks, loud steady sounds, bursts begun, messages read, last level, loudest level */

#endif

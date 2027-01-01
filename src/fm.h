/* The FM broadcast receiver, a chip of its own beside the radio chip: the RDA5807 both radios have. */
#ifndef KRAKEN_FM_H
#define KRAKEN_FM_H
#include "ui.h"
void fm_poll(ui_t *u, uint32_t now);     /* call often: switches it, tunes it, and keeps it quiet during a call */
extern uint16_t fm_facts[3];
extern uint8_t fm_deaf;
#define FM_TRIES 12
extern uint16_t fm_tried[FM_TRIES];
extern uint8_t fm_clock;
#endif

/* The BK4819-family radio chip: receiving and transmitting. */
#ifndef KRAKEN_RF_H
#define KRAKEN_RF_H
#include <stdint.h>
#include "ui.h"

void rf_init(void);
void rf_tune(const chan_t *c);           /* frequency, width, mode and tone; sound stays off */
void rf_tune_raw(uint32_t f);            /* for the band scope */
void rf_tune_narrow(uint32_t f);         /* and for finding a signal's exact place */
int rf_strength(void);                   /* 0 to 511, half-decibel steps */
int rf_open(const chan_t *c);            /* 1 = a signal, with the right tone if one is set */
void rf_sound(const chan_t *c, int on);
int rf_can_send(uint32_t f);             /* a band this radio covers and has factory power values for */
int rf_send(const chan_t *c);            /* starts transmitting; 0 = refused, and nothing was switched on */
void rf_send_end(void);
void rf_calibrate(void);                 /* reads the factory calibration; call once, before the rest */
void rf_squelch(int level);              /* 0 to 9 */

#endif

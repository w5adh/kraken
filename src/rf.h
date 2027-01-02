/* The BK4819-family radio chip: receiving and transmitting. */
#ifndef KRAKEN_RF_H
#define KRAKEN_RF_H
#include <stdint.h>
#include "ui.h"

void rf_init(void);
void rf_tune(const chan_t *c);           /* frequency, width, mode and tone; sound stays off */
void rf_tune_raw(uint32_t f);            /* for the band scope */
void rf_tune_narrow(uint32_t f);         /* and for finding a signal's exact place */
void rf_follow(uint32_t f);              /* a small step without losing the sound, for a satellite */
int rf_strength(void);                   /* 0 to 511, half-decibel steps */
void rf_was_quiet(void);                 /* call when leaving a channel with nothing on it */
int rf_near(void);
int rf_open(const chan_t *c);            /* 1 = a signal, with the right tone if one is set */
void rf_sound(const chan_t *c, int on);
int rf_can_send(uint32_t f);             /* a band this radio covers and has factory power values for */
int rf_send(const chan_t *c);            /* starts transmitting; 0 = refused, and nothing was switched on */
void rf_send_end(void);
void rf_calibrate(void);                 /* reads the factory calibration; call once, before the rest */
void rf_squelch(int level);              /* 0 to 9 */


/* ---- short messages between Kraken radios: 16 bytes, with the chip's own check ---- */
void rf_mail_on(void);                   /* listens for them; call after tuning */
int rf_mail_get(uint8_t *b);             /* 1 = a whole one came in */
void rf_mail_send(const uint8_t *b);     /* while transmitting */
int rf_mail_sent(void);                  /* 1 once it is out */

/* ---- listening for weather warnings ---- */
void rf_guard(uint32_t f);               /* tunes without a sound from the speaker */
int rf_signal(void);                     /* 1 = a station is there */
int rf_level(void);                      /* how loud its sound is, 0 to 127, in decibels */
void rf_data_on(int upside_down);        /* the chip's own receiver for NOAA's warning codes, from the start */
int rf_data(uint8_t *out);               /* new bytes from it, up to 16; -1 = a message has just begun */
void rf_data_off(void);
void rf_tone(uint32_t hz);               /* a tone in the speaker; the receiver is off meanwhile. 0 = stop */

#endif

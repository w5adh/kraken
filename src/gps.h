/* Reads the GPS receiver's text messages (NMEA). Knows nothing about the hardware. */
#ifndef KRAKEN_GPS_H
#define KRAKEN_GPS_H
#include "ui.h"

int gps_byte(ui_t *u, uint8_t c);        /* 1 = a good message of a kind Kraken doesn't need has just ended, 2 = one it does */

#endif

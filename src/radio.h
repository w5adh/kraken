#ifndef KRAKEN_RADIO_H
#define KRAKEN_RADIO_H
#include "ui.h"

void radio_init(void);
void radio_stop(void);                   /* ends any transmission and any sound */
void radio_poll(ui_t *u, uint32_t now);  /* call often */
int radio_live(void);                    /* 1 while a call is being heard */

#endif

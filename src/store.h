#ifndef KRAKEN_STORE_H
#define KRAKEN_STORE_H
#include "ui.h"

int store_load(void);                    /* finds the radio's channels; returns how many */
void store_recall(ui_t *u);              /* the settings saved last time */
void store_keep(const ui_t *u);          /* saves them if they changed */
void store_forget(void);

#endif

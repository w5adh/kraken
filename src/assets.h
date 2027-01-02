/* Made by tools/make_assets.py. Do not edit. */
#ifndef KRAKEN_ASSETS_H
#define KRAKEN_ASSETS_H
#include "gfx.h"
#define KRAKEN_VERSION "Version 0.14.0"
#define KRAKEN_W 128
#define KRAKEN_H 74
#define BODY_BOX 0, 1
#define BODY_SIZE 128, 73
#define DARK_BOX 2, 29
#define DARK_SIZE 124, 37
#define EYE_BOX 54, 36
#define EYE_SIZE 22, 10
#define WORD_W 104
#define WORD_H 25
#define TENTACLE_W 152
extern const font_t font_name, font_long, font_town, font_small, font_huge;
extern const uint8_t kraken_body[], kraken_dark[], kraken_eye[], kraken_word[];
extern const uint16_t tentacle_top[], tentacle_bot[], suckers[10][3];
#endif

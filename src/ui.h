/* Kraken screens and what the keys do. Knows nothing about the radio's hardware. */
#ifndef KRAKEN_UI_H
#define KRAKEN_UI_H
#include <stdint.h>
#include "storm.h"

struct font_s;
#define NAME_LEN 12
#define THEMES 10

enum { CH_AM = 1, CH_LOW = 2, CH_LISTEN = 4, CH_NARROW = 8, CH_SKIP = 16, CH_MID = 32 };  /* CH_LISTEN: the user's lock */

typedef struct {
    char name[NAME_LEN + 1];
    uint32_t rx, tx;                                      /* in units of 10 Hz; tx 0 = none */
    uint16_t tone;                                        /* transmit tone, tenths of a hertz; 0 = none */
    uint8_t flags;
    uint16_t rx_tone;                                     /* as stored: 600 up = tenths of a hertz, 1 to 210 = DCS */
} chan_t;

typedef struct {
    uint16_t bg, panel, low, line, arm, acc, hot, hotarm, hot2, text, mut;
} theme_t;

enum { SC_START, SC_HOME, SC_RX, SC_TX, SC_LOCKED, SC_MENU, SC_CHANNELS, SC_ZONES, SC_SCOPE, SC_GPS, SC_COLORS, SC_ABOUT, SC_MISSED, SC_CLOCK, SC_QUICK, SC_TUNED, SC_NEAR, SC_STORM, SC_ALERT, SC_SCREEN, SC_SATS, SC_SAT, SC_SET,
       SC_TYPE, SC_EDIT, SC_NAME, SC_SAVE, SC_FM, SC_GROUP, SC_MATE };
enum { FOR_LISTENING, FOR_RX, FOR_TX };                 /* what is being typed */
#define FM_LOW 875                                        /* 0.1 MHz */
#define FM_HIGH 1080
#define MATES 6
enum { MAIL_IDLE, MAIL_WAIT, MAIL_GOING, MAIL_SENT, MAIL_BUSY, MAIL_NO };      /* where you are, on its way to your group */
typedef struct { uint32_t call, at; int32_t lat, lon; uint8_t old, battery; } mate_t;     /* at: ms, when it was heard; old: not where they are now */
#define ALERTS 6
#define DIM_N 6
#define DARK_N 6
#define ZONES_TIME 32                                     /* seven US ones, then UTC -12 to +12 */
enum { REF_LOCK, REF_BAND, REF_TIME };                  /* locked, outside this radio's bands, talked too long */
enum { KEY_UP, KEY_DOWN, KEY_OK, KEY_BACK, KEY_AB, KEY_PTT_ON, KEY_PTT_OFF, KEY_SCAN, KEY_WATCH,
       KEY_QUICK, KEY_1, KEY_2, KEY_3, KEY_4, KEY_5, KEY_6,
       KEY_SIDE, KEY_ZONES, KEY_SCOPE, KEY_DIGIT, KEY_VFO = KEY_DIGIT + 10 };       /* A/B, VM and BAND are on the UV-K5 Plus; KEY_DIGIT + 0 to 9 come where ui_digits says so */
/* KEY_2 and KEY_5 are Up and OK outside the quick menu */

#define MISSED 12
#define SCOPE_N 48                                        /* bars in the band scope, 25 kHz apart: 1.2 MHz */
#define FALL_N 50                                         /* rows of waterfall, two a sweep: about 17 seconds */
#define SCOPE_HALF (SCOPE_N * 1250)                       /* from the middle to an edge, in 10 Hz */
typedef struct { uint8_t zone, chan, count; uint32_t first, last; } missed_t;  /* times in ms since start */

typedef struct {
    uint8_t screen, active, theme, saved_theme;
    uint8_t zone[2];
    uint8_t chan[2];
    uint8_t cursor, menu;
    uint8_t scanning;
    uint8_t single;                                       /* listen to the active side only */
    uint32_t flipped;                                     /* ms: when that was changed during a call */
    uint8_t torch, monitor, squelch;                      /* light on; squelch held open; 0 to 9 */
    uint8_t quick_zone, quick_chan, reverse, power;       /* for that one channel: listen to its input; 0 = as stored, 1 high, 2 mid, 3 low */
    uint8_t skip_n;
    struct { uint8_t zone, chan; } skip[16];              /* left out of the scan until the radio is switched off */
    uint8_t changed;                                      /* goes up when the radio must tune again */
    uint8_t rx_side;                                      /* which side the call is on */
    uint8_t no_transmit, no_channels;                     /* the factory calibration is missing; nothing is stored */
    uint8_t refused;                                      /* why PTT did nothing: a REF_ value */
    uint8_t pc;                                           /* the PC is reading or writing channels */
    uint8_t meter;                                        /* lit suckers, 0 to 10 */
    uint16_t volts;                                       /* of the battery, in millivolts; 0 = not known */
    uint8_t battery;                                      /* 0 to 100, 255 = not known */
    uint8_t second, hour, minute;                                 /* hour 255 = not known */
    uint16_t seconds;                                     /* of this call */
    uint8_t gps_fix, sats;
    int32_t lat, lon;                                     /* ten-thousandths of a degree */
    int16_t alt_ft, heading;                              /* heading -1 = standing still */
    uint8_t gps_off;                                      /* the user switched the receiver off */
    uint8_t timed;                                        /* the clock has been set */
    uint8_t tz, h24;                                      /* a row of the time zone list; 24-hour clock */
    uint16_t day;                                         /* days since January 1, 2000 when the time was last set; 0 = not known */
    uint32_t utc, utc_at;                                 /* seconds into that day, and the ms it was read */
    uint32_t gps_heard, fixed_at;                         /* ms; 0 = nothing from the receiver yet */
    missed_t missed[MISSED];                              /* newest first; kept until the radio is switched off */
    uint8_t missed_n, unseen;                             /* unseen: calls since the list was last opened */
    missed_t wait;                                        /* a call that just ended; a key press within ten seconds clears it */
    uint32_t now, touched;                                /* ms; touched = the last key press */
    uint32_t scope_mid;                                   /* 10 Hz units */
    uint8_t scope[SCOPE_N];                                    /* 0 to 54 */
    uint8_t scope_hit;                                    /* the bar that is a real signal, 255 = none */
    uint8_t scope_zone, scope_chan;                       /* the saved channel it belongs to; zone 255 = none, 254 = still looking */
    uint8_t scope_pick;                                   /* a bar chosen with the arrows, 255 = follow the strongest */
    uint8_t peak[SCOPE_N];                                /* the highest each bar has been, slowly falling */
    uint8_t fall[FALL_N][SCOPE_N], fall_at;               /* the waterfall: 0 to 31 over the noise, and the newest row */
    chan_t tune;                                          /* what the scope tuned to, heard in place of the active side */
    uint8_t tuned, tune_find;                             /* in use; still finding its exact frequency */
    uint8_t tune_from;                                    /* the screen it was chosen on */
    uint8_t dim, dark, wake;                              /* rows of the lists of times: when to dim, when to go dark; calls light the screen */
    uint32_t lit;                                         /* ms: when something last happened worth lighting the screen for */
    uint8_t placed;                                       /* lat and lon are known: from GPS now, or from the last time */
    uint8_t storm;                                        /* Storm Watch: 0 off, 1 warnings for where you are, 2 all of them */
    uint8_t wx_chan, wx_meter;                            /* the NOAA channel in use, 0 to 6; its strength plus one, 0 = none heard */
    uint8_t wx_flip;                                      /* how the chip gives NOAA's data: 2 = upside down, 0 = not learned yet */
    uint8_t storm_say;                                    /* 1 the siren, 2 the announcer, 0 neither */
    uint8_t alerts_n;
    alert_t alert[ALERTS];                                /* newest first */
    alert_t kept;                                         /* what the trial alarm covers for the moment */
    uint8_t trial;                                        /* the alarm on the screen is only a trial */
    uint8_t live;                                         /* a call is being heard */
    uint32_t scope_seen;                                  /* ms: when that signal was last there */
    uint8_t typed[10], typed_n;                           /* a frequency; or month, day, year, hour, minute, in your own time */
    uint8_t type_for, type_bad;                           /* a FOR_ value; what was typed can't be used */
    chan_t ed;                                            /* the channel being changed */
    uint8_t ed_zone, ed_chan, ed_on;                      /* where it is, chan 255 = nowhere yet; its tone is being chosen */
    char word[NAME_LEN + 1];                              /* a name being typed */
    uint8_t word_n, word_key, word_call;                  /* the last key, 255 = none; it is your callsign */
    uint32_t word_at;
#ifndef K5PLUS
    uint8_t fm_trying, fm_dead;                           /* looking for the clock it runs from; it runs from none */
#endif
    uint8_t fm, fm_seek, fm_meter, fm_station, fm_save;   /* the broadcast receiver: in use, looking for the next station; 0 was pressed, a number comes next */
    uint16_t fm_at, fm_set[9];                            /* 0.1 MHz; your nine stations, 0 = none */
    uint32_t me;                                          /* your callsign, packed; 0 = not given */
    uint8_t share, group, mail;                           /* 0 only when asked, 1 after you talk, 2 every five minutes; 1 to 99; a MAIL_ value */
    uint8_t mates_n, mate;
    uint32_t mail_at, shared, mate_at;                    /* ms: when that changed; the last time it was sent; when somebody was last heard */
    mate_t mates[MATES];                                  /* newest first */
} ui_t;

/* The channel store: a demo list now, the radio's own memory later. */
int store_zones(void);
const char *store_zone_name(int zone);
int store_count(int zone);
void store_get(int zone, int i, chan_t *out);
int store_total(void);
int store_write(int zone, int i, const chan_t *c);        /* c = 0 deletes; i = -1 finds a free place. Where it is now, or -1 */
void store_set_lock(int zone, int i, int locked);

extern const theme_t themes[THEMES];
extern const char *const theme_names[THEMES];

uint32_t dcs_word(unsigned index);                        /* the 23-bit word for a stored DCS number */
int dcs_code(unsigned index);
int ui_in_band(uint32_t f);
int ui_can_transmit(const chan_t *c);
void ui_channel(const ui_t *u, int side, chan_t *c);      /* the channel on a side, with the quick menu's changes */
void ui_tuned(ui_t *u, uint32_t f);                       /* the exact frequency of what the scope tuned to */
void ui_scope_row(ui_t *u);                               /* half a sweep: the waterfall moves on */
void ui_scope_done(ui_t *u);                              /* every bar has been measured again */
int ui_skipped(const ui_t *u, int zone, int chan);
void ui_init(ui_t *u);
void ui_key(ui_t *u, int key);
void ui_heard(ui_t *u, int zone, int chan, uint32_t from, uint32_t to);  /* a call has ended */
int ui_light(const ui_t *u);                              /* 0 dark, 1 dim, 2 bright */
void ui_trial(ui_t *u);
int ui_digits(const ui_t *u);                             /* the number keys are numbers here */
void ui_mail_out(const ui_t *u, uint8_t *b);              /* 16 bytes that say where you are */
void ui_mail_in(ui_t *u, const uint8_t *b);
void ui_mail_state(ui_t *u, int state);
#ifdef K5PLUS
void ui_first_place(ui_t *u);
#endif
int ui_alert(ui_t *u, const alert_t *a);                  /* a warning came in; 1 = sound the alarm */
int ui_bars(int strength);                                /* 0 to 10; in radio.c */
void ui_tick(ui_t *u, uint32_t now);                      /* call often */
void ui_draw(const ui_t *u);                              /* draws the current strip */
int ui_fit(const char *call, const char *place, int w, const struct font_s **f, const struct font_s **p);
int ui_zone_from(int hours);                              /* the time zone row for Baofeng's own setting */
int ui_split(const char *name, char *call, char *place);  /* 1 = CALLSIGN/PLACE */

#endif

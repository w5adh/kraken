/* The two boards sold as the UV-17 Pro GPS family, told apart by the processor's own ID register.
 * Pins and registers were read from Baofeng's firmware files, not measured on a radio. */
#ifndef KRAKEN_BOARD_H
#define KRAKEN_BOARD_H
#include <stdint.h>

enum { BOARD_UNKNOWN, BOARD_M0, BOARD_M4 };
enum { PATH_NONE, PATH_VHF, PATH_UHF };

int board_detect(void);
void board_init(int board);              /* clocks, and every pin at the level Baofeng rests it at */
void board_path(int path);               /* which receive path is on; turns both transmit paths off */
void board_path_tx(int path);            /* the transmit path; turns both receive paths off first */
void board_lamp(int on);
int board_battery(void);                 /* a new reading in millivolts, or 0 when there is none yet; never waits for one */
void board_torch(int on);                /* the flashlight */                 /* the red transmit lamp */
int board_fm_lost(void);                  /* the radio chip's sound has been on since: the broadcast chip lost its power */
void board_fm_power(int on);              /* UV-17 Pro GPS only */
void board_fm_sound(int on);             /* the speaker on the broadcast chip, whenever the radio chip has nothing to say */
void board_fm_wire(int ck, int d);       /* its two wires; d = 2 lets go of the data wire */
int board_fm_read(void);
void board_audio(int on);                /* speaker amplifier, fed from the radio chip */
enum { LIGHT_OFF, LIGHT_DIM, LIGHT_ON };
void board_backlight(int how);
int board_ptt(void);
int board_switched_off(void);            /* the volume knob has been clicked off */
void board_power_cut(void);              /* lets go of the supply */
int board_turned(void);                   /* UV-22 only: clicks of the channel knob since the last look, clockwise counts up */
int board_key(void);                     /* raw key code, 0 to 17, or -1 */
void board_service(void);                /* watchdog, and the cable's "go to update mode" request */

uint32_t board_mhz(void);

uint32_t clock_ms(void);                 /* since start; call something here at least every 100 ms */
void delay_us(uint32_t us);
void delay_ms(uint32_t ms);

/* the radio chip's three wires */
uint16_t rf_read(uint8_t reg);
void rf_write(uint8_t reg, uint16_t v);

void board_gps(int on);                  /* the receiver's power, and its serial port */
int board_gps_byte(void);                /* the next byte from it, or -1 */
void board_gps_say(const char *s);       /* sent in the background; s must stay put */
void board_listen(void);                 /* takes in waiting bytes; each has about a millisecond to be fetched */
int board_byte(void);                    /* the next byte from the cable, or -1 */
void board_send(const void *p, int n);
int board_cable_busy(void);              /* data is arriving: the talk key shares that wire */
void board_restart(void);

/* the memory chip. Writes are refused outside the channels, zone names and Kraken's own settings;
 * the factory calibration, at 0xF000, can never be written. */
void nor_read(uint32_t addr, void *out, int n);
int nor_may_write(uint32_t addr, int n);
int nor_program(uint32_t addr, const void *p, int n);   /* turns ones into zeros only; checks itself */
int nor_erase(uint32_t sector);                          /* 4 KB */

void lcd_init(void);
void lcd_window(int x, int y, int w, int h);
void lcd_pixels(const uint16_t *p, int n);
void lcd_on(void);

#endif

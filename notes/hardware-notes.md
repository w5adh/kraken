# Baofeng UV-17 Pro GPS: hardware notes for Kraken

Source: Baofeng firmware `UV17PRO_401_NRF_V1.11_240808.kdhx`, decoded and read without a radio.
SHA-256 `bcd22e47bdf2f50fa8169df92f872be8647abe99393c436e233636c0908aad3f`

**Status: read from firmware files only. Nothing has been checked on a radio. Two different boards exist, and the owner's 1.03 radio is not confirmed as either one. The first sections describe the 1.11 file.**

Marks: **R** = read directly in the 1.11 code. **I** = inferred.

## Processor and loader

| Item | Finding | Mark |
|---|---|---|
| Processor | ARM Cortex-M0 with STM32F0-style registers; fits the FT32F072 family used in the UV-32 | I |
| Program start | 0x08001000, behind a 4 KB loader | R |
| Program size | 120,392 bytes, about 117.6 KB | R |
| Room for programs | 120 KB, if the flash is 128 KB as on the UV-32 | I |
| Stack top | 0x20005798, so at least 22 KB of RAM | R |
| File scrambling | Same `KDHT` / `RBGI` scheme as the UV-32 and UV-21 Pro | R |
| Loader | Expected to be the same KDH loader | I |
| Cable ID | `PROGRAMCOLORPROU`, model reply `UV17PRO` | R |

## Pins

| Part | Pins | Mark |
|---|---|---|
| Screen data D0-D7 | PB8-PB15 | R |
| Screen select / command-data / write / reset | PC10 / PC12 / PF6 / PC11 | R |
| Radio chip select / clock / data | PB0 / PC5 / PC4 | R |
| FM broadcast chip clock / data | PC8 / PC7, two-wire, address byte 0x20 | R |
| Receive path VHF / UHF | PC13 / PC6 (high = selected) | R |
| Transmit path VHF / UHF | PC2 / PC3 (high = selected; Kraken holds both low) | R |
| Speaker amplifier | PC14 (high = on) | R |
| Audio source, and the FM chip's power | PA12 (high = radio chip, and the FM chip is off; low = FM chip, which then needs about half a second before it listens) | R, and the owner's radio |
| Backlight / power hold / power switch | PA4 high = on / PC15 high = stay on / PC0 high = switched off | R |
| Keypad columns | PB2-PB5 | R |
| Keypad rows | PB8-PB11, shared with the screen | R |
| Memory chip select | PA8 | I |
| Lamps and light | PD2 transmit lamp, PC9 probably the receive lamp, PF4 probably the flashlight | I |
| PA10 | Read as an input; PTT on the UV-32 | I |

## Screen

160 x 128, 16-bit color, landscape (MADCTL 0x60). The start-up sequence matches an ST7735S.

## Second board: UV-18 Pro NRF 1.03

Source: `UV18Pro_NRF_NORX_V1.03_240306.kdhx`, SHA-256
`f3c764a887be2b2d8185dcc314464c129f09f9bdb30b5183df44c7351ba85727`. A sister radio's firmware with
the same version number as the owner's radio.

**It is built for a different processor and a partly different board from the 1.11 file.**

| Item | 1.11 (UV-17 Pro, "401") | 1.03 (UV-18 Pro) | Same? |
|---|---|---|---|
| Processor | Cortex-M0, STM32F0-style | Cortex-M4 class, STM32F1-style registers, no floating-point code seen (fits an Artery AT32F415-type part, inferred) | No |
| File scrambling, start address 0x08001000 | KDHT / RBGI | KDHT / RBGI | Yes |
| Cable ID | PROGRAMCOLORPROU | PROGRAMCOLORPROU | Yes |
| Screen | ST7735S type, 160 x 128 | Same type, size and start-up values | Yes |
| Screen data, select, command-data, reset | PB8-15, PC10, PC12, PC11 | PB8-15, PC10, PC12, PC11 | Yes |
| Screen write strobe | PF6 | PB7 | No |
| Radio chip select / clock / data | PB0 / PC5 / PC4 | PB0 / PC5 / PC4 | Yes |
| Memory chip select | PA8 | PA8 | Yes |
| FM chip bus | PC7, PC8 | PC3, PD2 | No |
| Keypad scan group | PB8-PB11 | PB9-PB12 | No |
| Receive path VHF / UHF | PC13 / PC6 | PC13 / PC6 | Yes |
| Transmit path VHF / UHF | PC2 / PC3 | **PA12** / PC7 | **No** |
| Audio source | **PA12** | PC2 | **No** |
| Speaker / backlight / power hold | PC14 / PA4 / PC15 | PC14 / PA4 / PC15 | Yes |
| Power switch | PC0 | PC1 | No |

Inference: the "401" in a file name marks the Cortex-M0 board, and plain "NRF" the Cortex-M4 one.
A 1.03 radio would then freeze on 1.11 because that file is for the other processor. Not proven
for the owner's radio.

Design consequence: Kraken should read the processor ID at start-up, choose the matching pin set,
and stop with nothing driven if it recognizes neither.

## Compared with the UV-32

About 44% of the 1.11 code matches UV-32 stock 0.30 in instruction runs. The processor family, file format and cable ID match. The screen, radio-chip bus, FM chip and keypad wiring do not, so **a UV-32 build must never be loaded on this radio**.

## Still unknown

- Which of the two boards the owner's UV-17 Pro GPS (1.03) has
- A tested way back to stock 1.03

## Channel memory

Read from CHIRP's driver and matched to addresses in both firmware files: 1,000 records of 32 bytes from address 0 (ten zones of 100), zone names at 0xA200, 16 bytes each. Kraken reads it and never writes it.

PA12 is only an audio switch on the 1.11 board but the VHF **transmit** switch on the 1.03 board, so the processor check has to come before any pin is touched.


## Transmit (both firmware files agree)

Order: speaker and receive paths off; chip register 0x37 = 0x1D0F; 0x30 = 0; frequency in 0x38 and 0x39; width in 0x43; tone in 0x51, 0x07, 0x08, 0x52; 0x30 = 0xC1FE; amplifier setting in 0x36; then the transmit path pin.

Factory values in the memory chip:

| Address | What |
|---|---|
| 0xF000 / 0xF040 / 0xF080 | Amplifier setting for high / mid / low. Each has four rows of 16: 400 MHz up by 10, 130 MHz up by 3, 200 MHz up by 5, 350 MHz up by 5 |
| 0xF210 | Microphone gain, tone level, digital code level; the seventh byte is the frequency trim, 8 = none, half a part per million a step |
| 0xF230 | Band limits, sent as the answer to "F" on the cable |

Register 0x36 is the setting in the high byte, and 0xFF (0xD7 on low power) in the low byte.

In a channel record, bit 0x40 of byte 15 means **narrow**. CHIRP names that field "wide", but lists the choices as wide, narrow. Byte 14: 0 high, 1 low, 2 mid.

## GPS

| Item | 1.11 board (M0) | 1.03 board (M4) |
|---|---|---|
| Power pin, low = on | PC1 | PC0 |
| Serial port | USART2, PA2 out, PA3 in | the same |
| Speed | 9,600 baud | 9,600 baud |

The receiver speaks NMEA. Baofeng's firmware sends it `$PCAS03`, a CASIC command that picks which messages come and how often. Kraken asks for GGA and RMC once a second.

## Settings in the memory chip

Baofeng's firmware keeps the VFO settings at 0x8000 and the menu settings at 0x9000 as running logs, not at fixed places. The first bytes are a row of bits, lowest first, where a cleared bit is a used record. Records start 16 bytes in: 0x42 bytes each at 0x8000, 0x60 at 0x9000, ending in a CRC-16/XMODEM, low byte first. Byte 0x3B of a 0x9000 record is the GPS time zone: 0 to 24 for UTC -12 to +12. Blocks 0xC000 and 0xD000 appear nowhere in either firmware file; Kraken keeps its own settings at 0xC000 if that block is blank.

## The owner's radio: 1.03 on a Cortex-M4, read from a full backup

Source: a backup made on 31 December 2026 with Kraken's own backup tool, the first Kraken code to run on a real radio. The processor ID is 410FC241, a Cortex-M4. This radio is **wired like the 1.11 (Cortex-M0) board**, not like the UV-18 Pro. Its pin setup values match the 1.11 file's for every port. So the M4 pins in the two tables that compare the boards are the UV-18 Pro's and are wrong for a UV-17 Pro GPS. Kraken 0.5 and earlier used them, and the screen would have stayed dark. Version 0.6 uses this radio's pins.

| Item | Found |
|---|---|
| Screen write | PF6 |
| Transmit path VHF / UHF | PC2 / PC3 |
| Audio source, power switch, GPS power, transmit lamp | PA12, PC0, PC1, PD2 |
| Key rows and key order | PB8-PB11, same as 1.11 |
| Flash page size | 1 KB: loading the 1 KB backup tool left the next page whole |
| Loader | Starts the program if its first word, masked with 2FFE0000, is 20000000. Runs the processor at 96 MHz |
| Memory chip ID | 20 40 15, 2 MB |

The missing first page was rebuilt from the UV-18 Pro 1.03 file. 21 values differ, all found in the radio's own remaining code. The result started under the radio's own loader in a simulator and showed its home screen and menu.

## Keys and screen edge, settled on the owner's radio

Key codes, found by pressing each position in the rebuilt 1.03 firmware and confirmed by the owner's report: 0 SK2, 1 SK1 (flashlight on PF4), 2 green menu, 3 up, 4 down, 5 blue, 6-8 1-3, 10-12 4-6, 14-16 7-9, 13 zero, 9 star, 17 pound. Byte 0x34 of a 0x9000 record is what SK2 does: 7 FM, 28 scan, 29 search.

The radio's frame hides the right edge of the 160-column screen. Lining up a photo of the original version screen with the same screen in the simulator puts the edges of the glass at about columns 0 and 150, and straight on a little less shows at the right. Kraken 0.9 draws in the first 148 columns.

## Squelch levels and receive sound

From the 1.03 firmware's code, checked by running it on twenty frequencies and nine levels. The factory calibration holds the squelch table: 0xF0C0 opening level by squelch setting (0 to 9), 0xF0D0 closing level, then four rows that are taken away from both: 0xF0E0 for 400 MHz up (by 10 MHz), 0xF0F0 for 130 to 180 (by 5), 0xF100 for 200 to 300 (by 5), 0xF110 for 350 to 400 (by 5). Anything else uses 0xF0C9 less 0xF0F0, closing 3 lower. The result goes into register 78 as open << 8 | close; squelch 0 is 1000. Kraken 0.7 and earlier used fixed levels, about 5 dB too strict on VHF and 17 dB on UHF.

Receive sound is register 48 = 800F | gain << 4, with the gain from 0xF213 (wide) or 0xF214 (narrow), or B3AA for AM. Register 40 is set to 04D2.

## Battery

Both boards measure it on PA1, channel 1 of the first converter, with the longest sampling time. Baofeng uses the top 8 of 12 bits: volts = reading x 0.0492 - 0.3. Its six icon levels are factory calibration at 0xF200; on the owner's radio 81 85 87 94 A5 B6, which is 6.0 V for switching off and 8.65 V for charging. Kraken uses all 12 bits, averages them, skips the time while transmitting, and turns volts into a percentage with a common curve for two lithium cells, so the percentage is an estimate.

## Storm Watch and the data receiver (not yet seen working on a radio)

The radio chip's data sheet lists a receive setting for NOAA's SAME codes: register 58 bits 3-1 = 010, with bits 12-10 = 000. Baofeng's firmware never uses it. Its own data messages use 58 = 00C1, 70 = 00E0, 72 = 3065 (1,200 bits a second), 5D = 0F00, 59 = 4028 then 1028, 3F = 2000, and read eight words from 5F. Kraken keeps those steps and changes the rate (72 = 1501 for 520.83), the setting (58 = 03C5), the sync (5A = ABAB, which matches the run-up whichever end of a byte the chip starts from), the length (5D = FF00) and the interrupts (3F = 3001: sync, four words, done).

Which way up and in which order the chip gives the bits is not known. `storm.c` tries every order on what it gets, `guard.c` turns the data over when a whole burst goes by without a sync, and the way that works is saved.

Loud and even sound, read from register 6F, is what makes the radio stay on the weather channel. If no code is read, 4.8 seconds of it counts as the 1050 Hz alarm tone. The `?` answer on the cable ends with `wx`, then the channel, looks, stays, syncs, messages, the last level and the highest level: send those along with any report.

The siren is made as Baofeng makes its key beeps: 70 = BCxx, 71 = the pitch, 30 = 0302, which has no carrier and no amplifier.

## The free part of the memory chip

In the owner's backup 0x14C000 to 0x1FFFFF is blank. Kraken keeps the map and the lists from there to 0x1FEFFF. The layout is at the top of `site/atlas.js`. The cable commands are X and three address bytes, high first, with 64 data bytes (answer: 06), and Y and three address bytes (answer: the same four bytes and 64 more).

## Dimming the backlight

PA4 only switches it. Kraken dims it by having TIM3 and DMA channel 3 write the port's set and clear register 200,000 times a second, two steps on and eight off. Checked in the simulator only. If the timer did not run, the light would just stay on.

## Satellites

`site/orbit.js` reads two-line elements and works out SGP4's fixed values; the radio keeps 96 bytes for each satellite and does the rest in whole numbers (`src/orbit.c`). Against full SGP4 with real orbits from 31 December 2026 it was within 0.5 km after 7 days and 3.1 km after 15. Frequencies are from AMSAT's FM list. While tuned, the receive frequency is moved whenever it is 500 Hz off, by writing registers 38, 39 and 30 without closing the sound; whether that clicks on a real radio is not known yet. The squelch is set to 1 and Storm Watch waits. The talk frequency is set when the talk key goes down.

## UV-22 (both of the owner's radios), read over the cable on 1 January 2027

Screen with 8 held: UV22NRF, V0.10, BF. Blue round sticker M. Answers `PROGRAMBFNORMALU`, model `UV22    +L00000`. The two radios have the same factory calibration, byte for byte, in the UV-17 Pro GPS's layout. Its bands: 136-174, 400-520, 200-260. Chip and wiring not known yet.

### Wiring, read from its own 0.10 firmware (copied from radio 1 with a one-page reader, 1 January 2027)

AT32F421, as in the UV-K5 Plus. Every byte after the first 1 KB of the program was read; the first 1 KB is the reader's. Not yet checked on the radio, except the cable.

| Part | Pins |
|---|---|
| Clock | internal 8 MHz / 2 x 27 = 108 MHz; no crystal used |
| Screen (SPI2, same start-up values as the UV-K5 Plus, 0x36 = A0) | PB13, PB15, select PB12, command PC15, reset PB8, light PF7 (on or off) |
| Memory chip (SPI1) | PA5, PA6, PA7, select PA2 |
| Radio chip | select PB3, clock PB5, data PB6 |
| FM chip | clock PA4, data PB6 |
| Receive | below 300 MHz: radio chip's 0x33 bit 0x20; above: PA13 high |
| Transmit | below 300 MHz: 0x33 bit 0x08; above: bit 0x04 |
| Lamps | PB7 high while talking; green: 0x33 bit 0x10 |
| Speaker amplifier | PB2 high |
| Keys | columns PB0, PB4, PB10, PB11 pulled low in turn; rows PC13, PC14, PF6, PB14. Side keys pull PC14 (1) and PB14 (0) down by themselves. Same key codes as the UV-17 Pro GPS |
| Channel knob | PA8, PA15 |
| Talk key, cable | PA10, PA9 |
| Battery | PA1; volts = top 8 bits x 0.0482 |
| PA14 | driven low at the start, and before a restart; purpose unknown, kept low |
| Power switch | the code looks at PB9, which it also drives low, so it never sees anything there. The reader ran without holding any pin, so the knob seems to cut the supply itself |

Checked on the owner's radio with 0.13.3, 1 January 2027: screen, keys, receive and transmit through repeaters, NOAA and FM broadcast all work, so the wiring above is right. Corrections: the side key on PC14 is SK2 (0) and the one on PB14 is SK1 (1); the knob counts the other way round; the frame hides about the top five rows of the screen (`DOWN` and `HEAD` in src/gfx.h); the FM chip's own seek did not work, so 0.14.0 looks for stations itself (src/fm.c).

Scanning, 0.14.0: the owner's videos of a UV-17 Pro GPS showed about 400 ms a channel on GMRS and 60 on marine VHF. The long look for weak signals was triggered by UHF hiss alone. Kraken now learns the usual hiss of each band (`rf_was_quiet` in src/rf.c); `sim/scan.py` checks it.

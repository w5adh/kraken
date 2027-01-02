# Kraken

New firmware for the Baofeng UV-17 Pro GPS, UV-K5 Plus and UV-22, with a browser installer, a codeplug editor and an emulator.

**Site:** <https://w5adh.github.io/kraken/>

**Kraken has been used on the air on one real UV-17 Pro GPS** (original firmware 1.03, Cortex-M4): its owner has received and transmitted through an FM repeater with it. Power and audio have not been measured. Storm Watch has only been checked in a simulator, never against a real warning, so never make it your only one.

**The UV-K5 Plus version (5RHNRF board) runs on a real radio**, where receiving, FM radio and loading the map have worked. It is the same program on other wiring (`k5plus/`). That radio has no GPS, so the website gives it up to eight places and the time. Its program memory is half the size, so its lettering lives in the memory chip, where the flasher puts it.

**The UV-22 version (UV22NRF board, V0.10) runs on a real radio**, which has hit and heard repeaters with it and played FM and NOAA stations. It is the UV-K5 Plus version on other pins (`UV22` in `k5plus/board.c`). The flasher backs the radio up first, but the original firmware cannot be put back yet: the backup tool takes the place of its first page.

Satellite tracking has only been checked in a simulator.

FM radio plays on the UV-K5 Plus; on the UV-17 Pro GPS it needed 0.13.3: the pin that picks the sound also feeds the FM chip, so the chip has to be given its settings after that pin goes low, as Baofeng's firmware does. My group has only been checked in a simulator.

Built: satellites, Storm Watch, Near me, a screen timer, receive, dual watch, missed calls, scan, band scope, transmit, GPS, a clock, zones, saved settings, listen-only locks, programming over the cable, FM broadcast, typing in a frequency, editing channels, My group.

## What is here

| Path | What |
|---|---|
| `src/ui.c` | Every screen, the key rules and the listen-only lock |
| `src/gfx.c` | Drawing, in 16-row strips so it needs only 5 KB of memory |
| `src/board.c` | Reads the processor ID, picks the matching pins; screen, keys, time, memory chip, radio chip wires |
| `src/rf.c`, `src/dcs.c` | Tuning, squelch, tones, sound and transmit, with the factory's power and trim values |
| `src/gps.c` | Reads the GPS receiver's messages |
| `src/link.c` | The programming cable, in the same language as Baofeng's firmware |
| `src/radio.c` | Dual watch, scan, calls and the band scope |
| `src/guard.c`, `src/storm.c` | Storm Watch: when to listen to NOAA, and reading its SAME codes |
| `src/atlas.c`, `src/angle.c` | The county and the closest repeaters from the map in the memory chip, in whole numbers |
| `src/orbit.c`, `src/sats.inc` | Satellites: orbits in whole numbers, passes, the globe and the sky |
| `src/fm.c` | The broadcast receiver, a separate chip (RDA5807) on two wires |
| `src/edit.inc` | Typing a frequency, editing and saving channels, names, the FM and group screens |
| `src/land.inc` | The globe's land, made by `tools/make_land.py` |
| `src/store_radio.c` | Reads the channels Baofeng's software put in the radio |
| `src/store_demo.c` | Sample channels for the key test |
| `src/assets.c` | Fonts, artwork and the twelve color schemes, made by `tools/make_assets.py` |
| `k5plus/`, `src/art.h` | The UV-K5 Plus: its pins, clock, screen and memory, and lettering read from the memory chip |
| `sim/k5.py` | The UV-K5 Plus file run in the simulator: every screen, storms, satellites, talking and the cable |
| `backup/` | A one-page tool that lets a PC read the radio's own firmware and memory chip. It writes nothing |
| `sim/backup.py` | Checks the backup tool's answers byte for byte on both boards, and Kraken's status line |
| `sim/radio.c` | A simulated radio that runs the real image on either board and stops if it transmits when it should not |
| `sim/run.py` | A day of simulated radio traffic with checks on what is heard |
| `sim/keys.c` | Three million random key presses, checking the transmit rules |
| `sim/readback.c`, `sim/names.c` | Check a channel list is read correctly and its names fit |
| `web/` | The same code in a web page |
| `sim/gps.py`, `sim/gps_unit.c` | A pretend GPS receiver, damaged messages, and the clock checked hour by hour to 2059 |
| `sim/battery.py` | The battery level at several voltages, and during a transmission |
| `sim/scope.py` | The band scope: still with only noise, right about whose signal it is |
| `sim/tune.py` | Tuning to a signal from the band scope, and back |
| `sim/quick.py` | Everything in the quick menu, and a weak UHF call |
| `sim/lookup.c` | Counties, distances, and weather codes in every bit order, against known answers |
| `sim/storm.py` | Simulated NOAA warnings: for this county, for another, unreadable, a test, during a call |
| `sim/near.py` | The map over the cable, then finding, tuning and keying the closest repeater |
| `sim/orbit.c`, `sim/orbit_make.js` | The radio's satellite sums against full SGP4, and its passes against a search second by second |
| `sim/sats.py` | Two whole passes: the screens, tuning, talking on shifted frequencies, and waking SO-50 |
| `sim/extra.py` | Typing a frequency, saving, changing and deleting channels, FM radio, and the group, on both radios |
| `make test-uv22` | The same runs on a simulated UV-22, and its channel knob |
| `sim/hold.py`, `sim/hold.c` | The key test again, with everything the UV-K5 Plus keeps in its memory chip closed to plain reads |
| `sim/light.py` | Dimming, going dark, and what wakes the screen |
| `sim/side.py` | The side keys, single watch, and that nothing is drawn under the radio's frame |
| `sim/missed.py` | Leaves the simulated radio alone through some calls and checks the missed calls list |
| `site/` | Builds the website into `docs/`; see `site/README.md` |
| `notes/hardware-notes.md` | What was learned from Baofeng's files about the two boards |

Loading the backup tool replaces the first part of the radio's own firmware, so the radio stops working until Kraken or a rebuilt original is loaded.

## Build and test

Needs `clang`, `lld`, `llvm-objcopy` and `gcc`.

    make
    make test
    make site

## My group: what goes over the air

Anyone may read or send these messages. The radio chip's own modem sends them, with the settings Baofeng's firmware uses for its text messages (the register values are in `src/rf.c`), after 0.8 seconds of carrier. Each is 16 bytes, low byte first, with the chip's own check at the end:

| Bytes | What |
|---|---|
| 0 | `K` |
| 1 | 1, the version of this format |
| 2 to 5 | The sender's callsign, six letters in base 40: 0 = nothing, 1 to 26 = A to Z, 27 to 36 = 0 to 9, first letter highest |
| 6 to 8 | Latitude in ten-thousandths of a degree, signed |
| 9 to 11 | Longitude, the same way |
| 12 | Group, 1 to 99 |
| 13 | 1 = the last known or a chosen place, 0 = measured by GPS now |
| 14 | The sender's battery, in percent |
| 15 | A sum: start with 0x5A, and for each byte before it turn left by one bit, then XOR |

Nothing is sent until a callsign is entered, and never on a listen-only channel or over somebody who is talking.

## Rules the code keeps

- It transmits only while the talk key is held, for three minutes at most, or for the second it takes to send a My group message the user asked for or switched on. It does so only from 136 to 174, 220 to 260 and 400 to 480 MHz, and only if the factory calibration is there. A watchdog restarts the radio if the program hangs.
- The factory calibration can never be written.
- The channel name is always the largest text. In CALLSIGN/PLACE names, the place shrinks before the callsign does.
- NOAA weather frequencies, aircraft channels, 243.0 MHz and channels with no transmit frequency are always listen only.
- On a processor it does not recognize, Kraken touches no pins at all.

The processor check cannot tell a UV-17 Pro GPS from a different radio with the same processor, such as a UV-32. The page checks the radio's model first.

## Credits

County outlines: US Census Bureau, through [us-atlas](https://github.com/topojson/us-atlas) and [us-counties-10m-topojson](https://github.com/growella/us-counties-10m-topojson) (ISC licence). The Places page uses the list a visitor saves from [Hearham.com](https://hearham.com/repeaters); none are stored here. Satellite orbits come from CelesTrak or AMSAT the same way. The globe's land comes from Natural Earth (public domain) through Capsule+ (MIT), with the US from the Census outlines.

Pin and register facts were read from Baofeng firmware files; no Baofeng code is included. Lettering is Barlow Semi Condensed, SIL Open Font License 1.1.

Start-up register values and the DCS word method follow common practice for this chip family. The channel layout was learned from CHIRP; no CHIRP code is included.

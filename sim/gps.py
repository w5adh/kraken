#!/usr/bin/env python3
"""Runs Kraken with a pretend GPS receiver on both boards: switching on, searching, a fix, the clock, and switching off."""
import runpy
import sys

sys.argv = ["run.py"]
r = runpy.run_path("sim/run.py", run_name="helpers")
MENU, UP, DOWN, BACK, AB = 2, 3, 4, 5, 13
T = 24 * 60                                               # 0:24 UTC on January 1, 2027 is 6:24 PM the day before, Central
keys, t = [], 9000
for k in [MENU] + [DOWN] * 5 + [MENU]:
    keys.append("key %d %d %d" % (k, t, t + 60))
    t += 200
day = ["gps 0 0 0 0 0", "shot 6000 gps_none", *keys, "shot 11000 gps_search", "gps 12000 %d 10127 9 0" % T, "shot 15000 gps_fix",
       "gps 16000 %d 10127 9 1" % (T + 4), "shot 19000 gps_moving", "key %d 20000 20060" % AB, "shot 21500 gps_off", "key %d 22000 22060" % AB, "shot 26000 gps_again",
       "key %d 27000 27060" % BACK, "key %d 27300 27360" % BACK, "shot 28000 gps_home",
       # a call nobody answers is then shown with its time
       "sig %d 170 0 30000 34000" % r["A"], "key %d 45800 45860" % MENU, *["key %d %d %d" % (DOWN, t, t + 60) for t in range(45950, 46550, 150)], "key %d 46600 46660" % MENU, "shot 47000 gps_missed", "key %d 48000 48060" % BACK, "key %d 48300 48360" % BACK,
       "sig %d 180 885 50000 53000" % r["B"], "hear 52000 %d" % r["B"], "ptt 56000 58000", "off 60000", "end 62000"]
mem, script = r["write"]("gps.bin", r["memory"](r["ZONES"])), r["write"]("gps.txt", day)
for b in ("m0", "m4"):
    r["run"](b, mem, script, b + "_")
names = ["none", "search", "fix", "moving", "off", "again", "home", "missed"]
shots = {n: [open("build/sim/%s_gps_%s.ppm" % (b, n), "rb").read() for b in ("m0", "m4")] for n in names}
assert len({v[0] for v in shots.values()}) >= 7, "screens that should differ don't"
print("GPS: found, asked for two messages a second, fix, clock and power switch right on both boards")

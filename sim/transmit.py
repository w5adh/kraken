#!/usr/bin/env python3
"""Presses the simulated talk key on both boards and checks what goes out: frequency, power, tone, path."""
import runpy
import subprocess
import sys

sys.argv = ["run.py"]
r = runpy.run_path("sim/run.py", run_name="helpers")
Z = [("TESTS", [("HIGH 2M", 14671500, 14611500, 0, 885), ("LOW 70CM", 44452500, 44952500, 0, 0, True, True, 1),
                ("MID 220", 22394000, 22234000, 0, 1, False, True, 2), ("DCS INV", 46260000, 46260000, 0, 106),
                ("NOAA 4", 16247500, 16247500), ("AIR", 12150000, 12150000), ("MIL GUARD", 24300000, 24300000),
                ("NO TX", 14700000), ("CROSS", 14520000, 43200000)])]
UP = 3
# what the calibration in run.py says for each: level row minus the place in it, and the level's gain
want = [(14611500, 885, (240 - 16 - 5) << 8 | 0xFF), (44952500, 0, (90 - 4) << 8 | 0xD7), (22234000, 1, (160 - 32 - 4) << 8 | 0xFF),
        (46260000, 106, (240 - 6) << 8 | 0xFF), (0, 0, 0), (0, 0, 0), (0, 0, 0), (0, 0, 0), (43200000, 0, (240 - 3) << 8 | 0xFF)]
day, t = [], 2500
for f, tone, power in want:
    day += ["ptt %d %d" % (t, t + 900), "send %d %d %d %x" % (t + 500, f, tone, power), "shot %d tx_%d" % (t + 550, t), "send %d 0 0 0" % (t + 1150),
            "key %d %d" % (UP, t + 1300) + " %d" % (t + 1360)]
    t += 1700
# the first channel again after wrapping round: hear a reply right after talking, then talk too long
day += ["ptt %d %d" % (t, t + 600), "sig 14671500 175 0 %d %d" % (t + 700, t + 2500), "hear %d 14671500" % (t + 1600)]
t += 6000
day += ["ptt %d %d" % (t, t + 184000), "send %d 14611500 885 dbff" % (t + 179000), "send %d 0 0 0" % (t + 181000), "shot %d too_long" % (t + 181000)]
t += 186000
day += ["ptt %d %d" % (t, t + 60000), "send %d 14611500 885 dbff" % (t + 500), "off %d" % (t + 800), "end %d" % (t + 3000)]
mem = r["write"]("tx_mem.bin", r["memory"](Z))
script = r["write"]("tx.txt", day)
for b in ("m0", "m4"):
    r["run"](b, mem, script, b + "_")

# talk key already down at power-on, and a radio with blank calibration: neither may transmit
r["run"]("m0", mem, r["write"]("tx2.txt", ["ptt 0 6000", "send 5000 0 0 0", "ptt 6500 7000", "send 6900 14611500 885 dbff", "send 7300 0 0 0", "end 8000"]), "m0_")
blank = bytearray(r["memory"](Z))
blank[0xF000:0x10000] = b"\xff" * 4096
r["run"]("m4", r["write"]("tx_nocal.bin", bytes(blank)), r["write"]("tx3.txt", ["ptt 3000 4000", "send 3500 0 0 0", "shot 3600 nocal", "end 5000"]), "m4_")
print("transmit: frequency, power, tone and path right on every channel; listen-only channels stayed silent")

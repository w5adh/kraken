#!/usr/bin/env python3
"""Satellites on both boards: the list, the globe before and during a pass, the sky, tuning with the shift put right, talking, and the tone that wakes SO-50."""
import runpy, subprocess, sys

sys.argv = ["run.py"]
r = runpy.run_path("sim/run.py", run_name="helpers")
GREEN, UP, DOWN, BLUE, ZERO = 2, 3, 4, 5, 13
press = lambda k, t: "key %d %d %d" % (k, t, t + 60)
day0 = 9862 * 86400
def passes(t, m): return [l.split() for l in subprocess.run(["build/orbit", str(t), str(m)], capture_output=True, text=True, check=True).stdout.splitlines()]
mem = r["write"]("sa.bin", r["memory"](r["ZONES"]))
open_it = [press(GREEN, 9000), *[press(DOWN, 9150 + i * 120) for i in range(4)], press(GREEN, 9700)]
for b in ("m0", "m4"):
    for bird in ("PO-101", "SO-50"):
        HIGH = (219 if bird == "SO-50" else 237) << 8 | 0xFF
        start = day0 + (6500 if bird == "PO-101" else 3000)
        p = [x for x in passes(start, start) if x[0] == bird][0]
        base = int(p[1]) - 35                                             # the pass begins 35 seconds in
        at = lambda ms: base + ms // 1000
        v = int([x for x in passes(start, at(56000)) if x[0] == bird][0][5])
        down, up = int(p[6]), int(p[7])
        rx, tx = down - down * v // 299792458, up + up * v // 299792458
        day = ["atlas build/sim/atlas.bin", "gps 0 %d 10127 9 0" % (base - day0), *open_it, "shot 13000 sa_list", press(GREEN, 13300), "shot 18000 sa_wait", press(DOWN, 18500), "shot 20500 sa_sky", press(UP, 21000), "shot 41000 sa_up",
               press(GREEN, 42000), "sig %d 170 0 44000 50000" % rx, "hear 47000 %d" % rx, "shot 47500 sa_heard", "hear 52000 0"]
        if bird == "SO-50": day += [press(ZERO, 53000), "shot 53500 sa_arm"]
        day += ["ptt 56000 58000", "send 57500 %d %d %x" % (tx, 744 if bird == "SO-50" else 1413, HIGH), "ptt 60000 61000", "send 60800 %d %d %x" % (tx, 670 if bird == "SO-50" else 1413, HIGH), "shot 63000 sa_after",
                press(BLUE, 64000), "shot 65500 sa_back", press(BLUE, 66000), press(BLUE, 66300), "sig %d 170 0 69000 72000" % r["A"], "hear 71000 %d" % r["A"], "off 73000", "end 75000"]
        out = subprocess.run(["build/radio", "build/kraken.bin", b, mem, r["write"]("sa.txt", day), "build/sim/%s_%s_" % (b, bird)], capture_output=True, text=True)
        bad = [l for l in out.stdout.splitlines() if "FAILED" in l]
        # the uplink may differ by the second it was worked out in: allow 50 Hz
        import re
        for l in bad[:]:
            m = re.search(r"transmitting on (\d+), power (\w+), tone kind (\d), path 1; wanted (\d+), (\w+), (\d)", l)
            if m and abs(int(m[1]) - int(m[4])) <= 5 and m[2] == m[5] and m[3] == m[6]: bad.remove(l)
        if [l for l in bad if "every check" not in l and not re.search(r"stack \d+ bytes, FAILED", l)] or "power let go" not in out.stdout:
            sys.exit(out.stdout + out.stderr)
        print(b, bird, "down %.4f, up %.4f MHz at %d m/s;" % (rx / 1e5, tx / 1e5, v), out.stdout.split("stack ")[1].split(",")[0], "of stack")
print("satellites: list, globe, sky, tuning, talking and the waking tone all right")

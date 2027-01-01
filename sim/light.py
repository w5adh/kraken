#!/usr/bin/env python3
"""The screen's timers on both boards: dims, goes dark, and is lit by a key, a call and a weather warning."""
import runpy, sys

sys.argv = ["run.py"]
r = runpy.run_path("sim/run.py", run_name="helpers")
A, GREEN, UP, DOWN, BLUE = r["A"], 2, 3, 4, 5
press = lambda k, t: "key %d %d %d" % (k, t, t + 60)
go = [press(GREEN, 2500), press(UP, 2700), press(UP, 2900), press(UP, 3100), press(GREEN, 3300)]      # the list wraps: Screen is third from the end
day = [*go, "shot 3600 li_menu", *[press(GREEN, 3800 + i * 200) for i in range(4)], press(DOWN, 4700), *[press(GREEN, 4900 + i * 200) for i in range(3)], "shot 5600 li_set",      # dim after 10, off after 15
       press(BLUE, 5700), press(BLUE, 5900), "light 15000 2", "light 16800 1", "light 20500 1", "light 21800 0",
       press(GREEN, 23000), "light 23200 2", "shot 23300 li_woken",                                    # only wakes: still the home screen
       press(GREEN, 24000), "shot 24200 li_second", press(BLUE, 24500), "light 41000 0",
       "sig %d 170 0 42000 44000" % A, "light 43500 2", "light 50000 2", "light 62000 0", "ptt 63000 64000", "light 63500 2", "off 66000", "end 68000"]
mem = r["write"]("li.bin", r["memory"](r["ZONES"]))
shot = lambda b, n: open("build/sim/%s_li_%s.ppm" % (b, n), "rb").read()
for b in ("m0", "m4"):
    r["run"](b, mem, r["write"]("li.txt", day + ["save build/sim/li_kept.bin"]), b + "_")
    assert shot(b, "woken")[-160 * 110 * 3:] != shot(b, "second")[-160 * 110 * 3:]
    r["run"](b, "build/sim/li_kept.bin", r["write"]("li2.txt", ["light 9000 2", "light 13500 1", "light 18500 0", "end 19000"]), b + "_")      # kept after switching off
print("screen: dims, goes dark, woken by a key, a call and the talk key, and the times are kept")

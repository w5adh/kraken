#!/usr/bin/env python3
"""The band scope on both boards: it stays still when there is only noise, and names a signal from any zone, also one between two steps."""
import runpy, sys

sys.argv = ["run.py"]
r = runpy.run_path("sim/run.py", run_name="helpers")
MENU, UP, DOWN, BACK = r["MENU"], r["UP"], r["DOWN"], r["BACK"]
press = lambda k, t: "key %d %d %d" % (k, t, t + 60)
day = [press(MENU, 3000), press(DOWN, 3200), press(DOWN, 3400), press(DOWN, 3600), press(MENU, 3800),      # around 146.715
       *["shot %d sc_idle%d" % (7000 + i * 700, i) for i in range(8)],
       "sig 14652000 170 0 14000 20000", *["shot %d sc_zone%d" % (18000 + i * 400, i) for i in range(4)],     # 2M CALLING, saved in the other zone
       "shot 26000 sc_gone", "sig 14729000 170 0 27000 33000", "shot 32000 sc_freq", "end 34000"]              # and one that isn't saved
mem, script = r["write"]("sc.bin", r["memory"](r["ZONES"])), r["write"]("sc.txt", day)
def top(b, n):                                                             # the name and the line under it, not the moving picture
    return open("build/sim/%s_sc_%s.ppm" % (b, n), "rb").read()[-160 * 128 * 3:][:160 * 40 * 3]
for b in ("m0", "m4"):
    r["run"](b, mem, script, b + "_")
    idle = {top(b, "idle%d" % i) for i in range(8)} | {top(b, "gone")}
    assert len(idle) == 1, (b, "the card changed with only noise")
    zone = {top(b, "zone%d" % i) for i in range(4)}
    assert len(zone) == 1 and len(idle | zone | {top(b, "freq")}) == 3, b
print("band scope: still with only noise, a signal from another zone named, an unsaved one shown by frequency")

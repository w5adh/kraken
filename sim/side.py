#!/usr/bin/env python3
"""Presses the two side keys on both boards: SK2 switches dual and single watch, blue changes sides, SK1 starts and stops a scan. Then looks
at every picture the tests made: nothing but background may be drawn in the twelve columns that the radio's frame hides."""
import glob, os, runpy, sys

sys.argv = ["run.py"]
r = runpy.run_path("sim/run.py", run_name="helpers")
A, B, SK1, SK2, BLUE = r["A"], r["B"], 1, 0, 5
press = lambda k, t: "key %d %d %d" % (k, t, t + 60)
day = [press(SK2, 3000), "sig %d 175 885 4000 7000" % B, "hear 6000 0", "shot 6100 sk_single",        # B isn't listened to now
       "sig %d 170 0 9000 11000" % A, "hear 10500 %d" % A,
       press(BLUE, 13400), "shot 13700 sk_same", press(SK2, 14000), press(BLUE, 14200), press(SK2, 14400), "sig %d 175 885 15000 18000" % B, "hear 17000 %d" % B, "shot 20000 sk_other", # blue: nothing in single watch, the other side in dual
       press(SK2, 22000), press(BLUE, 22300), "sig %d 175 885 23000 26000" % B, "hear 25500 %d" % B, "shot 29500 sk_dual",  # both again
       press(SK1, 30000), "shot 30700 sk_scan", press(SK1, 31000), "shot 31700 sk_still", "shot 33000 sk_still2", "end 33500"]
mem, script = r["write"]("sk.bin", r["memory"](r["ZONES"])), r["write"]("sk.txt", day)
shot = lambda b, n: open("build/sim/%s_sk_%s.ppm" % (b, n), "rb").read()[-160 * 110 * 3:]      # below the clock and battery
top = lambda b, n: open("build/sim/%s_sk_%s.ppm" % (b, n), "rb").read()[:160 * 18 * 3]
for b in ("m0", "m4"):
    r["run"](b, mem, script, b + "_")
    assert len({shot(b, n) for n in ("single", "other", "dual")}) == 3 and top(b, "scan") != top(b, "dual"), b
    assert shot(b, "same") == shot(b, "single"), b
    assert shot(b, "still") == shot(b, "still2") and top(b, "still") != top(b, "scan"), b
for f in glob.glob("build/sim/*.ppm"):
    if os.path.basename(f).startswith("k5_"): continue                            # all of that radio's screen shows
    if os.path.getmtime(f) < os.path.getmtime("build/kraken.bin"): continue       # left from an older build
    d = open(f, "rb").read()[-160 * 128 * 3:]
    for y in range(128):
        row = d[y * 480 + 444:y * 480 + 480]
        assert row == row[:3] * 12 == d[y * 480:y * 480 + 3] * 12, (f, y, "drawn under the frame")
print("side keys: single watch heard one side only, dual watch both, and scan started and stopped; nothing was drawn under the frame")

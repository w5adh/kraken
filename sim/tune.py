#!/usr/bin/env python3
"""Green on the band scope, on both boards: tunes to a saved or an unsaved signal, talks only where it may, and blue goes back."""
import runpy, sys

sys.argv = ["run.py"]
r = runpy.run_path("sim/run.py", run_name="helpers")
GREEN, DOWN, BLUE = r["MENU"], r["DOWN"], r["BACK"]
press = lambda k, t: "key %d %d %d" % (k, t, t + 60)
SAVED, OTHER = 14652000, 14728500                                          # 2M CALLING; 147.285, which lies between two bars
day = [press(GREEN, 3000), press(DOWN, 3200), press(DOWN, 3400), press(DOWN, 3600), press(GREEN, 3800),
       "sig %d 170 0 5000 16000" % SAVED, "shot 9000 tn_scope", press(GREEN, 9500), "tuned 11000 %d" % SAVED, "hear 11000 %d" % SAVED, "shot 11100 tn_saved",
       "ptt 17000 17800", "send 17600 %d 0 %x" % (SAVED, (240 - 16 - 5) << 8 | 0xFF), "shot 18500 tn_still",   # it talks on that channel
       press(BLUE, 19000), "shot 19300 tn_back", "sig %d 170 0 20000 32000" % OTHER, press(GREEN, 25000), "tuned 27000 %d" % OTHER, "hear 27000 %d" % OTHER,
       "shot 27100 tn_other", "ptt 28000 28800", "send 28600 0 0 0", "shot 28700 tn_no",                          # nothing saved: no talking
       press(BLUE, 30000), press(DOWN, 33000), "shot 33300 tn_up", press(BLUE, 34000), press(BLUE, 34300),
       "sig 14671500 170 0 36000 38000", "hear 37500 14671500", "end 39000"]                                      # and home again
mem, script = r["write"]("tn.bin", r["memory"](r["ZONES"])), r["write"]("tn.txt", day)
shot = lambda b, n: open("build/sim/%s_tn_%s.ppm" % (b, n), "rb").read()[-160 * 110 * 3:]
for b in ("m0", "m4"):
    r["run"](b, mem, script, b + "_")
    assert len({shot(b, n) for n in ("scope", "saved", "other", "no", "up")}) == 5, b
print("tuning from the scope: a saved and an unsaved signal found exactly, talking only on the saved one, and blue went back")

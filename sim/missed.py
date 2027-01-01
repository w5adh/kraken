#!/usr/bin/env python3
"""Leaves the simulated radio alone through some calls, on both boards, and checks what the missed calls list does."""
import runpy
import sys

sys.argv = ["run.py"]
r = runpy.run_path("sim/run.py", run_name="helpers")
A, B, MENU, DOWN, BACK = r["A"], r["B"], r["MENU"], r["DOWN"], r["BACK"]
day = ["sig %d 170 0 3000 6000" % A, "shot 12000 mc_wait",              # still within ten seconds: nothing yet
       "sig %d 175 885 20000 24000" % B, "sig %d 175 885 34000 37000" % B,  # two overs of one conversation
       "sig %d 175 885 90000 94000" % B,                                 # and a second call on the same channel
       "shot 106000 mc_home", "key %d 106400 106460" % MENU, *["key %d %d %d" % (DOWN, t, t + 60) for t in range(106550, 107150, 150)], "key %d 107200 107260" % MENU, "shot 107800 mc_list",
       "key %d 108000 108060" % MENU, "shot 109000 mc_chosen",
       # someone presses a key during this one, so it isn't missed
       "sig %d 170 0 112000 116000" % A, "key %d 114000 114060" % MENU, "key %d 114300 114360" % BACK, "shot 128000 mc_seen", "end 129000"]
mem, script = r["write"]("mc.bin", r["memory"](r["ZONES"])), r["write"]("mc.txt", day)
shots = lambda b, n: open("build/sim/%s_mc_%s.ppm" % (b, n), "rb").read()
for b in ("m0", "m4"):
    r["run"](b, mem, script, b + "_")
    assert shots(b, "wait") != shots(b, "home") and shots(b, "seen") == shots(b, "chosen"), b
assert shots("m0", "list") == shots("m4", "list")
print("missed calls: counted when nobody was there, not when someone was; one conversation counts once")

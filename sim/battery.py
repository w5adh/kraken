#!/usr/bin/env python3
"""The battery level on both boards: right at several voltages, steady, and not fooled by the dip while transmitting."""
import runpy, sys

sys.argv = ["run.py"]
r = runpy.run_path("sim/run.py", run_name="helpers")
day = ["volts 8400 0 15000", "shot 6000 bt_full", "volts 7640 15000 42300", "shot 38000 bt_half", "ptt 42000 48000", "volts 6900 42300 48300",
       "volts 7640 48300 52000", "shot 51000 bt_after", "volts 7100 52000 90000", "shot 82000 bt_low", "end 83000"]
mem, script = r["write"]("bt.bin", r["memory"](r["ZONES"])), r["write"]("bt.txt", day)
def bar(b, n):                                                             # the top right corner
    d = open("build/sim/%s_bt_%s.ppm" % (b, n), "rb").read()[-160 * 128 * 3:]
    return b"".join(d[y * 480 + 300:y * 480 + 444] for y in range(16))
for b in ("m0", "m4"):
    r["run"](b, mem, script, b + "_")
    assert len({bar(b, n) for n in ("full", "half", "low")}) == 3 and bar(b, "half") == bar(b, "after"), b
print("battery: three levels shown, and a transmission didn't change it")

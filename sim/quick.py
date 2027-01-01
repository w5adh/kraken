#!/usr/bin/env python3
"""Uses everything in the quick menu on both boards: star, then a number. Also weak signals, now that the squelch uses the factory's levels."""
import runpy, sys

sys.argv = ["run.py"]
r = runpy.run_path("sim/run.py", run_name="helpers")
A, INPUT, B = 14671500, 14611500, 44452500          # W5YJ and its input, K5FVL
STAR, ONE, TWO, THREE, FOUR, FIVE, SIX, GREEN, DOWN, BLUE, SK1 = 9, 6, 7, 8, 10, 11, 12, 2, 4, 5, 1
press = lambda k, t: "key %d %d %d" % (k, t, t + 60)
LOW, HIGH = (90 - 16 - 5) << 8 | 0xD7, (240 - 16 - 5) << 8 | 0xFF
day = ["sig %d 92 885 2500 4000" % B, "hear 3800 %d" % B,                                            # weak, on UHF
       "torch 6900 0", press(STAR, 7000), "shot 7200 q_open", press(ONE, 7300), "torch 7500 1", press(GREEN, 7600), "torch 7800 0",   # by number, then by the green key
       press(TWO, 8000), "hear 8600 1", "shot 8700 q_mon", press(TWO, 8800), "hear 9300 0",            # noise, then quiet
       press(THREE, 9500), press(BLUE, 9700), "sig %d 170 0 10000 12000" % INPUT, "hear 11500 %d" % INPUT, "shot 11600 q_rev",
       "ptt 15000 15600", "send 15400 %d 885 %x" % (INPUT, HIGH),                                      # talking stays as it was
       press(STAR, 17000), press(THREE, 17200), press(FOUR, 17400), press(FOUR, 17600), "shot 17800 q_low", press(STAR, 17900),
       "ptt 19000 19600", "send 19400 %d 885 %x" % (INPUT, LOW), "sig %d 170 0 21000 23000" % A, "hear 22500 %d" % A,
       press(STAR, 26000), press(FIVE, 26200), press(SIX, 26400), "shot 26600 q_skip", press(SK1, 26800),   # and a scan passes it by
       "sig %d 170 0 27500 31000" % A, "hear 30500 0", "shot 30600 q_scan", press(SK1, 31500), "off 33000", "end 35000"]
mem, script = r["write"]("q.bin", r["memory"](r["ZONES"])), r["write"]("q.txt", day)
shot = lambda b, n: open("build/sim/%s_q_%s.ppm" % (b, n), "rb").read()
for b in ("m0", "m4"):
    r["run"](b, mem, script, b + "_")
    assert len({shot(b, n) for n in ("open", "mon", "rev", "low", "skip", "scan")}) == 6, b
print("quick menu: light, monitor, reverse, power, squelch and skip all worked; a weak UHF call was heard")

#!/usr/bin/env python3
"""Storm Watch on both boards: a tornado warning for this county and one for another, a code that can't be read, a weekly test, and the radio's normal work in between."""
import runpy, sys

sys.argv = ["run.py"]
r = runpy.run_path("sim/run.py", run_name="helpers")
A, B, WX, GREEN, DOWN, BLUE, ZERO = r["A"], r["B"], 16240000, 2, 4, 5, 13
press = lambda k, t: "key %d %d %d" % (k, t, t + 60)
T = 18 * 3600
on = [press(GREEN, 3000), press(DOWN, 3200), press(DOWN, 3400), press(DOWN, 3600), press(GREEN, 3800), press(GREEN, 4000), "shot 9500 st_on", press(BLUE, 9800), press(BLUE, 10000), "shot 10400 st_home"]
text = lambda code, *places: "ZCZC-WXR-%s-%s+0045-0011803-KOUN/NWS-" % (code, "-".join(places))
runs = {
    # heard, siren, announcer, closed; then a call and a transmission work as before
    "mine": ["same %d 14000 0 %s" % (WX, text("TOR", "040087", "040027")), "hear 13900 0", "hear 22500 2", "shot 22700 st_siren", press(DOWN, 23000), "hear 24000 %d" % WX, "shot 24100 st_voice",
             press(BLUE, 25000), "hear 26000 0", "shot 26100 st_after", "sig %d 170 0 30000 33000" % A, "hear 32000 %d" % A, "ptt 38000 39000", "send 38800 14611500 885 %x" % ((240 - 16 - 5) << 8 | 0xFF), "off 42000", "end 44000"],
    "other": ["same %d 14000 0 %s" % (WX, text("SVR", "006037")), *["hear %d 0" % t for t in range(15000, 40000, 1700)], "shot 36000 st_quiet", "end 41000"],
    "test": ["same %d 14300 0 %s" % (WX, text("RWT", "040087", "040051")), *["hear %d 0" % t for t in range(15000, 37500, 1700)], press(GREEN, 36000), press(DOWN, 36200), press(DOWN, 36400), press(DOWN, 36600), press(GREEN, 36800), "shot 37500 st_test",
             press(ZERO, 38000), "hear 39000 %d" % WX, "shot 39100 st_listen", "end 41000"],
    "trial": ["key 6 11000 11060", press(BLUE, 11200), *[press(k, t) for k, t in ((GREEN, 11500), (DOWN, 11700), (DOWN, 11900), (DOWN, 12100), (GREEN, 12300))], press(6, 13000), "hear 15000 2", "shot 15200 st_trial", press(DOWN, 16000), "hear 17000 %d" % WX,
              press(BLUE, 18000), "shot 18500 st_trial_done", "hear 19000 0", "same %d 24000 0 %s" % (WX, text("FFW", "040087")), "hear 36000 2", "shot 36200 st_then", "end 37000"],   # the trial, then a real one
    "tone": ["same %d 14000 0 %s" % (WX, "X" * 60), "hear 27000 2", "shot 27100 st_tone", "end 30000"],             # nothing readable: the tone alone raises it
    # upside-down data: the first message teaches it, and may only be heard by its tone; the second is read
    "flip": ["same %d 14000 1 %s" % (WX, text("RWT", "040087")), press(BLUE, 33000), press(BLUE, 33300), press(BLUE, 33600), "same %d 50000 1 %s" % (WX, text("FFW", "040087")), "hear 59000 2", press(DOWN, 59500), "shot 60500 st_flip", "end 61000"],
    "busy": ["sig %d 170 0 13000 17000" % A, "hear 16000 %d" % A, "same %d 15000 0 %s" % (WX, text("TOR", "040087")), "hear 28500 2", "end 30000"],   # during a call
}
mem = r["write"]("st.bin", r["memory"](r["ZONES"]))
for b in ("m0", "m4"):
    for name, day in runs.items():
        r["run"](b, mem, r["write"]("st.txt", ["atlas build/sim/atlas.bin", "gps 0 %d 10127 9 0" % T, *on, *day]), b + "_" + name + "_")
    # a warning may begin at any moment: how often is the code read?
    import subprocess
    hit = 0
    want = open("build/sim/%s_mine_st_voice.ppm" % b, "rb").read()[-160 * 110 * 3:][:160 * 40 * 3]
    for k in range(12):
        s = r["write"]("st2.txt", ["atlas build/sim/atlas.bin", "gps 0 %d 10127 9 0" % T, *on, "same %d %d %d %s" % (WX, 20000 + k * 117, 0, text("TOR", "040087")), "hear %d 2" % (29500 + k * 117), "key 3 %d %d" % (30000 + k * 117, 30060 + k * 117), "shot %d st_any" % (31000 + k * 117), "end 33000"])
        subprocess.run(["build/radio", "build/kraken.bin", b, mem, s, "build/sim/%s_any%d_" % (b, k)], check=True, stdout=subprocess.DEVNULL)
        hit += open("build/sim/%s_any%d_st_any.ppm" % (b, k), "rb").read()[-160 * 110 * 3:][:160 * 40 * 3] == want
    print(b, "a warning starting at twelve different moments: its code was read %d times" % hit)
    assert hit == 12
print("Storm Watch: warning for this county, silence for another, the tone alone, and a test all right")

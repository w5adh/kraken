#!/usr/bin/env python3
"""Runs build/k5plus.bin, the file that goes in the radio, on a simulated Baofeng UV-K5 Plus; with UV22=1, build/uv22.bin on a UV-22."""
import os
import subprocess
import sys

from run import A, B, BACK, DOWN, MENU, UP, ZONES, day, memory, write

SIDE, VM, BAND, STAR, SCAN, WATCH = 18, 19, 20, 9, 1, 0
U22 = bool(os.environ.get("UV22"))
IMAGE, OUT = ("build/uv22", "u22_") if U22 else ("build/k5plus", "k5_")
if U22: SIDE = BACK                                        # no A/B key: red does that on the home screen
ART = "put 1F0000 " + IMAGE + "-art.bin"
MAP = "atlas build/sim/k5atlas.bin"


def go(name, script, mem="memory.bin", ok=True):
    if len(sys.argv) > 1 and name not in sys.argv[1:]:
        return
    print(name)
    r = subprocess.run(["build/radio", IMAGE + ".bin", "k5", "build/sim/" + mem, write("k5_%s.txt" % name, script), "build/sim/" + OUT])
    if (r.returncode == 0) != ok:
        sys.exit("the simulated run '%s' failed" % name)


def press(t, *codes, gap=250):
    """key lines, one after another from t on; and when they are done"""
    out = []
    for c in codes:
        out.append("key %d %d %d" % (c, t, t + 70))
        t += gap
    return out, t


WX = 16240000
T = 18 * 3600
HIGH = (240 - 16 - 5) << 8 | 0x7F


def menu(t, row):
    """opens a row of the menu"""
    return press(t, MENU, *[DOWN] * row, MENU, gap=150)


def clock(day, sec):
    return b"T" + day.to_bytes(2, "little") + sec.to_bytes(3, "little") + b"\1"


def same(code, *places):
    return "ZCZC-WXR-%s-%s+0045-0011803-KOUN/NWS-" % (code, "-".join(places))


def main():
    write("memory.bin", memory(ZONES))
    if len(sys.argv) < 2: subprocess.run(["node", "sim/k5_make.js", "build/sim/k5atlas.bin"], check=True)
    go("new", ["shot 2500 note", "off 2700", "end 4000"])
    go("day", [ART] + day)
    # every page of the menu, with the first place chosen and the time set by hand: 01 02 27, 9:41
    d = [ART, MAP]
    k, t = menu(2500, 11); d += k + ["shot %d places" % (t + 300)]
    k, t = press(t + 500, MENU, BACK); d += k
    k, t = menu(t + 200, 12); d += k + ["shot %d clock" % (t + 300)]
    k, t = press(t + 500, MENU); d += k + ["shot %d set0" % (t + 200)]
    k, t = press(t + 400, 13, 6, 13, 7, 7); d += k + ["shot %d set1" % (t + 200)]
    k, t = press(t + 400, 16, 13, 14 + 2, 10, 6); d += k + ["shot %d set2" % (t + 200)]
    k, t = press(t + 400, BACK, BACK, BACK, BACK, BACK, 14, 13, 16, 10, 6); d += k + ["shot %d set3" % (t + 200)]
    k, t = press(t + 400, MENU); d += k + ["shot %d home2" % (t + 300)]
    for row, name in ((0, "channels"), (2, "near"), (3, "storm"), (4, "sats"), (7, "missed"), (8, "fm"), (9, "group"), (10, "edit"), (13, "screen"), (14, "colors"), (15, "about")):
        k, t = menu(t + 600, row); d += k + ["shot %d %s" % (t + 1500, name)]
        k, t = press(t + 1800, BACK, BACK); d += k
    k, t = press(t + 300, STAR); d += k + ["shot %d quick" % (t + 200)]
    k, t = press(t + 400, STAR, SIDE); d += k + ["shot %d side" % (t + 200)]
    if not U22: k, t = ([*press(t + 400, VM)[0], "shot %d vfo" % (t + 700), *press(t + 800, VM)[0], "key %d %d %d" % (VM, t + 1100, t + 1900)], t + 2000); d += k + ["shot %d vm" % (t + 200)]
    k, t = press(t + 400, BACK, BACK, BAND) if not U22 else menu(t + 600, 6); d += k + ["shot %d band" % (t + 3000)]
    k, t = press(t + 3300, BACK); d += k
    k, t = press(t + 300, BACK, BACK, SCAN); d += k + ["shot %d scan" % (t + 400)]
    k, t = press(t + 600, SCAN, WATCH); d += k + ["shot %d single" % (t + 400), "off %d" % (t + 800), "end %d" % (t + 3000)]
    go("pages", d)
    # satellites: the time by hand just before a pass over the first place, then the globe, the sky, tuning and talking
    passes = [l.split() for l in subprocess.run(["build/orbit", str(9862 * 86400 + 6500), str(9862 * 86400 + 6500)], capture_output=True, text=True, check=True).stdout.splitlines()]
    p = [x for x in passes if x[0] == "PO-101"][0]
    start = int(p[1]) % 86400 // 60 * 60 - 60                 # a whole minute, one or two before it rises
    h, m = (start // 3600 - 6) % 24, start // 60 % 60         # Central time
    day1, mon = (1, 1) if start >= 6 * 3600 else (31, 12)
    typed = "%02d%02d%02d%02d%02d" % (mon, day1, 27 if mon == 1 else 26, h, m)
    code = dict(zip("1234567890", (6, 7, 8, 10, 11, 12, 14, 15, 16, 13)))
    d = [ART, MAP]
    k, t = menu(2500, 4); d += k + ["shot %d sat_need" % (t + 300)]
    k, t = press(t + 500, BACK, *[DOWN] * 8, MENU, gap=150); d += k + ["shot %d clock0" % (t + 200)]
    k, t = press(t + 300, MENU); d += k + ["shot %d set0" % (t + 200)]
    k, t = press(t + 300, *[code[c] for c in typed[:5]]); d += k + ["shot %d set1" % (t + 100)]
    k, t = press(t + 300, *[code[c] for c in typed[5:]]); d += k + ["shot %d set2" % (t + 100)]
    k, t = press(t + 300, MENU); d += k + ["shot %d set3" % (t + 300)]
    k, t = menu(t + 500, 4); d += k + ["shot %d sat_list" % (t + 4000)]
    k, t = press(t + 4300, MENU); d += k + ["shot %d sat_wait" % (t + 6000)]
    k, t = press(t + 6300, DOWN); d += k + ["shot %d sat_sky" % (t + 2000)]
    k, t = press(t + 2300, UP); d += k + ["shot 120000 sat_up", *press(140000, DOWN)[0], *press(145000, DOWN)[0], "shot 149000 sat_up2", *press(151000, MENU)[0], "shot 154000 sat_tuned", "ptt 156000 157500", "shot 157000 sat_tx", "off 160000", "end 162000"]
    go("sats", d)
    # both bands on the air, at the factory's power for each, and nothing once the key is let go
    lo, hi = (240 - 16 - 5) << 8 | 0xFF, (240 - 4) << 8 | 0xFF
    go("talk", [ART, "ptt 3000 4000", "send 3800 14611500 885 %x" % lo, "send 4300 0 0 0", *press(4500, SIDE)[0], "ptt 5500 6500", "send 6300 44952500 885 %x" % hi, "send 6800 0 0 0", "off 7000", "end 9000"])
    if U22:                                               # the channel knob: three clicks on, one back; then down a list and up it
        go("knob", [ART, "turn 2500 3", "shot 2900 knob1", "turn 3000 -1", "shot 3400 knob2", *press(3500, MENU)[0], "turn 4000 4", "shot 4400 knob3", "turn 4500 -2", "shot 4900 knob4", "end 5000"])
    # Near me: tune one and talk through it
    k, t = menu(2500, 2)
    d = [ART, MAP] + k
    k, t = press(t + 1000, DOWN, MENU); d += k + ["shot %d near_tuned" % (t + 500), "ptt %d %d" % (t + 800, t + 1800), "shot %d near_tx" % (t + 1500), "end %d" % (t + 2500)]
    go("near", d)
    # Storm Watch: a real warning, and the trial
    k, t = menu(2500, 3)
    on = [ART, MAP] + k + press(t, MENU)[0] + ["shot 9500 st_on"]
    for name, code_, w in (("tor", "TOR", "hear 22500 2"), ("ffw", "FFW", "hear 22500 2"), ("sva", "SVA", "hear 31000 %d" % WX), ("svr", "SVR", "hear 22500 2"), ("huw", "HUW", "hear 22500 2")):
        go("storm_" + name, on + ["same %d 14000 0 %s" % (WX, same(code_, "040051")), w, "shot 22700 st_%s1" % name, "shot 23100 st_%s2" % name, *press(31200, DOWN)[0], "hear 33000 %d" % WX, "shot 33100 st_%s3" % name, *press(33500, BACK)[0], "sig %d 170 0 38000 41000" % A, "hear 40000 %d" % A, "end 42000"])
    go("trial", on + ["sig %d 180 0 2000 17800" % WX] + press(11000, 6)[0] + ["hear 13000 2", "shot 13100 st_try", "shot 13500 st_try2", *press(14000, DOWN)[0], "hear 15500 %d" % WX, "shot 15600 st_try3", *press(16000, BACK)[0], "shot 17000 st_tried", "hear 17500 0", "end 18000"])
    # fresh from the installer: no lettering yet, and the website sends it
    art = open(IMAGE + "-art.bin", "rb").read()
    write("k5_other.bin", art[:4] + bytes([art[4] ^ 1]) + art[5:])        # another version's lettering: it must ask for its own, not draw with that
    go("stale", ["put 1F0000 build/sim/k5_other.bin", "shot 2500 stale", "end 3000"])
    if len(sys.argv) < 2: assert open("build/sim/%sstale.ppm" % OUT, "rb").read() == open("build/sim/%snote.ppm" % OUT, "rb").read(), "it used lettering that isn't its own"
    art += b"\xff" * (-len(art) % 64)
    blk = lambda o, d: b"X" + (0x1F0000 + o).to_bytes(3, "big") + d
    write("k5_art.bin", b"PROGRAMCOLORPROU" + blk(0, bytes(64)) + b"".join(blk(o, art[o:o + 64]) for o in range(64, len(art), 64)) + blk(0, art[:64]))
    go("art", ["pc build/sim/k5_art.bin build/sim/k5_out.bin -16", "saveall build/sim/k5_art_all.bin", "end 60000"])
    if len(sys.argv) < 2 or "art" in sys.argv:
        got = open("build/sim/k5_art_all.bin", "rb").read()
        assert got[0x1F0000:0x1F0000 + len(art)] == art and got[:0x10000] == open("build/sim/memory.bin", "rb").read(), "the lettering didn't arrive, or something else changed"
    # the cable: who it is, the time, a place the map may go and one it may not
    atlas = open("build/sim/k5atlas.bin", "rb").read()
    write("k5_in.bin", b"PROGRAMCOLORPROU" + b"M" + clock(9862, T) + b"X" + (0x14C000).to_bytes(3, "big") + atlas[:64] + b"X" + (0x1F0000).to_bytes(3, "big") + b"A" * 64
          + b"X" + (0x1EF000).to_bytes(3, "big") + b"B" * 64 + b"X" + (0xF000).to_bytes(3, "big") + b"B" * 64 + b"Y" + (0x1F0000).to_bytes(3, "big"))
    go("cable", ["pc build/sim/k5_in.bin build/sim/k5_out.bin -16", "saveall build/sim/k5_all.bin", "end 20000"])
    if len(sys.argv) > 1 and "cable" not in sys.argv[1:]:
        return
    out, full = open("build/sim/k5_out.bin", "rb").read(), open("build/sim/k5_all.bin", "rb").read()
    print(out[:40], len(out))
    assert (b"UV22KRK" if U22 else b"UVK5PLS") in out and full[0x14C000:0x14C040] == atlas[:64] and full[0x1F0000:0x1F0040] == b"A" * 64
    assert b"B" * 64 not in full and out.endswith(b"Y" + (0x1F0000).to_bytes(3, "big") + b"A" * 64), "something else changed"


if __name__ == "__main__":
    main()

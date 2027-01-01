#!/usr/bin/env python3
"""Near me on both boards: loads the map and the list over the cable, finds the closest repeaters by GPS, tunes one and talks through it."""
import runpy, sys

sys.argv = ["run.py"]
r = runpy.run_path("sim/run.py", run_name="helpers")
atlas = open("build/sim/atlas.bin", "rb").read()
atlas += b"\xff" * (-len(atlas) % 64)
press = lambda k, t: "key %d %d %d" % (k, t, t + 60)
part = range(0x40, 0x3040, 64)
send = b"PROGRAMCOLORPROU" + b"".join(b"X" + (0x14C000 + o).to_bytes(3, "big") + atlas[o:o + 64] for o in part) + b"X" + (0x14C000).to_bytes(3, "big") + atlas[:64]
bad = b"".join(b"X" + a.to_bytes(3, "big") + b"\0" * 64 for a in (0xF000, 0x8000, 0x14BFC0, 0x1FF000, 0xFFFFC0))
mem = r["write"]("ne.bin", r["memory"](r["ZONES"]))
for b in ("m0", "m4"):
    r["write"]("ne_in.bin", send + bad + b"Y" + (0x14C040).to_bytes(3, "big"))
    r["run"](b, mem, r["write"]("ne1.txt", ["pc build/sim/ne_in.bin build/sim/ne_out.bin -16", "saveall build/sim/ne_all.bin", "end 60000"]), b + "_ne_")
    full = open("build/sim/ne_all.bin", "rb").read()
    assert full[0x14C000:0x14F040] == atlas[:0x3040], "the map didn't arrive"
    assert full[:0x10000] == open(mem, "rb").read() and set(full[0x10000:0x14C000]) == {255} and set(full[0x1FF000:]) == {255}, "something else changed"
    assert open("build/sim/ne_out.bin", "rb").read().endswith(b"Y\x14\xc0\x40" + atlas[64:128])
    r["run"](b, mem, r["write"]("ne2.txt", ["atlas build/sim/atlas.bin", "gps 0 64800 10127 9 0", press(2, 9000), press(4, 9200), press(4, 9400), press(2, 9600), "shot 10400 ne_list", press(4, 10600), "shot 11000 ne_second", press(2, 11300),
        "sig 14688000 170 0 12000 14000", "hear 13500 14688000", "shot 13600 ne_tuned", "ptt 15000 16000", "send 15800 14628000 1413 %x" % ((240 - 16 - 5) << 8 | 0xFF), press(5, 17000), "shot 17500 ne_back", "off 18000", "end 20000"]), b + "_")
print("Near me: loaded over the cable, sorted by distance, tuned with its tone and offset")

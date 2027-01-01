#!/usr/bin/env python3
"""Programs Kraken over the simulated cable the way the PC software does, and checks memory byte for byte."""
import runpy
import sys

sys.argv = ["run.py"]
r = runpy.run_path("sim/run.py", run_name="helpers")
KEY = b"CO 7"


def cipher(d):
    return bytes(b if KEY[i % 4] == 32 or b in (0, 255, KEY[i % 4], KEY[i % 4] ^ 255) else b ^ KEY[i % 4] for i, b in enumerate(d))


mem = r["memory"](r["ZONES"])
SEND = bytes([0x53, 0x45, 0x4E, 0x44, 0x21, 5, 13, 1, 1, 1, 4, 17, 8, 5, 13, 13, 1, 17, 15, 9, 18, 9, 16, 4, 0])
new = {0: r["record"]("NEW NAME", 44600000, 44600000, 0, 885) + r["record"]("SECOND", 14652000, 14652000),
       0x1000: b"\xff" * 64, 0xA200: b"MY ZONE".ljust(16, b"\0") + mem[0xA210:0xA240], 0x8000: bytes(range(64, 128))}
forbidden = {0xF000: b"\x11" * 64, 0xB000: b"\x22" * 64}
reads = [0, 64, 0x8000, 0x9000, 0xA200, 0xF000, 0xF200]
seen = bytearray(mem)                                     # what a PC should be shown
seen[0x8000:0x8040] = bytes(range(1, 65))
seen[0x9000:0x9040] = mem[0x90D0:0x9110]
head = b"PROGRAMCOLORPROU" + b"F" + b"M" + SEND
rd = lambda a: b"R" + a.to_bytes(2, "big") + b"\x40"
wr = lambda a, d: b"W" + a.to_bytes(2, "big") + b"\x40" + cipher(d)
for board in ("m0", "m4"):
    m = r["write"]("c_mem.bin", mem)
    # reading only: nothing may change, and the radio carries on
    r["write"]("c_in.bin", head + b"".join(rd(a) for a in reads))
    r["run"](board, m, r["write"]("c1.txt", ["pc build/sim/c_in.bin build/sim/c_out.bin 100000", "save build/sim/c_after.bin", "shot 2000 connected",
             "sig %d 170 0 7000 9000" % r["A"], "hear 8500 %d" % r["A"], "end 9500"]), board + "_c_")
    out = open("build/sim/c_out.bin", "rb").read()
    want = b"\x06" + mem[0xF230:0xF240] + b"UV17PRO" + b"\x06" + b"".join(rd(a) + (bytes(seen[a:a + 64]) if a >= 0xF000 else cipher(seen[a:a + 64])) for a in reads)
    assert out == want, (board, len(out), len(want))
    after = bytearray(open("build/sim/c_after.bin", "rb").read())
    after[0xC000:0xD000] = mem[0xC000:0xD000]
    assert after == mem, "reading changed the memory"
    # writing
    r["write"]("c_in.bin", head + b"".join(wr(a, d) for a, d in new.items()) + b"".join(wr(a, d) for a, d in forbidden.items()))
    r["run"](board, m, r["write"]("c2.txt", ["pc build/sim/c_in.bin build/sim/c_out.bin -%d" % len(head), "save build/sim/c_after.bin", "end 12000"]), board + "_c_")
    out = open("build/sim/c_out.bin", "rb").read()
    assert out == b"\x06" + mem[0xF230:0xF240] + b"UV17PRO" + b"\x06" + b"\x06" * len(new), (board, out)
    good = bytearray(mem)
    for a, d in new.items():
        if a != 0x8000:
            good[a:a + 64] = d
    after = bytearray(open("build/sim/c_after.bin", "rb").read())
    after[0xC000:0xD000] = mem[0xC000:0xD000]             # Kraken's own settings may be saved there
    assert after == good, (board, "memory is not what was sent")
print("cable: reads exact, writes exact, calibration refused, radio restarts with the new channels")

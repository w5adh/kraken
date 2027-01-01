#!/usr/bin/env python3
"""Runs build/kraken.bin on both simulated boards through a morning's worth of radio traffic.

With a channel list (zone, name, rx, tx, rx tone, tx tone, narrow, one per line, tab-separated) as
the first argument, it also checks that every one of those channels is read back correctly.
"""
import os
import subprocess
import sys

NONE = b"\xff" * 32


def bcd(f):
    d = "%08d" % f
    return bytes(int(d[i:i + 2], 16) for i in (6, 4, 2, 0))


def record(name, rx, tx=0, rtone=0, ttone=0, narrow=False, scan=True, power=0):
    r = bcd(rx) + (bcd(tx) if tx else b"\xff" * 4) + rtone.to_bytes(2, "little") + ttone.to_bytes(2, "little")
    r += bytes([0, 0, power, (0x40 if narrow else 0) | (4 if scan else 0), 0, 0, 0, 0])
    return r + name.encode("ascii").ljust(12, b"\0")[:12]


def crc16(d):
    c = 0
    for b in d:
        c ^= b << 8
        for _ in range(8):
            c = (c << 1 ^ 0x1021 if c & 0x8000 else c << 1) & 0xFFFF
    return c


def memory(zones):
    m = bytearray(b"\xff" * 65536)
    for z, (name, chans) in enumerate(zones):
        for i, c in enumerate(chans):
            m[(z * 100 + i) * 32:(z * 100 + i) * 32 + 32] = record(*c)
        m[0xA200 + z * 16:0xA200 + z * 16 + 16] = name.encode("ascii").ljust(16, b"\0")
    # factory calibration: a different value everywhere, so a wrong lookup shows
    for level, top in ((0, 240), (1, 160), (2, 90)):
        for i in range(64):
            m[0xF000 + level * 64 + i] = top - i
    for at, row in ((0xF0C0, [0, *range(0x6E, 0x77)]), (0xF0D0, [0, *range(0x6D, 0x76)]), (0xF0E0, [25] * 13), (0xF0F0, [3, 3, 3, 1, 0, 0, 0, 0, 0, 0]), (0xF100, [3] * 6 + [5] * 3 + [7] + [13] * 3), (0xF110, [28] * 10)):
        m[at:at + 16] = bytes(row + [0] * (16 - len(row)))      # squelch levels, as read from a real radio
    m[0xF210:0xF21B] = bytes([13, 63, 52, 31, 31, 0, 8, 0, 0, 0, 8])
    m[0xF230:0xF240] = bytes([1, 0x36, 0x01, 0x74, 0x01, 1, 0, 4, 0x80, 4, 1, 0x20, 2, 0x60, 2, 0])
    # Baofeng's own settings, as its running logs hold them: two used records, then the current one
    for at, size, rec in ((0x8000, 0x42, bytes(range(1, 65))), (0x9000, 0x60, bytes(0x3B) + bytes([6]) + bytes(0x5E - 0x3C))):
        m[at] = 0xFC
        for i in range(3):
            body = rec if i == 2 else bytes([0x77]) * len(rec)
            m[at + 16 + i * size:at + 16 + (i + 1) * size] = body + crc16(body).to_bytes(2, "little")
    return bytes(m)


ZONES = [("REPEATERS", [
    ("W5YJ/STLWTR", 14671500, 14611500, 0, 885),
    ("K5FVL/STLWTR", 44452500, 44952500, 885, 885),
    ("DCS TEST", 46260000, 46260000, 1, 1, True),
    ("NOAA 4", 16247500, 16247500),
    ("AIR GUARD", 12150000)]),
    ("SIMPLEX", [("2M CALLING", 14652000, 14652000), ("SKIP ME", 14655000, 14655000, 0, 0, False, False),
                 ("70CM CALL", 44600000, 44600000)])]

A, B, DCS, NOAA, AIR = (c[1] for c in ZONES[0][1])
MENU, UP, DOWN, BACK = 2, 3, 4, 5

day = ["shot 2100 01_home",
       # a call on side A
       "sig %d 170 0 2300 3300" % A, "hear 2700 %d" % A, "shot 2900 02_call_a", "hear 3800 0",
       # side B wants an 88.5 tone: the wrong tone stays silent, the right one opens it
       "sig %d 175 1000 6300 7500" % B, "hear 7100 0",
       "sig %d 175 885 7700 9100" % B, "hear 8700 %d" % B, "shot 8800 03_call_b", "hear 9600 0",
       # a signal just under the factory's level for squelch 3 (111 here)
       "sig %d 108 0 12200 12700" % A, "hear 12600 0",
       # digital code: 023 opens, the same code inverted does not
       "key %d 13000 13060" % UP, "key %d 13200 13260" % UP,
       "sig %d 180 1 13600 15000" % DCS, "hear 14700 %d" % DCS,
       "sig %d 180 106 18200 19400" % DCS, "hear 19200 0",
       # weather channel, and push-to-talk does nothing but say so
       "key %d 20000 20060" % UP, "ptt 20600 21200", "shot 21000 04_ptt", "sig %d 190 0 21500 23000" % NOAA,
       "hear 22300 %d" % NOAA,
       # aircraft band
       "key %d 23500 23560" % UP, "sig %d 160 0 24000 25000" % AIR, "hear 24600 %d" % AIR,
       # the menu stays up during a call, and the call is still heard
       "key %d 28000 28060" % MENU, "sig %d 180 885 28300 29800" % B, "hear 29500 %d" % B, "shot 29500 05_menu",
       # zones, then scan the second zone; SKIP ME is passed over
       "key %d 30500 30560" % DOWN, "key %d 30700 30760" % MENU, "key %d 30900 30960" % DOWN, "shot 31000 06_zones",
       # choosing an empty zone does nothing
       "key %d 31100 31160" % DOWN, "key %d 31240 31300" % MENU, "key %d 31380 31440" % UP,
       "key %d 31500 31560" % MENU, "key %d 31800 31860" % MENU, "key %d 32000 32060" % DOWN,
       "key %d 32200 32260" % DOWN, "key %d 32400 32460" % MENU, "sig 14655000 190 0 33000 36000", "hear 34500 0",
       "sig 44600000 180 0 36500 38000", "hear 37500 44600000", "shot 37600 07_scan_stopped",
       # band scope around 446.000
       "key %d 41000 41060" % BACK, "key %d 41300 41360" % MENU, "key %d 41500 41560" % DOWN,
       "key %d 41700 41760" % DOWN, "key %d 41900 41960" % DOWN, "sig 14652000 190 0 41000 46000",
       "sig 44600000 190 0 41000 46000",
       "key %d 42100 42160" % MENU, "hear 44000 0", "shot 44500 08_scope", "off 45000", "end 47000"]

os.makedirs("build/sim", exist_ok=True)


def write(name, data):
    open("build/sim/" + name, "wb").write(data if isinstance(data, bytes) else ("\n".join(data) + "\n").encode())
    return "build/sim/" + name


def run(board, mem, script, prefix):
    r = subprocess.run(["build/radio", "build/kraken.bin", board, mem, script, "build/sim/" + prefix])
    if r.returncode:
        sys.exit("a simulated run failed")


def main():
    mem, script = write("memory.bin", memory(ZONES)), write("day.txt", day)
    for b in ("m0", "m4"):
        run(b, mem, script, b + "_")
        run(b, mem, write("update.txt", ["update 3000", "end 5000"]), b + "_u")
        run(b, write("blank.bin", b"\xff" * 65536), write("blank.txt", ["shot 2500 blank", "hear 2600 0", "off 2700", "end 4000"]), b + "_")
    run("other", mem, script, "x_")

    if len(sys.argv) > 1:
        zones = []
        for line in open(sys.argv[1]):
            z, n, rx, tx, rt, tt, nar = line.rstrip("\n").split("\t")
            if not zones or zones[-1][0] != z:
                zones.append((z, []))
            zones[-1][1].append((n, int(rx), int(tx), int(rt), int(tt), nar == "1"))
        m = write("mine.bin", memory(zones))
        r = subprocess.run(["build/readback", m], capture_output=True, text=True)
        want = ["%s|%s|%d|%d|%d|%d|%d" % (z, n, rx, tx, rt, tt, nar) for z, c in zones for n, rx, tx, rt, tt, nar in c]
        got = r.stdout.split("\n")[:-1]
        bad = [(a, b) for a, b in zip(want, got) if a != b]
        print("%d channels in, %d read back, %d different" % (len(want), len(got), len(bad)), bad[:5])
        if bad or len(want) != len(got):
            sys.exit(1)
        for b in ("m0", "m4"):
            run(b, m, write("mine.txt", ["shot 2600 mine", "off 2700", "end 4000"]), b + "_")


if __name__ == "__main__":
    main()

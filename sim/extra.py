#!/usr/bin/env python3
"""Typing a frequency, changing and saving channels, the broadcast radio and the group, on both radios: python3 sim/extra.py [name ...]"""
import subprocess
import sys

from run import A, B, ZONES, memory, record, write

GREEN, UP, DOWN, BLUE, SK1 = 2, 3, 4, 5, 1
D = dict(zip("1234567890", (6, 7, 8, 10, 11, 12, 14, 15, 16, 13)))
LO = (240 - 16 - 5) << 8 | 0xFF                            # the factory's high power on 146 MHz
T = 18 * 3600
ONLY = sys.argv[1:]
write("ex_mem.bin", memory(ZONES))
CODES = bytearray(memory([("CODES", [("N UHF", 46260000, 46260000, 0, 1), ("I UHF", 46260000, 46260000, 0, 106), ("N VHF", 14671500, 14611500, 0, 25), ("I VHF", 14671500, 14611500, 0, 201)])]))
CODES[0xF212] = 0
write("ex_codes.bin", bytes(CODES))


SEEK = {"u22": 18000, "k5": 0, "m0": 0, "m4": 0}            # the UV-22 looks for stations itself, a tenth at a time


class Day:
    """A script that keeps its own time."""
    def __init__(self, radio, t=3500):
        self.radio, self.t = radio, t
        self.s = ["put 1F0000 build/%s-art.bin" % {"k5": "k5plus", "u22": "uv22"}[radio], "atlas build/sim/k5atlas.bin"] if radio in ("k5", "u22") else ["atlas build/sim/atlas.bin", "gps 0 %d 10127 9 0" % T]

    def key(self, *codes, gap=170):
        for c in codes:
            self.s.append("key %d %d %d" % (c, self.t, self.t + 60))
            self.t += gap
        return self

    def type(self, text, gap=170):
        return self.key(*[D[c] for c in text if c != "."], gap=gap)

    def hold(self, c):
        self.s.append("key %d %d %d" % (D[c], self.t, self.t + 700))
        self.t += 800
        return self

    def menu(self, row):
        return self.key(GREEN, *[DOWN] * row, GREEN)

    def wait(self, ms):
        self.t += ms
        return self

    def shot(self, name):
        self.s.append("shot %d %s" % (self.t + 300, name))
        self.t += 350
        return self

    def at(self, line, *a):                                # T in the line is now
        self.s.append(line.replace("T", str(self.t), 1) % a if a else line.replace("T", str(self.t), 1))
        return self

    def run(self, name, mem="ex_mem.bin", save=None, ok=True):
        if ONLY and name not in ONLY:
            return ""
        s = self.s + (["saveall build/sim/" + save] if save else []) + ["end %d" % (self.t + 500)]
        image = {"k5": "build/k5plus.bin", "u22": "build/uv22.bin"}.get(self.radio, "build/kraken.bin")
        r = subprocess.run(["build/radio", image, "k5" if self.radio == "u22" else self.radio, "build/sim/" + mem, write("ex_%s_%s.txt" % (self.radio, name), s), "build/sim/u22_" if self.radio == "u22" else "build/sim/%s_ex_%s_" % (self.radio, name)], capture_output=True, text=True)
        print(self.radio, name, "|", " | ".join(x.strip() for x in r.stdout.splitlines()[1:] if "GPS:" not in x), r.stderr.strip())
        if (r.returncode == 0) != ok:
            sys.exit("the simulated run '%s' failed" % name)
        return r.stdout


def channel(nor, i):
    b = nor[i * 32:i * 32 + 32]
    return None if b[0] == 255 else b


if __name__ == "__main__":
    subprocess.run(["node", "sim/k5_make.js", "build/sim/k5atlas.bin"], check=True, stdout=subprocess.DEVNULL)
    for radio in ("k5", "u22", "m0", "m4"):
        # typed: heard, talked on, and gone again; and things that aren't frequencies
        d = Day(radio).type("14658").shot("typing").key(GREEN).wait(300)
        d.at("sig 14658000 170 0 T %d" % (d.t + 3000)).wait(1500).at("hear T 14658000").shot("tuned").wait(2500)
        d.at("ptt T %d" % (d.t + 1000)).wait(700).at("send T 14658000 0 %x" % LO).wait(1000).key(BLUE).wait(300)
        d.at("sig %d 170 0 T %d" % (A, d.t + 2000)).wait(1500).at("hear T %d" % A).wait(2500)
        d.type("162.55").key(GREEN).wait(400).at("ptt T %d" % (d.t + 800)).wait(600).at("send T 0 0 0").shot("noaa").wait(800).key(BLUE)
        d.type("300").key(GREEN).shot("bad").key(BLUE).type("462562").key(GREEN).wait(300).at("tuned T 46256250").key(BLUE).run("typed")
        # a repeater typed in: its offset and tone, named, and saved in the second zone; then used after a restart
        d = Day(radio).type("147.06").key(GREEN).wait(300).key(GREEN).shot("edit").key(DOWN, DOWN, GREEN).shot("tx").key(UP).wait(100)
        d.key(DOWN, GREEN, *[UP] * 9).shot("tone").key(GREEN, UP, UP, UP, GREEN).wait(100)
        for c in "W5AB": d.type({"W": "9", "5": "55555"[:4], "A": "2", "B": "22"}[c], gap=150).wait(1300)
        d.shot("name").key(GREEN, UP).key(GREEN).shot("zones").key(DOWN, GREEN).wait(600).shot("saved")
        d.at("ptt T %d" % (d.t + 1000)).wait(700).at("send T 14766000 885 %x" % LO).wait(800)
        d.run("save", save="ex_%s_saved.bin" % radio)
        if not ONLY or "save" in ONLY:
            n, was = open("build/sim/ex_%s_saved.bin" % radio, "rb").read(), open("build/sim/ex_mem.bin", "rb").read()
            want = record("W5AB", 14706000, 14766000, 0, 885)
            assert channel(n, 103) == want, (channel(n, 103), want)
            assert n[:103 * 32] == was[:103 * 32] and n[104 * 32:0x8000] == was[104 * 32:0x8000] and n[0xA000:0xB000] == was[0xA000:0xB000] and n[0xF000:0x10000] == was[0xF000:0x10000], "something else changed"
            # change one that is there, then delete another: everything around them stays
            d = Day(radio).menu(10).key(DOWN, DOWN, DOWN, DOWN, DOWN, GREEN).shot("edit").key(DOWN, DOWN, DOWN, GREEN).wait(900).shot("changed").key(UP)
            d.wait(300).menu(10).key(UP, GREEN).wait(900).shot("deleted").run("change", mem="ex_%s_saved.bin" % radio, save="ex_%s_changed.bin" % radio)
            n2 = open("build/sim/ex_%s_changed.bin" % radio, "rb").read()
            a = [i for i in range(1000) if channel(n, i) != channel(n2, i)]
            assert len(a) == 2 and channel(n2, a[0])[14] & 3 == 2 and channel(n2, a[1]) is None and channel(n2, a[0])[:14] == channel(n, a[0])[:14], a
            assert n2[0xA000:0xB000] == was[0xA000:0xB000] and n2[0xF000:0x10000] == was[0xF000:0x10000]
        # the broadcast radio: typed, stepped, sought, saved; quiet during a call and for talking, and back after
        d = Day(radio)
        for f in (889, 1017, 1045): d.s.append("fm %d" % f)
        d.type("88.9").key(GREEN).wait(700).at("hear T 889").shot("fm")
        for _ in range(9): d.at("tuned T %d" % A).wait(130)                  # dual watch is on: every change of channel would be a pop in the sound
        d.key(UP).wait(500).at("hear T 890").key(GREEN).wait(SEEK[radio] + 1500).at("hear T 1017").type("01").wait(300).shot("set")
        d.key(GREEN).wait(1500 + SEEK[radio] // 4).at("hear T 1045").hold("1").wait(300).at("hear T 1017").type("1").shot("fm_typing").type("04.5").wait(500).at("hear T 1045").type("889").wait(400).at("hear T 889").type("300").wait(300).type("10").key(BLUE, BLUE).wait(200).at("hear T 889").hold("1").wait(300).at("hear T 1017")
        d.at("sig %d 170 0 T %d" % (A, d.t + 2500)).wait(1500).at("hear T %d" % A).shot("call").wait(3200).at("hear T 1017")
        d.at("ptt T %d" % (d.t + 1000)).wait(700).at("send T 14611500 885 %x" % LO).wait(1700).at("hear T 1017").wait(5500).key(BLUE).wait(400).at("hear T 0").wait(200)
        d.run("fm", save="ex_%s_fm.bin" % radio)
        if not ONLY or "fm" in ONLY:
            Day(radio).s.append("fm 1017")
            e = Day(radio); e.s.append("fm 1017"); e.menu(8).wait(700).at("hear T 1017").shot("kept").run("fm2", mem="ex_%s_fm.bin" % radio)
        if radio == "u22": continue                       # the rest is the same code on the same processor as the UV-K5 Plus
        if radio not in ("k5", "u22"):
            d = Day(radio); d.s += ["fm 889", "fm 1017", "fmskips 11"]
            d.type("88.9").key(GREEN).wait(1500).at("hear T 889").key(UP).wait(900).at("hear T 890").key(BLUE).wait(500).at("hear T 0").run("fmskips")
        # the group: a callsign, where you are sent by hand, after talking, and heard from another radio
        d = Day(radio, 9000 if radio not in ("k5", "u22") else 3500).menu(9).key(DOWN, DOWN, DOWN, GREEN)
        call = {"u22": ("9", "5555", "2", "3", "44"), "k5": ("9", "5555", "2", "3", "44"), "m0": ("55", "22", "5555", "99", "999", "9999"), "m4": ("66", "5555", "2")}[radio]
        for k in call: d.type(k, gap=150).wait(1300)
        d.shot("callsign").key(GREEN).wait(400).key(*[DOWN] * 0)
        d.at("beacon T %d" % (d.t + 4000)).key(GREEN).wait(700).shot("sending").wait(3000).shot("sent")
        d.key(DOWN, GREEN, BLUE, BLUE).wait(31000)
        d.at("ptt T %d" % (d.t + 1500)).wait(1000).at("send T 14611500 885 %x" % LO).wait(1200)
        out = d.run("group", save="ex_%s_group.bin" % radio)
        assert ONLY or out.count("message on the air") == 2, out
        # digital codes sent, plain and turned over, on a radio whose calibration has no level for them; also with a callsign in, which keeps the message receiver on
        for name, mem in (("codes", "ex_codes.bin"), ("codes_call", "ex_%s_codes2.bin" % radio)):
            d = Day(radio)
            if name == "codes_call":
                m = bytearray(open("build/sim/ex_%s_group.bin" % radio, "rb").read()); m[:0x8000] = CODES[:0x8000]; m[0xC000:0xD000] = b"\xff" * 4096
                write(mem, bytes(m))
            for f, tone in ((46260000, 1), (46260000, 106), (14611500, 25), (14611500, 201)):
                d.at("ptt T %d" % (d.t + 900)).wait(600).at("send T %d %d %x" % (f, tone, (240 - 6) << 8 | 0xFF if f > 4e7 else LO)).wait(900).key(UP).wait(200)
            d.run(name, mem=mem)
        # a weak station on the other side of dual watch, whose squelch takes 300 ms to open; then the lower side key while it is heard
        d = Day(radio); d.s.append("lazy 300")
        d.at("sig %d 90 885 T 12000" % B).wait(1800).at("hear T %d" % B).wait(300).shot("weak").key(0).wait(700).at("hear T 0").shot("now_single").key(0).wait(1500).at("hear T %d" % B).shot("now_dual").run("weak")
        # on a channel: a side key during a call says what it did
        d = Day(radio).at("sig %d 170 0 T 12000" % A).wait(900).key(0).shot("single").wait(300).key(0).shot("dual").at("hear T %d" % A).run("flip")
        # the VFO: type, step, talk, type another from there, and on the K5 Plus its V/M key: pressed, back and forth; held, the zones
        d = Day(radio).type("14652").key(GREEN).wait(300).key(UP, UP).wait(200).at("tuned T 14653000").shot("vfo").key(DOWN).wait(200).at("tuned T 14652500")
        d.at("ptt T %d" % (d.t + 800)).wait(600).at("send T 14652500 0 %x" % LO).wait(700).type("446").shot("vfo_type").key(GREEN).wait(300).key(UP).wait(200).at("tuned T 44601250")
        if radio in ("k5", "u22"):
            d.key(19).wait(200).shot("memory").key(19).wait(300).at("tuned T 44601250").shot("vfo_again").key(19).wait(200)
            d.s.append("key 19 %d %d" % (d.t, d.t + 800)); d.wait(900).shot("zones_held").key(BLUE, BLUE)
            d.at("sig %d 170 0 T %d" % (A, d.t + 4000)).wait(700).key(18).shot("ab_in_call")
        d.run("vfo")
    for radio, other in (("k5", "m0"), ("m0", "k5"), ("m4", "m0")):
        f = "build/sim/%s_ex_group_mail_0.bin" % other
        d = Day(radio, 9000 if radio not in ("k5", "u22") else 4000)
        d.at("sig %d 170 0 T %d" % (A, d.t + 1300)).at("mail %d %d %s" % (d.t + 800, A, f)).wait(1500).shot("home").menu(9).shot("list").key(GREEN).shot("who").run("heard", mem="ex_%s_group.bin" % radio)
    print("typing, channels, the broadcast radio and the group: all right")

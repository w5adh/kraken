#!/usr/bin/env python3
"""Mock-ups of the UV-21's screens, 128 by 160: the firmware's own code with the layouts of src/tall.inc, drawn eight times as large. After hd/make_hd.py."""
import re
import subprocess

O = "build/hd/tall"
subprocess.run("rm -rf %s; cp -r build/hd/src %s" % (O, O), shell=True, check=True)


def edit(name, *pairs):
    s = open(O + "/" + name).read()
    for a, b in pairs:
        assert a in s, (name, a)
        s = s.replace(a, b)
    open(O + "/" + name, "w").write(s)


edit("gfx.h", ("LCD_W 160", "LCD_W 128"), ("LCD_H 128", "LCD_H 160"), ("SEEN_W 160", "SEEN_W 128"))
parts = re.split(r"/\*@(\w+)\*/\n", open("src/tall.inc").read())[1:]
for f in ("ui.c", "sats.inc"):
    s = open(O + "/" + f).read()
    for name, code in zip(parts[::2], parts[1::2]):
        m = re.search(r"^static void %s\([^;{]*\)[^\n]*\n\{\n.*?^\}\n" % name, s, re.S | re.M)
        if m:
            s = s[:m.start()] + code + s[m.end():]
            print(name, end=" ")
    open(O + "/" + f, "w").write(s)
edit("ui.c", ("first = cur - cur % 4", "first = cur - cur % 5"), ("i < 4 && first + i < n", "i < 5 && first + i < n"), ('"Menu"\n#define NO "Exit"', '"Green"\n#define NO "Blue"'))
edit("sats.inc", ("G_R 46", "G_R 43"), ("G_X 49", "G_X 63"), ("G_Y 78", "G_Y 88"))
C = "clang --target=wasm32 -O2 -nostdlib -ffreestanding -fno-builtin -Wall -Wextra -Wno-unused-function -Wno-unused-variable -Wno-unused-macros -DK5PLUS -DKRAKEN_WEB -I%s -Wl,--no-entry -Wl,-z,stack-size=65536 -o build/hd/tall.wasm" % O
subprocess.run(C.split() + [O + "/%s.c" % n for n in ("web", "ui", "gfx_hd", "hdart", "dcs", "assets", "angle", "atlas", "storm", "orbit")], check=True)

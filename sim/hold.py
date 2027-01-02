#!/usr/bin/env python3
"""The three million keys again, on a build where a plain read of anything in the UV-K5 Plus's memory chip stops the program."""
import re, subprocess, sys
os = __import__("os")
D = "build/hold/"
os.makedirs(D, exist_ok=True)
F = "clang -Oz -g -fno-builtin -fno-pie -ffunction-sections -fdata-sections -Wno-missing-field-initializers -DK5PLUS -DKRAKEN_HOLD -Isrc -Isim -c".split()
objs = [D + "first.o"]
subprocess.run(F + ["-DFIRST", "sim/hold.c", "-o", objs[0]], check=True)
for f in ["src/%s.c" % n for n in "ui storm assets gfx dcs angle atlas orbit store_demo".split()] + ["sim/keys.c", "sim/hold.c"]:
    o = D + os.path.basename(f)[:-2] + ".o"
    subprocess.run(F + [f, "-o", o], check=True)
    name = os.path.basename(f)[:-2]
    there = subprocess.run(["llvm-readelf", "-SW", o], capture_output=True, text=True, check=True).stdout
    want = [s for s in re.findall(r"\] (\.rodata\S*)", there) if (name in ("ui", "storm", "assets") and s.startswith(".rodata.str")) or re.match(r"\.rodata\.(font_\w+_(bits|g)|tentacle_(top|bot)|kraken_(body|dark|eye|word)|land|themes)$", s)]
    if want: subprocess.run(["llvm-objcopy", *["--rename-section=%s=hold,alloc,load,readonly,data" % s for s in want], o], check=True)
    objs.append(o)
subprocess.run(["clang", "-no-pie", "-fuse-ld=lld", "-o", "build/hold/keys", *objs], check=True)
sys.exit(subprocess.run(["build/hold/keys"]).returncode != 0)

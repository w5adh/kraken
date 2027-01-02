#!/usr/bin/env python3
"""A scan must run as fast on UHF, where the hiss sits just under the squelch, as on VHF, and still stop for a weak signal."""
import subprocess
import sys

from run import memory, write

U = [("GMRS %d" % (i + 1), 46255000 + i * 2500, 46255000 + i * 2500) for i in range(12)]
V = [("MARINE %d" % (i + 1), 15605000 + i * 5000, 15605000 + i * 5000) for i in range(12)]
for name, chans, hiss in (("vhf", V, 73), ("uhf", U, 73), ("uhf_hiss", U, 82)):
    write("scan.bin", memory([("ONE", chans)]))
    for radio, image, art in (("m4", "kraken", 0), ("k5", "k5plus", 1), ("u22", "uv22", 1)):
        weak = chans[7][1]
        s = (["put 1F0000 build/%s-art.bin" % image] if art else []) + ["hiss %d" % hiss, "lazy 250", "key 1 3000 3060", "tunes 100", "sig %d 118 0 12000 16000" % weak, "hear 15500 %d" % weak, "end 16500"]
        r = subprocess.run(["build/radio", "build/%s.bin" % image, "m4" if radio == "m4" else "k5", "build/sim/scan.bin", write("scan.txt", s), "build/sim/u22_" if radio == "u22" else "build/sim/scan_"], capture_output=True, text=True)
        print(name, radio, "|", " | ".join(x.strip() for x in r.stdout.splitlines()[1:] if "GPS:" not in x), r.stderr)
        if r.returncode: sys.exit("the scan is too slow, or missed the weak signal")

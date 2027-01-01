#!/usr/bin/env python3
"""Runs the backup tool on both simulated boards and checks every byte it sends back."""
import os
import subprocess
import sys

os.makedirs("build/sim", exist_ok=True)
image = open("build/backup.bin", "rb").read()
assert len(image) <= 1024, "the backup tool must fit one page"


def crc16(d):
    c = 0
    for b in d:
        c ^= b << 8
        for _ in range(8):
            c = (c << 1 ^ 0x1021 if c & 0x8000 else c << 1) & 0xFFFF
    return c


def ask(cmd, a):
    x = [ord(cmd), a & 255, a >> 8 & 255, a >> 16]
    return bytes([0x4B] + x + [x[0] ^ x[1] ^ x[2] ^ x[3]])


nor = bytes((i * 31 + (i >> 8) * 17 + 5) & 255 for i in range(65536))
open("build/sim/b_nor.bin", "wb").write(nor)
flash = bytes((i * 7 + 3) & 255 for i in range(0x1000)) + image
asks = [("i", 0)] + [("f", a) for a in range(0, 0x1400, 256)] + [("s", a) for a in list(range(0, 0x800, 256)) + [0xA200, 0xF000, 0xFF00]]
bad = bytearray(ask("f", 0))
bad[5] ^= 1
stream = b"".join(ask(*q) for q in asks[:3]) + bytes(bad) + b"".join(ask(*q) for q in asks[3:])
open("build/sim/b_in.bin", "wb").write(stream)
for board in ("m0", "m4"):
    open("build/sim/b.txt", "w").write("pc build/sim/b_in.bin build/sim/b_out.bin\nend 3000\n")
    r = subprocess.run(["build/radio", "build/backup.bin", board, "build/sim/b_nor.bin", "build/sim/b.txt", "build/sim/b_"],
                       capture_output=True, text=True)
    out, at = open("build/sim/b_out.bin", "rb").read(), 0
    if r.returncode:
        sys.exit("%s: the simulated run failed: %s" % (board, r.stdout + r.stderr))
    for c, a in asks:
        n = 24 if c == "i" else 256
        f = out[at:at + n + 8]
        at += n + 8
        assert f[:2] == b"KD" and f[2:6] == ask(c, a)[1:5], (board, c, hex(a), f[:8])
        assert crc16(f[2:-2]) == int.from_bytes(f[-2:], "big"), (board, "crc")
        d = f[6:-2]
        if c == "i":
            assert d[:16] == b"KRAKEN BACKUP 1\0" and d[20:23] == b"\x20\x40\x15", (board, d)
        else:
            want = (flash.ljust(0x20000, b"\0") if c == "f" else nor)[a:a + 256]
            if c == "f" and a + 256 > len(flash):
                d, want = d[:len(flash) - a], want[:len(flash) - a]
            assert d == want, (board, c, hex(a))
    assert at == len(out), (board, "extra bytes", len(out) - at)
    print("%s: backup tool, %d blocks read back exactly; a damaged request got no answer" % (board, len(asks)))

    # Kraken itself answers '?' with one line of facts
    open("build/sim/q_in.bin", "wb").write(b"?")
    open("build/sim/q.txt", "w").write("pc build/sim/q_in.bin build/sim/q_out.bin\nend 4000\n")
    r = subprocess.run(["build/radio", "build/kraken.bin", board, "build/sim/memory.bin", "build/sim/q.txt", "build/sim/q_"],
                       capture_output=True, text=True)
    line = open("build/sim/q_out.bin", "rb").read().decode("ascii")
    if r.returncode or not line.startswith("KRAKEN 0.10.0 board M" + board[1]) or not line.endswith("\r\n"):
        sys.exit("%s: Kraken's answer to '?' is wrong: %r %s" % (board, line, r.stdout + r.stderr))
    print("%s: Kraken says %s" % (board, line.strip()))

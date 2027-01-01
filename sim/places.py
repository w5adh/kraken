#!/usr/bin/env python3
"""The Places page on a cable that loses what isn't fetched in time, started at several moments, from several screens. With an argument: another UV-17 image."""
import subprocess, sys
from concurrent.futures import ThreadPoolExecutor
from run import ZONES, memory, write
OLD = sys.argv[1:]
subprocess.run(["node", "sim/k5_make.js", "build/sim/k5atlas.bin"], check=True, stdout=subprocess.DEVNULL)
write("pp_mem.bin", memory(ZONES))
for a, b in (("atlas", "pp"), ("k5atlas", "ppk")): write(b + ".bin", open("build/sim/%s.bin" % a, "rb").read()[:12000])


def one(job):
    board, slow, t, screen = job
    k5 = board == "k5"
    s = ["put 1F0000 build/k5plus-art.bin"] if k5 else ["gps 0 64800 10127 9 0"]
    s += screen + ["page %d build/sim/%s.bin %d" % (t, "ppk" if k5 else "pp", slow), "end %d" % (t + 60000)]
    if t == 5003 and slow: s.append("shot %d pc" % (t + 1100))
    r = subprocess.run(["build/radio", "build/k5plus.bin" if k5 else OLD[0] if OLD else "build/kraken.bin", board, "build/sim/pp_mem.bin", write("pp_%s_%d_%d_%d.txt" % (board, slow, t, len(screen)), s), "build/sim/%s_pp_" % board], capture_output=True, text=True)
    return job, r.returncode, [x.strip() for x in r.stdout.splitlines() if " page:" in x][-1:], "%s%s" % (r.stderr.strip(), "")


MENU = ["key 2 2600 2660"]
FM = ["fm 1017", "key 2 2600 2660"] + ["key 3 %d %d" % (2800 + i * 170, 2860 + i * 170) for i in range(8)] + ["key 2 4300 4360"]
jobs = [(b, s, t, c) for b in ("m0", "m4") + (() if OLD else ("k5",)) for s in ((1,) if OLD else (0, 1)) for t, c in ((3000, []), (3007, []), (3441, []), (5003, MENU), (5019, FM))]
bad = 0
with ThreadPoolExecutor(2) as x:
    for job, rc, said, err in x.map(one, jobs):
        good = bool(said) and len(set(said[0].split()[1:4:2])) == 1 and (not job[1] or " 0 times" in said[0])      # GPS messages lost meanwhile don't matter
        if not job[1]: good = True                        # all at once is how it was done before: shown, not required
        bad += not good
        print(job[0], "a letter at a time" if job[1] else "all at once", job[2], len(job[3]), "ok" if good else "FAILED", *said, err)
sys.exit(bool(bad))

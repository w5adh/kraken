#!/usr/bin/env python3
"""The website's pictures, sharp: builds build/hd/*.wasm, where the firmware's own screens are drawn S times as large from the original
outlines of the lettering and the Kraken, in the same places. The radio never runs this. Run from the folder with the Makefile."""
import os
import re
import runpy
import subprocess
import sys

from PIL import Image, ImageDraw, ImageFont

S, OUT = 8, "build/hd/src"
os.makedirs(OUT, exist_ok=True)
subprocess.run("rm -f %s/*; cp src/*.c src/*.h src/*.inc web/web.c hd/gfx_hd.c %s/" % (OUT, OUT), shell=True, check=True)
os.makedirs("build/hd/tmp", exist_ok=True)
word = "fonts/Word.ttf" if os.path.exists("fonts/Word.ttf") else "fonts/BarlowSemiCondensed-800.ttf"
sys.argv = ["make_assets.py", "fonts/BarlowSemiCondensed-700.ttf", "fonts/BarlowSemiCondensed-800.ttf", word, "build/hd/tmp"]
m = runpy.run_path("tools/make_assets.py")
blob, c = bytearray(), ['#include "assets.h"\n#include "hd.h"\n']


def keep(im):
    at = len(blob)
    blob.extend(im.tobytes())
    return at


for name, path, px, only in (("name", m["F800"], 31, None), ("long", m["F800"], 21, None), ("town", m["F700"], 16, None), ("small", m["F700"], 13, None), ("huge", m["F800"], 37, "ABCDEFGHIJKLMNOPQRSTUVWXYZ19")):
    f, big, rows = ImageFont.truetype(path, px), ImageFont.truetype(path, px * S), []
    top = f.getbbox("H")[1] - 1
    for ch in map(chr, range(32, 127)):
        x0, y0, x1, y1 = big.getbbox(ch)
        w, h = x1 - x0, y1 - y0
        if w <= 0 or h <= 0 or only and ch not in only:
            rows.append((0, 0, 0, 0, 0))
            continue
        im = Image.new("L", (w, h))
        ImageDraw.Draw(im).text((-x0, -y0), ch, font=big, fill=255)
        rows.append((keep(im), w, h, x0, y0 - top * S))
    c.append("static const hdglyph_t g_%s[95] = {%s};\n" % (name, ",".join("{%d,%d,%d,%d,%d}" % r for r in rows)))
c.append("const hdfont_t hdfonts[5] = {%s};\n" % ",".join("{&font_%s, g_%s}" % (n, n) for n in ("name", "long", "town", "small", "huge")))
masks = []
for name in ("body", "dark", "eye"):
    Q = S * 3
    im = Image.new("L", (128 * Q, 74 * Q))
    m[name](ImageDraw.Draw(im), lambda x, y: ((x - 64) * .25 * Q, y * .25 * Q * .95), .25 * Q)
    im = im.resize((128 * S, 74 * S), Image.BOX)
    x, y, w, h = m["BOX"][name]
    masks.append(("kraken_" + name, keep(im.crop((x * S, y * S, (x + w) * S, (y + h) * S)))))
f = ImageFont.truetype(word, 36 * S)
x0, y0, x1, y1 = f.getbbox("Kraken")
im = Image.new("L", (x1 - x0, y1 - y0))
ImageDraw.Draw(im).text((-x0, -y0), "Kraken", font=f, fill=255)
masks.append(("kraken_word", keep(im.resize((m["ww"] * S, m["wh"] * S), Image.LANCZOS))))
c.append("const hdmask_t hdmasks[4] = {%s};\n" % ",".join("{%s,%d}" % k for k in masks))
open(OUT + "/hd.h", "w").write('''#include "gfx.h"
#define S %d
typedef struct { int at, w, h, x, y; } hdglyph_t;
typedef struct { const font_t *f; const hdglyph_t *g; } hdfont_t;
typedef struct { const uint8_t *bits; int at; } hdmask_t;
extern const hdfont_t hdfonts[5];
extern const hdmask_t hdmasks[4];
extern uint8_t hdbits[%d];
''' % (S, len(blob)))
open(OUT + "/hdart.c", "w").write("".join(c) + "uint8_t hdbits[%d];\n" % len(blob))
open("build/hd/art.bin", "wb").write(blob)


def sub(p, a, b):
    s = open(OUT + "/" + p).read()
    assert s.count(a) == 1, (p, a[:60], s.count(a))
    open(OUT + "/" + p, "w").write(s.replace(a, b))


s = open(OUT + "/ui.c").read()
i = s.index("    for (int x = 0; x < WIDE; x++) {\n        if (!(x & 15) && gfx_idle)")
j = s.index("    for (int i = 0; i < 10; i++)\n        gfx_disc(LEFT * 16 + suckers")
s = s[:i] + "    hd_arm(LEFT, WIDE, y, skin);\n" + s[j:]
s = s.replace('#include "art.h"', '#include "art.h"\nvoid hd_arm(int, int, int, uint16_t);\nvoid hd_globe(int, int, int, const uint8_t *, int, const int *, const uint16_t *);', 1)
open(OUT + "/ui.c", "w").write(s)
s = open(OUT + "/sats.inc").read()
i = s.index("    for (int y = -(r >> 4) - 1;")
j = s.index("\n}\n", i)
s = s[:i] + "    gfx_disc(G_X * 16 + 8, G_Y * 16 + 8, r, c);" + s[j:]
i = s.index("    for (int y = -G_R; y <= G_R; y++) {\n        uint16_t *p = gfx_line(G_Y + y);")
j = s.index("    for (int i = 1; i < RING_N; i++) {                    /* how far")
s = s[:i] + "    { int k[7] = { pl.ux, pl.uy, pl.uz, pl.sx, pl.sy, pl.sz, pl.lim }; hd_globe(G_X, G_Y, G_R, &gl.land[0][0], sizeof gl.land[0], k, &pl.tint[0][0]); }\n" + s[j:]
open(OUT + "/sats.inc", "w").write(s)
s = open(OUT + "/web.c").read()
i = s.index("uint32_t *EXPORT(draw)(void)")
s = s[:i] + '''uint32_t *hd_done(void);
extern uint8_t hdbits[];
uint8_t *EXPORT(art_in)(void) { return hdbits; }
int EXPORT(scale)(void) { return %d; }
uint32_t *EXPORT(draw)(void) { gfx_strip(0); ui_draw(&u); return hd_done(); }
''' % S
s = s.replace("static uint32_t rgba[SEEN_W * LCD_H];", "")
open(OUT + "/web.c", "w").write(s)
C = "clang --target=wasm32 -O2 -nostdlib -ffreestanding -fno-builtin -Wall -Wextra -Wno-unused-function -Wno-unused-variable -I%s -Wl,--no-entry -Wl,-z,stack-size=65536" % OUT
for name, flags, more in (("kraken", "", "gps"), ("k5plus", "-DK5PLUS -DKRAKEN_WEB", "")):
    src = [OUT + "/%s.c" % n for n in ("web", "ui", "gfx_hd", "hdart", "dcs", "assets", "angle", "atlas", "storm", "orbit") + ((more,) if more else ())]
    subprocess.run(C.split() + flags.split() + ["-o", "build/hd/%s.wasm" % name] + src, check=True)
print("sharp screens:", len(blob), "bytes of outlines")

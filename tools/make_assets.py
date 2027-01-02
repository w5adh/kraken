#!/usr/bin/env python3
"""Turns the fonts, the kraken drawing, the tentacle and the color schemes into src/assets.c and .h.

Usage: make_assets.py FONT700 FONT800 WORDMARK_FONT OUT_DIR
"""
import sys
from PIL import Image, ImageDraw, ImageFont

F700, F800, FWORD, OUT = sys.argv[1:5]
VERSION = "Version 0.14.1"

THEMES = {
    "Abyss": "#04121C #0D3A47 #071E2A #1D4654 #1D5666 #4FE0C6 #FF7A45 #6B3428 #FF9A70 #F2F7EE #B9D0D0 #4FE0C6",
    "Blood Tide": "#160507 #4A1318 #260A0D #612026 #742A30 #FF6B5E #FFC247 #6B4A12 #FFD57A #FFF1EC #E0B5B0 #FF6B5E",
    "Kelp": "#081106 #21401A #11210D #34552A #3C6430 #A4E34F #FFAE42 #6B4416 #FFC67A #F4F9E8 #BFD3B0 #A4E34F",
    "Treasure": "#130D03 #443310 #231A08 #5C4719 #6E5520 #FFCB45 #FF7059 #6E2A20 #FF9C8A #FFF7E3 #DCCBA0 #FFCB45",
    "Deep Violet": "#0D0719 #33205C #1A1031 #48327A #543B8C #BBA2FF #FF7DB0 #6B2A49 #FFA3C8 #F6F1FF #C9BCE6 #BBA2FF",
    "Ice": "#05101F #143A66 #0A1E37 #24507F #2C5F94 #92D6FF #FFB53D #68481A #FFCB78 #F3F9FF #B5CBE3 #92D6FF",
    "Sandbar": "#14110A #41391F #221E11 #574D2F #685C38 #DEC58D #F0813F #66361B #FFA673 #FAF4E3 #CFC3A3 #DEC58D",
    "Ink": "#000000 #2B2B2B #141414 #454545 #505050 #F0F0F0 #FFB000 #5E4200 #FFC64D #FFFFFF #BEBEBE #F0F0F0",
    "Night Watch": "#000000 #3A0906 #1C0403 #5A100B #6B150F #EE4034 #FF9C8C #6B2E26 #FF9C8C #FF7A6C #E8584B #EE4034",
    "Daylight": "#F6F3E8 #D3E6E2 #E8EDE4 #AFCBC7 #9CC4BD #00695E #B83A08 #EDBFA6 #B83A08 #06202B #38535D #00695E",
    "Night Dive": "#000000 #21242A #101018 #4E4E54 #123A66 #2E96FF #FF9F0A #5E3A04 #FFB340 #FFFFFF #A8A8B0 #30D158",
    "Day Dive": "#E7EBF0 #FFFFFF #F7F7FA #C4C4CE #A9CDF5 #0064D8 #B84A00 #F2CDB0 #B84A00 #101014 #55555E #177A34",
}


def nibbles(vals):
    vals = list(vals) + [0] * (len(vals) % 2)
    return bytes(vals[i] << 4 | vals[i + 1] for i in range(0, len(vals), 2))


def carray(name, data, ctype="uint8_t"):
    rows = [",".join(str(v) for v in data[i:i + 24]) for i in range(0, len(data), 24)]
    return "const %s %s[%d] = {\n%s\n};\n" % (ctype, name, len(data), ",\n".join(rows))


def font(name, path, px, only=None):
    f = ImageFont.truetype(path, px)
    top = f.getbbox("H")[1] - 1
    vals, glyphs = [], []
    for c in range(32, 127):
        x0, y0, x1, y1 = f.getbbox(chr(c))
        w, h = max(0, x1 - x0), max(0, y1 - y0)
        if only and chr(c) not in only:
            w = h = 0
        off = len(vals)
        if w and h:
            im = Image.new("L", (w, h))
            ImageDraw.Draw(im).text((-x0, -y0), chr(c), font=f, fill=255)
            vals += [(v + 8) // 17 for v in im.get_flattened_data()]
        glyphs.append((off, round(f.getlength(chr(c))), w, h, x0, y0 - top if h else 0))
    height = f.getbbox("Hgjpqy")[3] - top
    out = "static const glyph_t %s_g[95] = {\n%s\n};\n" % (name, ",\n".join("{%d,%d,%d,%d,%d,%d}" % g for g in glyphs))
    out += "static " + carray(name + "_bits", nibbles(vals))
    return out + "const font_t %s = { %d, %s_g, %s_bits };\n" % (name, height, name, name)


def bez(p, n=48):
    out = []
    for i in range(0, len(p) - 1, 3):
        a, b, c, d = p[i:i + 4]
        for k in range(n + 1):
            t = k / n
            u = 1 - t
            out.append(tuple(u**3 * a[j] + 3 * u * u * t * b[j] + 3 * u * t * t * c[j] + t**3 * d[j] for j in (0, 1)))
    return out


# the kraken, in the mock-up's 640 x 320 drawing space
W, H, X0, S = 128, 74, 64, 0.25      # output size, left crop, scale
Q = 8                                # oversampling


BOX = {}                             # each layer keeps only the part that isn't empty


def layer(draw_fn):
    im = Image.new("L", (W * Q, H * Q))
    d = ImageDraw.Draw(im)
    draw_fn(d, lambda x, y: ((x - X0) * S * Q, y * S * Q * 0.95), S * Q)
    im = im.resize((W, H), Image.BOX)
    im = im.point(lambda v: (v + 8) // 17)
    x0, y0, x1, y1 = im.getbbox()
    x0, x1 = x0 & ~1, (x1 + 1) & ~1
    BOX[draw_fn.__name__] = (x0, y0, x1 - x0, y1 - y0)
    return list(im.crop((x0, y0, x1, y1)).get_flattened_data())


ARMS = [([(276, 214), (250, 290), (170, 290), (150, 230), (136, 184), (190, 170), (196, 206)], 26),
        ([(262, 190), (200, 210), (110, 220), (84, 150), (64, 90), (124, 70), (134, 112)], 26),
        ([(298, 226), (290, 290), (240, 312), (190, 300)], 24)]
DOTS = [(258, 250), (226, 270), (188, 268), (158, 244), (218, 206), (176, 208), (134, 194), (100, 168), (84, 130)]
HEAD = [(320, 8), (392, 8), (412, 78), (396, 130), (386, 164), (396, 190), (388, 214), (372, 250), (268, 250),
        (252, 214), (244, 190), (254, 164), (244, 130), (228, 78), (248, 8), (320, 8)]


def disc(d, m, s, x, y, rx, ry=None):
    ry = ry or rx
    a, b = m(x, y)
    d.ellipse((a - rx * s, b - ry * s, a + rx * s, b + ry * s), fill=255)


def body(d, m, s):
    for pts, w in ARMS:
        for x, y in bez(pts):
            disc(d, m, s, x, y, w / 2)
            disc(d, m, s, 640 - x, y, w / 2)
    d.polygon([m(*p) for p in bez(HEAD)], fill=255)


def dark(d, m, s):
    for x, y in DOTS:
        disc(d, m, s, x, y, 7)
        disc(d, m, s, 640 - x, y, 7)
    for x in (286, 354):
        disc(d, m, s, x, 172, 21, 25)


def eye(d, m, s):
    for x in (288, 352):
        disc(d, m, s, x, 172, 8, 18)


def word():
    f = ImageFont.truetype(FWORD, 36)
    x0, y0, x1, y1 = f.getbbox("Kraken")
    im = Image.new("L", (x1 - x0, y1 - y0))
    ImageDraw.Draw(im).text((-x0, -y0), "Kraken", font=f, fill=255)
    return im.size, [(v + 8) // 17 for v in im.get_flattened_data()]


# the tentacle, drawn 596 x 88 in the mock-up and 152 x 22 here
K = 152 / 596


def edge(pts):
    p = sorted((x * K, y / 4) for x, y in bez(pts, 200))
    out = []
    for i in range(152):
        x = i + 0.5
        lo = max((q for q in p if q[0] <= x), default=p[0])
        hi = min((q for q in p if q[0] >= x), default=p[-1])
        t = 0 if hi[0] == lo[0] else (x - lo[0]) / (hi[0] - lo[0])
        out.append(round((lo[1] + t * (hi[1] - lo[1])) * 16))
    return out


TOP = edge([(4, 50), (90, 20), (180, 14), (280, 36), (380, 58), (470, 40), (596, 2)])
BOT = edge([(4, 50), (110, 50), (200, 68), (300, 72), (400, 76), (480, 86), (596, 86)])
SUCK = [(55, 44, 6), (110, 42, 8), (165, 41, 11), (222, 45, 12), (280, 54, 12), (340, 59, 12), (400, 60, 13),
        (458, 57, 16), (514, 54, 19), (570, 47, 23)]


def rgb565(h):
    r, g, b = (int(h[i:i + 2], 16) for i in (1, 3, 5))
    return "0x%04X" % (round(r * 31 / 255) << 11 | round(g * 63 / 255) << 5 | round(b * 31 / 255))


(ww, wh), wv = word()
c = '/* Made by tools/make_assets.py. Do not edit. Lettering: Barlow Semi Condensed and the wordmark font, both SIL OFL 1.1. */\n#include "assets.h"\n#include "ui.h"\n'
c += font("font_name", F800, 31) + font("font_long", F800, 21) + font("font_town", F700, 16) + font("font_small", F700, 13)
c += font("font_huge", F800, 37, "ABCDEFGHIJKLMNOPQRSTUVWXYZ19")      # the name of a weather warning
c += carray("kraken_body", nibbles(layer(body))) + carray("kraken_dark", nibbles(layer(dark))) + carray("kraken_eye", nibbles(layer(eye)))
c += carray("kraken_word", nibbles(wv))
c += carray("tentacle_top", TOP, "uint16_t") + carray("tentacle_bot", BOT, "uint16_t")
c += "const uint16_t suckers[10][3] = {%s};\n" % ",".join("{%d,%d,%d}" % (round(x * K * 16), y * 4, r * 4) for x, y, r in SUCK)
c += "const theme_t themes[THEMES] = {\n%s\n};\n" % ",\n".join("{%s}" % ",".join(map(rgb565, v.split())) for v in THEMES.values())
c += "const char *const theme_names[THEMES] = {%s};\n" % ",".join('"%s"' % k for k in THEMES)
h = '''/* Made by tools/make_assets.py. Do not edit. */
#ifndef KRAKEN_ASSETS_H
#define KRAKEN_ASSETS_H
#include "gfx.h"
#define KRAKEN_VERSION "%s"
#define KRAKEN_W %d
#define KRAKEN_H %d
%s#define WORD_W %d
#define WORD_H %d
#define TENTACLE_W 152
extern const font_t font_name, font_long, font_town, font_small, font_huge;
extern const uint8_t kraken_body[], kraken_dark[], kraken_eye[], kraken_word[];
extern const uint16_t tentacle_top[], tentacle_bot[], suckers[10][3];
#endif
''' % (VERSION, W, H, "".join("#define %s_BOX %d, %d\n#define %s_SIZE %d, %d\n" % (k.upper(), *b[:2], k.upper(), *b[2:]) for k, b in BOX.items()), ww, wh)
open(OUT + "/assets.c", "w").write(c)
open(OUT + "/assets.h", "w").write(h)
print("wordmark", ww, wh)

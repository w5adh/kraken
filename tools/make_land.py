#!/usr/bin/env python3
"""python3 tools/make_land.py LAND_MASK.inc COUNTIES.json > src/land.inc
The globe's land, one bit for each 1.5 degrees. Starts from Capsule+'s 3 degree map (MIT, W5ADH, from Natural Earth, public domain),
smoothed, and takes the United States from the Census Bureau's county outlines so that its coasts are right."""
import json, math, re, sys
s = open(sys.argv[1]).read()
b = [int(x, 16) for x in re.findall(r"0x([0-9a-f]{2})", s[s.index("hud_land["):])][:900]
old = lambda r, c: b[(k := max(0, min(59, r)) * 120 + c % 120) >> 3] >> (k & 7) & 1
t = json.load(open(sys.argv[2])); sx, sy = t["transform"]["scale"]; ox, oy = t["transform"]["translate"]
polys = []
for g in list(t["objects"].values())[0]["geometries"]:
    for rings in ([g["arcs"]] if g["type"] == "Polygon" else g["arcs"]):
        for r in rings[:1]:
            p = []
            for k in r:
                x = y = 0; a = []
                for dx, dy in t["arcs"][~k if k < 0 else k]: x += dx; y += dy; a.append((x * sx + ox, y * sy + oy))
                p += a[::-1] if k < 0 else a
            polys.append((min(v[0] for v in p), max(v[0] for v in p), min(v[1] for v in p), max(v[1] for v in p), p))
def us(x, y):
    for a, c, d, e, p in polys:
        if a <= x <= c and d <= y <= e:
            h = False
            for (x1, y1), (x2, y2) in zip(p, p[1:] + p[:1]):
                if (y1 > y) != (y2 > y) and x < (x2 - x1) * (y - y1) / (y2 - y1) + x1: h = not h
            if h: return True
    return False
out = bytearray(240 * 120 // 8); rows = []
for r in range(120):
    lat = 89.25 - r * 1.5; line = ""
    for c in range(240):
        lon = -179.25 + c * 1.5
        fr, fc = (90 - lat) / 3 - .5, (lon + 180) / 3 - .5
        w = v = 0
        for i in range(int(fr // 1) - 1, int(fr // 1) + 3):
            for j in range(int(fc // 1) - 1, int(fc // 1) + 3):
                g = math.exp(-((fr - i) ** 2 + (fc - j) ** 2) / (2 * .62 ** 2)); w += g; v += g * old(i, j)
        land = v / w >= .48
        if 24 < lat < 50 and -126 < lon < -66:
            n = sum(us(lon + dx, lat + dy) for dx in (-.5, 0, .5) for dy in (-.5, 0, .5)) >= 5
            mexico = lat < 32.5 and lon < -97.5 and not (lat > 29.8 and lon > -104) or lat < 26 and -106 < lon < -97.5
            canada = lat > 49 or (lat > 45 and lon > -84 and not (lon > -65)) or (lat > 43 and -81.5 < lon < -76.5)
            land = n or (land and (mexico or canada)) or (canada and -84 < lon < -67 and lat > 45.5)
        if land: k = r * 240 + c; out[k >> 3] |= 1 << (k & 7)
        line += "#" if land else "."
    rows.append(line)
print("/* Land in steps of 1.5 degrees, 240 by 120, from 180 W and the north pole. Made by tools/make_land.py. */\nstatic const uint8_t land[3600] = {")
for i in range(0, 3600, 24): print("    " + ", ".join("0x%02X" % v for v in out[i:i + 24]) + ",")
print("};")
print("\n".join(l[20:110] for l in rows[20:75]), file=sys.stderr)

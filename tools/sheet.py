#!/usr/bin/env python3
"""Puts simulated screens on one sheet, every pixel shown three times its size."""
import sys
from PIL import Image
out, cols, *files = sys.argv[1:]
cols = int(cols); K = 3; G = 14
rows = (len(files) + cols - 1) // cols
s = Image.new("RGB", (cols * (160 * K + G) + G, rows * (128 * K + G) + G), (110, 116, 120))
for i, f in enumerate(files):
    s.paste(Image.open(f).resize((160 * K, 128 * K), Image.NEAREST), (G + i % cols * (160 * K + G), G + i // cols * (128 * K + G)))
s.save(out)

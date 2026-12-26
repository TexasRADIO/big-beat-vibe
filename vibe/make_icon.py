#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""The Vibe's face (icon.png, 960 x 540): a bar of steps in Will's four colours and the name in Avenir Heavy,
at his size, never scaled. Read from ui/bb_name.inc. Usage: python3 vibe/make_icon.py vibe/big-beat/icon.png"""
import re, sys, pathlib
from PIL import Image, ImageDraw
src = (pathlib.Path(__file__).resolve().parent.parent / 'ui' / 'bb_name.inc').read_text()
nums = lambda name: [int(x, 0) for x in re.search(name + r'\[[^\]]*\]\s*=\s*\{([^}]*)\}', src, re.S).group(1).replace('\n', ' ').split(',') if x.strip()]
W, AT, PX = nums('bb_name_w'), nums('bb_name_at'), nums('bb_name_pixels')
H, GAP, SPACE = 53, 2, 14
def width(t): return sum(SPACE if c == ' ' else W[ord(c) - 65] + GAP for c in t)
def draw(img, t, x, y, ink):
    for c in t:
        if c == ' ': x += SPACE; continue
        g = ord(c) - 65; stride = (W[g] + 7) // 8
        for r in range(H):
            for b in range(W[g]):
                if PX[AT[g] + r * stride + b // 8] & (0x80 >> (b & 7)): img.putpixel((x + b, y + r), ink)
        x += W[g] + GAP
PAPER, INK, PINK, BLUE, YELLOW, RED = (242, 239, 230), (17, 17, 17), (255, 95, 162), (45, 107, 255), (255, 210, 63), (229, 50, 45)
square = '--square' in sys.argv
width_px, height_px = (512,512) if square else (960,540)
img = Image.new('RGB', (width_px,height_px), PAPER); d = ImageDraw.Draw(img)
rows = [(PINK, 0x8888), (BLUE, 0x0808), (YELLOW, 0xAAAA), (RED, 0x2492), (INK, 0x8A25)]
for r, (ink, bits) in enumerate(rows):
    for s in range(8 if square else 16):
        x, y = (49 if square else 56) + s * 53, (56 if square else 60) + r * 52
        d.rounded_rectangle([x, y, x + 43, y + 40], 8, fill=ink if bits >> (15 - s) & 1 else (221, 216, 202))
name = 'THE BIG BEAT'
draw(img, name, (width_px - width(name)) // 2, 390 if square else 400, INK)
img.save(sys.argv[1]); print(sys.argv[1], img.size)

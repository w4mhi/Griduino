#!/usr/bin/env python3
"""Make the smooth fonts of the Tab5 Home screen (needs Pillow).

  python3 make_fonts.py <folder containing LiberationSans-Regular.ttf and -Bold.ttf>

Fonts: https://github.com/liberationfonts/liberation-fonts (SIL Open Font License)
Output format: "VLW" smooth fonts, as read by M5GFX.
"""
import os
import struct
import sys
from PIL import Image, ImageDraw, ImageFont

TEXT = "".join(chr(c) for c in range(33, 127))
GRID = "0123456789.-<:+ABCDEFGHIJKLMNOPQRabcdefghijklmnopqrstuvwx"   # locators and numbers
LATIN = "".join(chr(c) for c in list(range(0xA1, 0x180)) + list(range(0x218, 0x21C)))   # accented letters in place names
FONTS = [("r28", "Regular", 28, TEXT), ("r36", "Regular", 36, TEXT), ("r40", "Regular", 40, TEXT),
         ("r52", "Regular", 52, TEXT), ("b40", "Bold", 40, TEXT), ("b52", "Bold", 52, TEXT),
         ("b96", "Bold", 96, GRID + "im"), ("b140", "Bold", 140, GRID), ("b270", "Bold", 270, "0123456789.-<:"),
         ("m24", "Regular", 24, TEXT + LATIN)]

here = os.path.dirname(os.path.abspath(__file__))
for name, style, size, chars in FONTS:
    font = ImageFont.truetype(os.path.join(sys.argv[1], f"LiberationSans-{style}.ttf"), size)
    ascent, descent = font.getmetrics()
    chars = sorted(set(chars))
    head, bitmaps = b"", b""
    for c in chars:
        x0, y0, x1, y1 = font.getbbox(c, anchor="ls")   # relative to the baseline
        w, h = x1 - x0, y1 - y0
        image = Image.new("L", (w, h))
        ImageDraw.Draw(image).text((-x0, -y0), c, font=font, fill=255, anchor="ls")
        head += struct.pack(">7i", ord(c), h, w, round(font.getlength(c)), -y0, x0, 0)
        bitmaps += image.tobytes()
    with open(os.path.join(here, name + ".vlw"), "wb") as out:
        out.write(struct.pack(">6i", len(chars), 11, size, 0, ascent, descent) + head + bitmaps)

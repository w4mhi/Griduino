#!/usr/bin/env python3
"""Make the smooth fonts of the PyPortal version (needs Pillow).

  python3 make_fonts.py <folder containing LiberationSans-Regular.ttf and -Bold.ttf>

Fonts: https://github.com/liberationfonts/liberation-fonts (SIL Open Font License)
Output: ../lib/PyPortalHardware/src/SmoothFonts.cpp, see SmoothDisplay.h
The sizes match Adafruit's FreeSans fonts (points at 141 dpi), so the page layouts stay the same.
"""
import os
import sys
from PIL import Image, ImageDraw, ImageFont

FONTS = [("smoothSmallest", "Regular", 9), ("smoothSmall", "Regular", 12),
         ("smoothBig", "Bold", 24), ("smoothGiant", "Regular", 36),
         ("smoothTiny", "Regular", 7)]   # for view_pyportal.h
FIRST, LAST = 0x20, 0x7E

out = ["// Made by pyportal/fonts/make_fonts.py from Liberation Sans (SIL Open Font License)",
       '#include "SmoothDisplay.h"', ""]
for name, style, points in FONTS:
    font = ImageFont.truetype(os.path.join(sys.argv[1], f"LiberationSans-{style}.ttf"), points * 141 / 72)
    ascent, descent = font.getmetrics()
    data, offsets, glyphs = bytearray(), [], []
    for code in range(FIRST, LAST + 1):
        c = chr(code)
        x0, y0, x1, y1 = font.getbbox(c, anchor="ls") if c != " " else (0, 0, 0, 0)
        x0, y0, x1, y1 = int(x0), int(y0), int(x1), int(y1)
        w, h = x1 - x0, y1 - y0
        offsets.append(len(data))
        glyphs.append(f"{{0, {w}, {h}, {round(font.getlength(c))}, {x0}, {y0}}}")
        if w and h:
            image = Image.new("L", (w, h))
            ImageDraw.Draw(image).text((-x0, -y0), c, font=font, fill=255, anchor="ls")
            pixels = [round(p / 17) for p in image.tobytes()] + [0]
            data += bytes(pixels[i] << 4 | pixels[i + 1] for i in range(0, w * h, 2))   # 4 bits per pixel
    def rows(items, n):
        return ",\n".join("    " + ", ".join(items[i:i + n]) for i in range(0, len(items), n))
    out += [f"static const uint8_t {name}Bits[] = {{\n{rows([hex(b) for b in data], 24)}}};",
            f"static const uint32_t {name}Offsets[] = {{\n{rows([str(o) for o in offsets], 16)}}};",
            f"static const GFXglyph {name}Glyphs[] = {{\n{rows(glyphs, 6)}}};",
            f"const SmoothFont {name} = {{{{nullptr, (GFXglyph *){name}Glyphs, {FIRST}, {LAST}, {ascent + descent}}},"
            f" {name}Bits, {name}Offsets}};", ""]
    print(name, len(data), "bytes")

here = os.path.dirname(os.path.abspath(__file__))
with open(os.path.join(here, "..", "lib", "PyPortalHardware", "src", "SmoothFonts.cpp"), "w") as f:
    f.write("\n".join(out))

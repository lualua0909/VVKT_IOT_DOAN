"""Sinh firmware/src/fonts.h: font tiếng Việt dạng VLW (LovyanGFX đọc được) từ file TTF.

Font gốc: Be Vietnam Pro (giấy phép OFL), tải tại https://fonts.google.com/specimen/Be+Vietnam+Pro
Cần: pip install pillow.  Chạy: python tools/make_font.py BeVietnamPro-SemiBold.ttf BeVietnamPro-Bold.ttf
"""
import pathlib, struct, sys, unicodedata
from PIL import Image, ImageDraw, ImageFont

OUT = pathlib.Path(__file__).parent.parent / "firmware/src/fonts.h"
tones = ["", "̀", "́", "̉", "̃", "̣"]
viet = {unicodedata.normalize("NFC", v + t) for v in "aăâeêioôơuưyAĂÂEÊIOÔƠUƯY" for t in tones} | set("đĐ")
CHARS = sorted(viet | {chr(c) for c in range(0x21, 0x7F)} | set("–—…“”‘’·•±°→←"))


def vlw(path, size, chars):
    font = ImageFont.truetype(path, size)
    ascent, descent = font.getmetrics()
    head, bitmaps, n = b"", b"", 0
    for ch in chars:
        x0, y0, x1, y1 = font.getbbox(ch, anchor="ls")  # so với đường chân chữ
        w, h = x1 - x0, y1 - y0
        if w <= 0 or h <= 0:
            continue
        img = Image.new("L", (w, h))
        ImageDraw.Draw(img).text((-x0, -y0), ch, font=font, fill=255, anchor="ls")
        head += struct.pack(">7i", ord(ch), h, w, round(font.getlength(ch)), -y0, x0, 0)
        bitmaps += img.tobytes()
        n += 1
    return struct.pack(">6i", n, 11, size, 0, ascent, descent) + head + bitmaps


semi, bold = sys.argv[1:3]
fonts = {"FONT_S": vlw(semi, 15, CHARS), "FONT_M": vlw(bold, 20, CHARS), "FONT_L": vlw(bold, 34, sorted("0123456789"))}
with OUT.open("w") as f:
    f.write("// Tự sinh bởi tools/make_font.py từ Be Vietnam Pro (OFL).\n#pragma once\n#include <stdint.h>\n")
    for name, data in fonts.items():
        f.write(f"static const uint8_t {name}[] = {{{','.join(map(str, data))}}};\n")
        print(name, len(data), "byte")

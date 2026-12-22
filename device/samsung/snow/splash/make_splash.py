#!/usr/bin/env python3
"""Draws the boot picture: splash.raw (XRGB8888, 1366x768, for kdgraphics) and
bootanimation.zip (the same picture with three dots underneath)."""
import io, math, os, zipfile
from PIL import Image, ImageDraw

W, H, S = 1366, 768, 3
BG, FG, DIM = (14, 22, 38), (232, 240, 255), (70, 84, 112)

def picture(lit=None):
    im = Image.new("RGB", (W * S, H * S), BG)
    d = ImageDraw.Draw(im)
    cx, cy = W * S // 2, (H // 2 - 30) * S
    def line(a, b):
        d.line([a, b], fill=FG, width=9 * S)
        for x, y in (a, b):
            r = 9 * S // 2
            d.ellipse([x - r, y - r, x + r, y + r], fill=FG)
    def at(origin, angle, length):
        return (origin[0] + length * S * math.cos(angle),
                origin[1] + length * S * math.sin(angle))
    for i in range(6):
        a = math.radians(60 * i - 90)
        line((cx, cy), at((cx, cy), a, 110))
        for pos, size in ((52, 34), (82, 22)):
            joint = at((cx, cy), a, pos)
            for side in (-1, 1):
                line(joint, at(joint, a + side * math.radians(45), size))
    if lit is not None:
        for i in range(3):
            x, y, r = cx + (i - 1) * 34 * S, cy + 190 * S, 6 * S
            d.ellipse([x - r, y - r, x + r, y + r], fill=FG if i == lit else DIM)
    return im.resize((W, H), Image.LANCZOS)

os.chdir(os.path.dirname(os.path.abspath(__file__)))
open("splash.raw", "wb").write(picture().tobytes("raw", "BGRX"))
with zipfile.ZipFile("bootanimation.zip", "w", zipfile.ZIP_STORED) as z:
    z.writestr("desc.txt", "%d %d 3\np 0 0 part0\n" % (W, H))
    for i in range(3):
        b = io.BytesIO()
        picture(i).save(b, "PNG")
        z.writestr("part0/%03d.png" % i, b.getvalue())
picture(0).save("preview.png")

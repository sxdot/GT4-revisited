#!/usr/bin/env python3
"""Regenerate Tourist Trophy R-Spec's desktop icons with Pillow and the pinned engines.

Run python3 packaging/make_icon.py after initializing both submodules.
"""
import math
import sys
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont, ImageOps

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent))
from engine.gt4r.packaging.make_icon import FONT, INSET, RADIUS, S, SS, WHITE, const, gradient, road


def lettering(art):
    font = ImageFont.truetype(FONT, int(360 * SS * 1.36))
    letters = Image.new("L", art.size)
    ImageDraw.Draw(letters).text((329 * SS, 306 * SS), "TT", font=font, fill=255, anchor="mm")
    box = letters.getbbox()
    mask = letters.crop(box)
    silver = ImageOps.colorize(Image.linear_gradient("L").resize(mask.size), "#fafbff", "#adb4c3")
    art.paste("#db161c", (box[0] + 12 * SS, box[1] + 14 * SS), mask)
    art.paste(silver, box, mask)


def draw():
    art = gradient((40, 42, 48), (7, 8, 11))
    pen = ImageDraw.Draw(art)
    # A long constant-radius turn, with the striped kerb at the inside apex.
    angles = [math.radians(-10 + 110 * i / 280) for i in range(281)]
    center = [(106 + 730 * math.sin(a), 106 + 730 * math.cos(a)) for a in angles]
    red = (215, 24, 30, 255)
    road(pen, center, const(116), const(14), const(18), WHITE,
         [(80, 200, -1)], const(36), (red, WHITE), dash_every=10, stripe=8)
    lettering(art)

    # Match the R-Spec frame with a silver rim.
    mask = Image.new("L", art.size)
    bounds = (INSET * SS, INSET * SS, (S - INSET) * SS, (S - INSET) * SS)
    ImageDraw.Draw(mask).rounded_rectangle(bounds, radius=RADIUS * SS, fill=255)
    art.putalpha(mask)
    pen.rounded_rectangle(bounds, radius=RADIUS * SS, outline="#d8dbe0", width=10 * SS)
    return art.resize((S, S), Image.Resampling.LANCZOS)


if __name__ == "__main__":
    icon = draw()
    icon.save(HERE / "icon.png")
    icon.save(HERE / "icon.ico", sizes=[(n, n) for n in (16, 32, 48, 64, 128, 256)])

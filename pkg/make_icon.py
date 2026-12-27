"""Draws pkg/sce_sys/icon0.png, the 512 x 512 tile of the home screen: the
logo of Hamachi (as gui_logo draws it, app/app/gui.c) and its name.

    python pkg/make_icon.py [FONT.ttf]

FONT defaults to pkg/fonts/Rubik-Bold.ttf.
"""
import math
import os
import sys

from PIL import Image, ImageChops, ImageDraw, ImageFilter, ImageFont

SIZE = 512
SCALE = 4  # drawn 4 times larger, then reduced: smooth edges
HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "sce_sys", "icon0.png")

# The tile: a deep blue, lighter behind the logo.
EDGE, CENTRE = (0x04, 0x1C, 0x36), (0x0D, 0x4C, 0x7C)
WHITE = (0xFF, 0xFF, 0xFF)

# The logo, measured on the icon of Hamachi for Windows, for a radius of 1:
# a thin white circle, a disc whose blue darkens along DIRECTION from its
# edge to DARK_AT, and three white dots.
LIGHT, DARK = (0x5D, 0xB9, 0xE8), (0x01, 0x83, 0xC6)
DIRECTION, DARK_AT = (0.940, 0.342), 0.46
DISC_R, DOT_R = 0.949, 0.286
DOTS = ((-0.280, -0.405), (0.493, 0.037), (-0.240, 0.432))

LOGO_R, LOGO_Y = 0.305, 0.415  # of the tile's side
NAME_SIZE, NAME_BASE = 0.112, 0.885


def blend(a, b, t):
    t = min(max(t, 0.0), 1.0)
    return tuple(round(x + (y - x) * t) for x, y in zip(a, b))


def tile(side):
    """The background, a glow centred on the logo."""
    small = 256  # a smooth gradient: drawn small, then enlarged
    img = Image.new("RGB", (small, small))
    for y in range(small):
        for x in range(small):
            d = math.hypot((x + 0.5) / small - 0.5, (y + 0.5) / small - LOGO_Y)
            img.putpixel((x, y), blend(CENTRE, EDGE, d / 0.72))
    return img.resize((side, side), Image.Resampling.BICUBIC)


def disc_mask(side, cx, cy, r):
    mask = Image.new("L", (side, side))
    ImageDraw.Draw(mask).ellipse([cx - r, cy - r, cx + r, cy + r], fill=255)
    return mask


def blue(side, cx, cy, r):
    """The blue of the disc, over the whole tile."""
    small = 512
    img = Image.new("RGB", (small, small))
    k = side / small
    for y in range(small):
        for x in range(small):
            along = (((x + 0.5) * k - cx) * DIRECTION[0] + ((y + 0.5) * k - cy) * DIRECTION[1]) / r
            img.putpixel((x, y), blend(LIGHT, DARK, (along + 1) / (DARK_AT + 1)))
    return img.resize((side, side), Image.Resampling.BICUBIC)


def main():
    font_path = sys.argv[1] if len(sys.argv) > 1 else os.path.join(HERE, "fonts", "Rubik-Bold.ttf")
    side = SIZE * SCALE
    cx, cy, r = side / 2, side * LOGO_Y, side * LOGO_R
    img = tile(side)
    shadow = disc_mask(side, cx, cy + 0.05 * r, r).filter(ImageFilter.GaussianBlur(0.09 * r))
    img.paste((0x02, 0x10, 0x20), mask=shadow.point(lambda v: v * 45 // 100))
    img.paste(WHITE, mask=disc_mask(side, cx, cy, r))
    img.paste(blue(side, cx, cy, r), mask=disc_mask(side, cx, cy, DISC_R * r))
    dots = Image.new("L", (side, side))
    for x, y in DOTS:
        dots = ImageChops.lighter(dots, disc_mask(side, cx + x * r, cy + y * r, DOT_R * r))
    img.paste(WHITE, mask=dots)
    font = ImageFont.truetype(font_path, round(side * NAME_SIZE))
    ImageDraw.Draw(img).text((cx, side * NAME_BASE), "Hamachi", font=font, fill=WHITE, anchor="ms")
    img.resize((SIZE, SIZE), Image.Resampling.LANCZOS).save(OUT, optimize=True)
    print(OUT)


if __name__ == "__main__":
    main()

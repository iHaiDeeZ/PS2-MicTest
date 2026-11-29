"""Draws docs/images/banner.png (1600x500): a glowing microphone with sound waves, and the title.
  python scripts/make-banner.py [bold font .ttf] [regular font .ttf]
Original art, drawn here; no game or console artwork."""
import math
import os
import sys

from PIL import Image, ImageDraw, ImageFilter, ImageFont

W, H = 1600, 500
HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "..", "docs", "images", "banner.png")


def font(path_list, size):
    for p in path_list:
        if p and os.path.exists(p):
            return ImageFont.truetype(p, size)
    return ImageFont.load_default(size)


bold = [sys.argv[1] if len(sys.argv) > 1 else None, "C:/Windows/Fonts/segoeuib.ttf",
        "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf"]
regular = [sys.argv[2] if len(sys.argv) > 2 else None, "C:/Windows/Fonts/segoeui.ttf",
           "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf"]

# background: deep blue to violet
img = Image.new("RGB", (W, H))
px = img.load()
for y in range(H):
    for x in range(W):
        t = x / W
        u = y / H
        r = int(12 + 30 * t + 10 * u)
        g = int(14 + 6 * t)
        b = int(38 + 50 * t - 10 * u)
        px[x, y] = (r, g, b)

# the microphone, drawn on its own layer so it can glow
cx, cy = 340, 230
layer = Image.new("RGBA", (W, H), (0, 0, 0, 0))
d = ImageDraw.Draw(layer)
cyan, violet = (90, 220, 255), (170, 120, 255)
# sound waves on both sides
for i, rad in enumerate((150, 205, 260)):
    a = 220 - i * 55
    box = (cx - rad, cy - rad, cx + rad, cy + rad)
    d.arc(box, -40, 40, fill=cyan + (a,), width=10)
    d.arc(box, 140, 220, fill=violet + (a,), width=10)
# capsule
d.rounded_rectangle((cx - 58, cy - 150, cx + 58, cy + 40), radius=58, fill=(235, 240, 255, 255))
for k in range(5):  # grille lines
    yy = cy - 110 + k * 26
    d.line((cx - 40, yy, cx + 40, yy), fill=(120, 130, 170, 255), width=4)
# holder and stand
d.arc((cx - 95, cy - 60, cx + 95, cy + 110), 0, 180, fill=(235, 240, 255, 255), width=14)
d.line((cx, cy + 110, cx, cy + 175), fill=(235, 240, 255, 255), width=14)
d.rounded_rectangle((cx - 80, cy + 170, cx + 80, cy + 190), radius=10, fill=(235, 240, 255, 255))
glow = layer.filter(ImageFilter.GaussianBlur(18))
img.paste(Image.new("RGB", (W, H), cyan), (0, 0), glow.split()[3].point(lambda v: v * 0.55))
img.paste(layer, (0, 0), layer)

# title with a gradient fill
title_font = font(bold, 150)
sub_font = font(regular, 44)
title = "Mic Test"
mask = Image.new("L", (W, H), 0)
ImageDraw.Draw(mask).text((640, 120), title, font=title_font, fill=255)
grad = Image.new("RGB", (W, H))
gp = grad.load()
for y in range(H):
    for x in range(W):
        t = min(1.0, max(0.0, (x - 640) / 700))
        gp[x, y] = (int(cyan[0] + (violet[0] - cyan[0]) * t), int(cyan[1] + (violet[1] - cyan[1]) * t),
                    int(cyan[2] + (violet[2] - cyan[2]) * t))
img.paste(grad, (0, 0), mask)
ImageDraw.Draw(img).text((646, 310), "A USB microphone tester for the PlayStation 2", font=sub_font,
                         fill=(205, 210, 235))

# a level meter under the subtitle
dm = ImageDraw.Draw(img)
for i in range(28):
    lvl = 0.5 + 0.5 * math.sin(i * 0.55)
    h = int(14 + 40 * lvl)
    x = 650 + i * 30
    col = (90, 220, 255) if i < 18 else ((255, 200, 80) if i < 24 else (255, 90, 80))
    dm.rounded_rectangle((x, 440 - h, x + 18, 440), radius=4, fill=col)

os.makedirs(os.path.dirname(OUT), exist_ok=True)
img.save(OUT)
print(OUT)

# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: CC0-1.0
#
# Usage: python3 tools/mkicon.py metadata
# Draws the app icon: a chip on a green circuit board. Original art.
import sys
from PIL import Image, ImageDraw

S = 512
out = sys.argv[1]

img = Image.new("RGBA", (S, S), (0, 0, 0, 0))
d = ImageDraw.Draw(img)
# board
d.rounded_rectangle((8, 8, S - 8, S - 8), radius=96, fill=(18, 92, 52, 255))
d.rounded_rectangle((8, 8, S - 8, S - 8), radius=96, outline=(6, 40, 22, 255), width=14)
# traces
gold = (214, 170, 60, 255)
for i in range(5):
    y = 132 + i * 62
    d.line((40, y, 150, y), fill=gold, width=12)
    d.line((S - 150, y, S - 40, y), fill=gold, width=12)
    x = 132 + i * 62
    d.line((x, 40, x, 150), fill=gold, width=12)
    d.line((x, S - 150, x, S - 40), fill=gold, width=12)
for i in range(5):
    y = 132 + i * 62
    d.ellipse((28, y - 16, 60, y + 16), fill=gold)
    d.ellipse((S - 60, y - 16, S - 28, y + 16), fill=gold)
# chip
d.rounded_rectangle((150 + 10, 150 + 12, S - 150 + 10, S - 150 + 12), radius=20, fill=(6, 40, 22, 255))
d.rounded_rectangle((150, 150, S - 150, S - 150), radius=20, fill=(40, 42, 48, 255))
d.rounded_rectangle((172, 172, S - 172, S - 172), radius=12, fill=(64, 68, 76, 255))
# a red dot: the power light
d.ellipse((S // 2 - 34, S // 2 - 34, S // 2 + 34, S // 2 + 34), fill=(210, 40, 40, 255))
d.ellipse((S // 2 - 34, S // 2 - 34, S // 2 + 34, S // 2 + 34), outline=(90, 10, 10, 255), width=8)
d.ellipse((S // 2 - 18, S // 2 - 22, S // 2, S // 2 - 6), fill=(250, 150, 150, 255))

for n in (16, 32, 64):
    img.resize((n, n), Image.LANCZOS).save(f"{out}/icon{n}.png")

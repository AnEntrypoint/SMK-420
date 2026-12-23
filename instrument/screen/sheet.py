# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 lanmower
import sys
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont

folder, font_path, across = Path(sys.argv[1]), sys.argv[2], 5
pictures = sorted(folder.glob("*.ppm"))
font = ImageFont.truetype(font_path, 17)
font.set_variation_by_axes([500])
sheet = Image.new("RGB", (across * 264 + 24, (len(pictures) + across - 1) // across * 292 + 20), (70, 70, 74))
draw = ImageDraw.Draw(sheet)
for place, path in enumerate(pictures):
    left, top = 24 + place % across * 264, 16 + place // across * 292
    sheet.paste(Image.open(path), (left, top))
    draw.text((left, top + 246), path.stem[3:].replace("-", " "), fill=(245, 245, 245), font=font)
sheet.save(folder / "sheet.png", optimize=True)

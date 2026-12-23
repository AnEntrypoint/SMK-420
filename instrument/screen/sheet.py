# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 lanmower
import sys
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont

GLASS_MM, CARD_MM = 27.72, 85.6
folder, font_path, across = Path(sys.argv[1]), sys.argv[2], 5
pictures = sorted(folder.glob("*.ppm"))


def writing(size):
    font = ImageFont.truetype(font_path, size)
    font.set_variation_by_axes([500])
    return font


def title(path):
    return path.stem[3:].replace("-", " ")


sheet = Image.new("RGB", (across * 264 + 24, (len(pictures) + across - 1) // across * 292 + 20), (70, 70, 74))
draw = ImageDraw.Draw(sheet)
for place, path in enumerate(pictures):
    left, top = 24 + place % across * 264, 16 + place // across * 292
    sheet.paste(Image.open(path), (left, top))
    draw.text((left, top + 246), title(path), fill=(245, 245, 245), font=writing(17))
sheet.save(folder / "sheet.png", optimize=True)

dots_mm = 96 / 25.4
glass, card = round(GLASS_MM * dots_mm), round(CARD_MM * dots_mm)
true = Image.new("RGB", (across * (glass + 16) + 16, (len(pictures) + across - 1) // across * (glass + 16) + 60), (0, 0, 0))
draw = ImageDraw.Draw(true)
draw.rectangle((16, 14, 16 + card, 18), fill=(245, 245, 245))
draw.text((16, 22), "true size when this line is as long as a bank card (85.6 mm)", fill=(200, 200, 200), font=writing(12))
for place, path in enumerate(pictures):
    small = Image.open(path).resize((glass, glass), Image.LANCZOS)
    true.paste(small, (16 + place % across * (glass + 16), 48 + place // across * (glass + 16)))
true.save(folder / "true-size.png", dpi=(96, 96), optimize=True)

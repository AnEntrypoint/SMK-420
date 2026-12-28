"""SPDX-License-Identifier: GPL-3.0-only
Copyright (C) 2026 lanmower"""
import sys
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont
src, out, dpi = Path(sys.argv[1]), sys.argv[2], 96
rows = {'At rest and what holds do': ['rest-empty', 'rest-loops', 'knob-bank', 'fx', 'seq'],
        'More holds': ['arp', 'note-repeat', 'scale', 'chord', 'globe'],
        'Low keys and sounds': ['para', 'chord-chosen', 'fx-freeze', 'patch-0', 'patch-4'],
        'Turning and loops': ['moved-filter', 'moment-returns', 'take', 'pad-held', 'erasing'],
        'Modes and messages': ['rest-all-modes', 'rest-station', 'rest-volume-fx', 'undo-held', 'keys-to-ko'],
        'STORE and the rest': ['store', 'store-empty', 'fader-bank', 'fader-bank-pad', 'drum-held']}
face = lambda size: ImageFont.load_default(size)
true = round(27.7 / 25.4 * dpi)
sheet = Image.new('RGB', (5 * 262 + 20, len(rows) * 322 + 200), (70, 70, 74)); d = ImageDraw.Draw(sheet); y = 14
for title, pictures in rows.items():
    d.text((14, y), title, fill='white', font=face(20)); y += 32
    for i, name in enumerate(pictures):
        x = 14 + i * 262
        sheet.paste(Image.open(next(src.glob('??-' + name + '.ppm'))), (x, y)); d.text((x, y + 244), name, fill=(220, 220, 225), font=face(15))
    y += 290
d.text((14, y), 'True size, 27.7 mm across, when shown at 96 dots an inch', fill='white', font=face(20)); y += 34
for i, name in enumerate(['rest-loops', 'knob-bank', 'fx', 'chord', 'patch-0', 'take', 'moved-filter', 'store']):
    sheet.paste(Image.open(next(src.glob('??-' + name + '.ppm'))).resize((true, true), Image.LANCZOS), (14 + i * (true + 24), y))
sheet.save(out, optimize=True)


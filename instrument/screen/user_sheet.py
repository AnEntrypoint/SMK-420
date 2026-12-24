"""SPDX-License-Identifier: GPL-3.0-only
Copyright (C) 2026 lanmower"""
import sys
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont
src, out, dpi = Path(sys.argv[1]), sys.argv[2], 96
rows = [('At rest: only the loops', [('01','five loops'),('02','nine loops'),('42','no loop yet'),('03','while recording'),('22','erasing a loop')]),
 ('The first click of a knob or fader', [('18','with the curve over the loop'),('21','PITCH'),('19','an effect: stays'),('20','goes back when let go')]),
 ('Holding a button', [('04','KNOB BANK'),('07','PARA'),('08','FX'),('41','NOTE REPEAT'),('14','GLOBE')]),
 ('Holding it longer: the low keys', [('46','PARA'),('47','FX'),('48','GLOBE'),('26','a loop pad held')]),
 ('FADER BANK: volume effects, and the drums of the kit', [('15','held'),('35','a drum pressed'),('16','with pad 2 held'),('17','tapped: on what you play'),('40','both BANK buttons: flat')]),
 ('PATCH: sounds on the pads', [('29','PSY'),('30','PSYDUB'),('31','ROOTS'),('32','DEEP'),('33','kits')]),
 ('What the print does not say', [('36','FX tapped'),('38','GLOBE tapped'),('39','> tapped'),('23','<'),('50','a warning and its cure')]),
 ('STORE', [('62','into an empty place'),('63','over an old one'),('69','no room'),('70','emptying a place'),('73','emptied')])]
face = lambda size: ImageFont.load_default(size)
true = round(27.7 / 25.4 * dpi)
sheet = Image.new('RGB', (5 * 262 + 20, len(rows) * 322 + 200), (70, 70, 74)); d = ImageDraw.Draw(sheet); y = 14
for title, pictures in rows:
    d.text((14, y), title, fill='white', font=face(20)); y += 32
    for i, (number, words) in enumerate(pictures):
        f = next(src.glob(number + '-*.ppm')); x = 14 + i * 262
        sheet.paste(Image.open(f), (x, y)); d.text((x, y + 244), words, fill=(220, 220, 225), font=face(15))
    y += 290
d.text((14, y), 'True size, 27.7 mm across, when shown at 96 dots an inch', fill='white', font=face(20)); y += 34
for i, number in enumerate(['01', '02', '18', '08', '34', '16', '29', '38']):
    sheet.paste(Image.open(next(src.glob(number + '-*.ppm'))).resize((true, true), Image.LANCZOS), (14 + i * (true + 24), y))
sheet.save(out, optimize=True)

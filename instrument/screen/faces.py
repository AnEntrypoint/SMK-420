# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 lanmower
import sys
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont

FACES = [("LABEL", 15, 640, 32, 126), ("TEXT", 20, 640, 32, 95), ("VALUE", 28, 660, 32, 95), ("HERO", 40, 660, 32, 90)]
SKIPPED_IN_HERO = set('!"$&\'(),;<=>?@*')


def face(path, name, size, weight, first, last):
    font = ImageFont.truetype(str(path), size)
    font.set_variation_by_axes([weight])
    data, glyphs = bytearray(), []
    top, foot = font.getbbox("H", anchor="ls")[1], 0
    for code in range(first, last + 1):
        letter = chr(code)
        advance = round(font.getlength(letter) * 16)
        left, up, right, down = font.getbbox(letter, anchor="ls")
        if right <= left or down <= up or (name == "HERO" and letter in SKIPPED_IN_HERO):
            glyphs.append((len(data), advance if letter == " " else 0, 0, 0, 0, 0))
            continue
        picture = Image.new("L", (right - left, down - up), 0)
        ImageDraw.Draw(picture).text((-left, -up), letter, fill=255, font=font, anchor="ls")
        glyphs.append((len(data), advance, left, up, right - left, down - up))
        held = bits = 0
        for level in picture.tobytes():
            held |= min(3, (level + 42) // 85) << bits
            bits += 2
            if bits == 8:
                data.append(held)
                held = bits = 0
        if bits:
            data.append(held)
    lines = [f"static const uint8_t {name}_DOTS[{len(data)}] = {{"]
    lines += ["    " + ",".join(map(str, data[i:i + 40])) + "," for i in range(0, len(data), 40)]
    lines += ["};", f"static const glyph_t {name}_GLYPHS[{len(glyphs)}] = {{"]
    lines += ["    " + ",".join("{%d,%d,%d,%d,%d,%d}" % g for g in glyphs[i:i + 8]) + "," for i in range(0, len(glyphs), 8)]
    lines += ["};"]
    return lines, f"    {{{name}_DOTS, {name}_GLYPHS, {first}, {last}, {-top}}},", len(data) + 8 * len(glyphs)


def main():
    source, target = Path(sys.argv[1]), Path(sys.argv[2])
    out = ["/* SPDX-License-Identifier: OFL-1.1", " * Inter Tight, Copyright 2022 The Inter Project Authors (https://github.com/rsms/inter); drawn by faces.py */",
           "#pragma once", "#include <stdint.h>",
           "typedef struct { uint16_t from, advance; int8_t left, up; uint8_t w, h; } glyph_t;",
           "typedef struct { const uint8_t *dots; const glyph_t *glyphs; uint8_t first, last, capital; } face_t;"]
    rows, total = [], 0
    for one in FACES:
        lines, row, size = face(source, *one)
        out += lines
        rows.append(row)
        total += size
    out += ["static const face_t FACES[4] = {", *rows, "};", ""]
    target.write_text("\n".join(out))
    print(total, "bytes of flash")


main()

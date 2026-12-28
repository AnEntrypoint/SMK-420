# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 lanmower
import pathlib
import sys

from PIL import Image, ImageDraw

SIDE, ACROSS, DOWN, LABEL, GAP = 240, 4, 2, 16, 6

seen = sorted(pathlib.Path(sys.argv[1]).glob("case-*.png")) or sorted(pathlib.Path(sys.argv[1]).glob("*.png"))
if not seen:
    raise SystemExit("no picture of the emulated screen")
into = pathlib.Path(sys.argv[2])
into.mkdir(parents=True, exist_ok=True)
for first in range(0, len(seen), ACROSS * DOWN):
    part = seen[first:first + ACROSS * DOWN]
    sheet = Image.new("RGB", (ACROSS * (SIDE + GAP), DOWN * (SIDE + LABEL + GAP)), (60, 60, 60))
    for at, path in enumerate(part):
        x, y = at % ACROSS * (SIDE + GAP), at // ACROSS * (SIDE + LABEL + GAP)
        ImageDraw.Draw(sheet).text((x + 2, y + 2), path.stem.removeprefix("case-"), fill=(255, 255, 0))
        sheet.paste(Image.open(path).crop((0, 0, SIDE, SIDE)), (x, y + LABEL))
    sheet.save(into / f"sheet-{first // (ACROSS * DOWN):02}.png")
print(len(seen), "screens")

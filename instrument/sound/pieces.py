# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 lanmower
import pathlib
import subprocess
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent.parent / 'listen' / 'scores'))
import rig_score

player, out = sys.argv[1], pathlib.Path(sys.argv[2])
out.mkdir(parents=True, exist_ok=True)
for score in rig_score.pieces():
    text = out / f'{score.name}.txt'
    text.write_text(score.text())
    subprocess.run([player, text, out / f'{score.name}.raw'], check=True)

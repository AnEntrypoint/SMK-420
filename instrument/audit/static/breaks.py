import json
import pathlib
import re
import subprocess
import sys

here = pathlib.Path(__file__).parent
root = here.resolve().parents[2]
tool = sys.argv[1]
missed = 0
for case in json.loads((here / "breaks.json").read_text()):
    if case["tool"] != tool:
        continue
    kept, placed = {}, True
    for name, old, new in case["edits"]:
        path = root / name
        kept.setdefault(path, path.read_text())
        text = path.read_text()
        if old not in text:
            placed = False
            break
        path.write_text(text.replace(old, new, 1))
    if placed:
        if tool == "image":
            built = subprocess.run(["bash", "instrument/ci/build.sh", "/tmp/broken"], cwd=root, capture_output=True, text=True)
            said = built.stdout + built.stderr
            if not built.returncode:
                (root / "build/symbols.txt").write_text(pathlib.Path("/tmp/broken/symbols.txt").read_text())
                said = subprocess.run([sys.executable, str(here / "image.py"), "build"], cwd=root, capture_output=True, text=True).stdout
                said = "\n".join(l for l in said.splitlines() if l.startswith("FAULT"))
        else:
            said = subprocess.run(["bash", str(here / "lint.sh"), str(root), "/tmp/lint"], cwd=root, capture_output=True, text=True).stdout
            said = "\n".join(l for l in said.splitlines() if "instrument/sound/fast.h" in l)
    for path, text in kept.items():
        path.write_text(text)
    red = placed and re.search(case["says"], said)
    missed += not red
    print("caught" if red else "NOT CAUGHT" if placed else "NO PLACE", "|", case["what"], "|", (next((l for l in said.splitlines() if re.search(case["says"], l)), "") if red else said[-600:] if placed else "")[:260], flush=True)
sys.exit(missed > 0)

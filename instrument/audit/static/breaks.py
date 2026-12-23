import json
import pathlib
import re
import shutil
import subprocess
import sys

here = pathlib.Path(__file__).parent
root = here.resolve().parents[2]
tool, work = sys.argv[1], pathlib.Path(sys.argv[2]).resolve()
if len(sys.argv) > 3:
    tree = work / "tree"
    shutil.rmtree(tree, ignore_errors=True)
    for part in ("instrument", "firmware", "tools", "build/gen"):
        if (root / part).exists():
            shutil.copytree(root / part, tree / part, ignore=shutil.ignore_patterns("target", "web", "__pycache__"))
    root = tree
    here = root / "instrument/audit/static"
work.mkdir(parents=True, exist_ok=True)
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
            built = subprocess.run(["bash", "instrument/ci/build.sh", str(work / "broken")], cwd=root, capture_output=True, text=True)
            said = built.stdout + built.stderr
            if not built.returncode:
                (root / "build/symbols.txt").write_text((work / "broken/symbols.txt").read_text())
                said = subprocess.run([sys.executable, str(here / "image.py"), "build"], cwd=root, capture_output=True, text=True).stdout
                said = "\n".join(l for l in said.splitlines() if l.startswith("FAULT"))
        else:
            said = subprocess.run(["bash", str(here / "lint.sh"), str(root), str(work / "lint")], cwd=root, capture_output=True, text=True).stdout
            said = "\n".join(l for l in said.splitlines() if re.search(r"instrument/sound/(fast.h|target.c)", l))
    for path, text in kept.items():
        path.write_text(text)
    red = placed and re.search(case["says"], said)
    missed += not red
    print("caught" if red else "NOT CAUGHT" if placed else "NO PLACE", "|", case["what"], "|", (next((l for l in said.splitlines() if re.search(case["says"], l)), "") if red else " / ".join([l for l in said.splitlines() if re.search(r"rror|FAULT stack|refused", l)][-4:] or said.splitlines()[-2:]) if placed else "")[:700], flush=True)
sys.exit(missed > 0)

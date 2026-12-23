import json
import os
import pathlib
import re
import shutil
import subprocess
import sys

here = pathlib.Path(__file__).resolve().parent
root = here.parents[2]
tool, work = sys.argv[1], pathlib.Path(sys.argv[2]).resolve()
if len(sys.argv) > 3:
    tree = work / "tree"
    shutil.rmtree(tree, ignore_errors=True)
    for part in ("instrument", "firmware", "tools"):
        if (root / part).exists():
            shutil.copytree(root / part, tree / part, ignore=shutil.ignore_patterns("target", "web", "__pycache__"))
    root = tree
    here = root / "instrument/audit/static"
work.mkdir(parents=True, exist_ok=True)
missed = 0


def under(name, said):
    part, kept = "", []
    for line in said.splitlines():
        if line.startswith("== "):
            part = line[3:].split(":")[0]
        elif part == name:
            kept.append(line)
    return "\n".join(kept)


def measured():
    crate = here / "measure"
    made = subprocess.run(["cargo", "build", "--release", "-q", "--manifest-path", str(crate / "Cargo.toml")], capture_output=True, text=True)
    if made.returncode:
        return made.stderr
    target = pathlib.Path(os.environ.get("CARGO_TARGET_DIR", crate / "target"))
    ran = subprocess.run([str(target / "release/measure"), str(work / "broken/package.fwsc"), str(work / "broken"), str(root / "build/stacks.txt")], cwd=work, capture_output=True, text=True)
    return ran.stdout + ran.stderr


def build():
    built = subprocess.run(["bash", "instrument/ci/build.sh", str(work / "broken")], cwd=root, capture_output=True, text=True)
    said = built.stdout + built.stderr
    if built.returncode:
        return False, said
    (root / "build/symbols.txt").write_text((work / "broken/symbols.txt").read_text())
    said = subprocess.run([sys.executable, str(here / "image.py"), "build"], cwd=root, capture_output=True, text=True).stdout
    return True, "\n".join(l for l in said.splitlines() if l.startswith("FAULT"))


def figure(says, said):
    found = re.search(says, said)
    return float(found[1]) if found else None


whole = None
for case in json.loads((here / "breaks.json").read_text()):
    if case["tool"] != tool and (case["tool"], tool) != ("measure", "image"):
        continue
    if "rise" in case and whole is None:
        done, whole = build()
        whole = measured() if done else whole
        print("== unbroken", *(l.strip() for l in whole.splitlines() if re.search(r"rror|^  (ok|FAIL)", l)), sep="\n", flush=True)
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
            done, said = build()
            if done and case["tool"] == "measure":
                said = measured()
        else:
            said = subprocess.run(["bash", str(here / "lint.sh"), str(root), str(work / "lint")], cwd=root, capture_output=True, text=True).stdout
            said = under(case["by"], said) if "by" in case else said
            said = "\n".join(l for l in said.splitlines() if re.search(r"instrument/sound/(fast.h|target.c)", l))
    for path, text in kept.items():
        path.write_text(text)
    red = placed and re.search(case["says"], said)
    if red and "rise" in case:
        before, after = figure(case["says"].replace("FAIL ", ""), whole), figure(case["says"], said)
        print(f"{case['what']}: {before} us unbroken, {after} us broken", flush=True)
        red = before is not None and after - before >= case["rise"]
    missed += not red
    print("caught" if red else "NOT CAUGHT" if placed else "NO PLACE", "|", case["what"], "|", (next((l for l in said.splitlines() if re.search(case["says"], l)), "") if red else " / ".join([l for l in said.splitlines() if re.search(r"rror|FAULT stack|refused|FAIL", l)][-4:] or said.splitlines()[-2:]) if placed else "")[:700], flush=True)
sys.exit(missed > 0)

import collections, concurrent.futures, json, os, pathlib, re, shutil, subprocess, sys, tempfile

root = pathlib.Path(__file__).resolve().parents[3]
here = "instrument/audit/parsers/"
package, other = (p if p == "-" else str(pathlib.Path(p).resolve()) for p in sys.argv[1:3])
breaks = json.loads((root / here / "upstream_breaks.json").read_text())
sys.path.insert(0, str(root / "tests"))
import ble_tests

shells = re.findall(r"^one (\S+)", (root / here / "upstream.sh").read_text(), re.M)
radio = [name for name, _, _ in ble_tests.cases(["classic"])]
RADIO = "import sys; sys.path.insert(0, 'tests'); import ble_tests as b; b.OUT.mkdir(parents=True, exist_ok=True); r = [(n, rc, (b.OUT / l.stem).exists(), l.read_text(errors='replace')[-3000:]) for n, rc, l in (b.run(c) for c in enumerate(b.cases(['classic'])) if c[1][0] == sys.argv[1])]; import json; print(json.dumps(r))"


def tree_of(folder):
    tree = pathlib.Path(folder)
    for part in ("firmware", "instrument", "tests", "tools"):
        shutil.copytree(root / part, tree / part, ignore=shutil.ignore_patterns("target", "*.png", "web"))
    return tree


def why(text):
    found = re.search(r".*Assertion.*|.*\bFAIL\b.*|.*AddressSanitizer: \S+.*|.*runtime error: .*", text)
    return " ".join(found.group(0).split())[:170] if found else text.strip()[-170:].replace("\n", " ")


def look(tree, test):
    if test in radio:
        done = subprocess.run([sys.executable, "-c", RADIO, test], cwd=tree, capture_output=True, text=True, timeout=420, env={**os.environ, "CC": "gcc"})
        if done.returncode:
            return [("broken", done.stderr[-400:])]
        return [("red" if code else "green", text) if built else ("no build", text) for _, code, built, text in json.loads(done.stdout)]
    if test == "radio_replay":
        done = subprocess.run([sys.executable, "tests/ble_rf_replay_test.py"], cwd=tree, capture_output=True, text=True, timeout=420)
        text = done.stdout + done.stderr
        built = "Assertion" in text or not done.returncode
        return [("red" if done.returncode else "green", text) if built else ("no build", text)]
    done = subprocess.run(["bash", here + "upstream.sh", package, other], cwd=tree, capture_output=True, text=True, timeout=420, env={**os.environ, "ONLY": test})
    text = done.stdout + done.stderr
    word = "green" if re.search(rf"^green +{test}\b", text, re.M) else "red" if re.search(rf"^RED +{test}\b", text, re.M) else "no build"
    return [(word, text)]


def looked(tree, test):
    try:
        return look(tree, test)
    except subprocess.TimeoutExpired:
        return [("red", "never ended")]


def whole(test):
    with tempfile.TemporaryDirectory() as folder:
        return test, looked(tree_of(folder), test)


def broken(entry):
    with tempfile.TemporaryDirectory() as folder:
        tree = tree_of(folder)
        for name, old, new in entry["edits"]:
            text = (tree / name).read_text()
            if text.count(old) != 1:
                return entry, [("not one place", f"{name}: {old}")]
            (tree / name).write_text(text.replace(old, new))
        return entry, looked(tree, entry["test"])


tests = [*shells, *dict.fromkeys(radio), "radio_replay"]
if package == "-":
    print("NOT RUN update, loader: no package here")
    tests = [t for t in tests if t not in ("update", "loader")]
    breaks = [b for b in breaks if b["test"] not in ("update", "loader")]
failed = False
for test in tests:
    if test not in {b["test"] for b in breaks}:
        print("NO BREAK FOR", test)
        failed = True
for test in {b["test"] for b in breaks} - set(tests):
    print("GONE, but it has a break:", test)
    failed = True
caught = collections.Counter()
with concurrent.futures.ThreadPoolExecutor(int(os.environ.get("AUDIT_JOBS", "4"))) as pool:
    sound = {}
    for test, seen in pool.map(whole, tests):
        sound[test] = bool(seen) and all(word == "green" for word, _ in seen)
        print("whole ", "green" if sound[test] else "NOT GREEN", test, f"{len(seen)} builds", "" if sound[test] else "; ".join(f"{w}: {why(t)}" for w, t in seen), flush=True)
        failed |= not sound[test]
    for entry, seen in pool.map(broken, breaks):
        red = sound.get(entry["test"], False) and bool(seen) and all(word == "red" for word, _ in seen)
        caught[entry["test"]] += red
        print("caught" if red else "NOT CAUGHT", entry["test"], "|", entry["what"], "|", f"{sum(w == 'red' for w, _ in seen)} of {len(seen)} builds red", "|", why(next((t for w, t in seen if w != "red"), seen[0][1] if seen else "")), flush=True)
        failed |= entry["must"] and not red
for test in tests:
    if not caught[test]:
        print("NEVER SEEN RED:", test)
        failed = True
sys.exit(failed)

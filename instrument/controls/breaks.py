import concurrent.futures, pathlib, subprocess, sys, tempfile, time

here = pathlib.Path(sys.argv[1])
tree = {(part, f.name): f.read_text() for part in ("controls", "sound", "screen") for f in (here.resolve().parent / part).glob("*.[ch]")}
recorded = here.resolve().parent / "screen" / "messages.txt"


def given(folder):
    if recorded.exists():
        (pathlib.Path(folder) / recorded.name).write_text(recorded.read_text())


def caught(line):
    source, test, old, new = (part.replace("\\n", "\n").replace("\\p", "|") for part in line.split("|", 3))
    with tempfile.TemporaryDirectory() as folder:
        for part in ("controls", "sound", "screen"):
            (pathlib.Path(folder) / part).mkdir()
        for (part, name), text in tree.items():
            (pathlib.Path(folder) / part / name).write_text(text)
        broken = pathlib.Path(folder) / here.resolve().name / source
        text = broken.read_text()
        if text.count(old) != 1:
            return "NOT ONE PLACE", source, old
        broken.write_text(text.replace(old, new))
        binary = folder + "/run"
        given(folder)
        built = subprocess.run(["gcc", "-std=gnu11", "-O2", "-w", "-fsanitize=address,undefined", "-fno-sanitize-recover=all", "-o", binary, folder + f"/{here.resolve().name}/" + test, "-lm"], capture_output=True)
        if built.returncode:
            return "DOES NOT BUILD", source, old
        try:
            code = subprocess.run([binary], cwd=folder, capture_output=True, timeout=max(240, 3 * took[test])).returncode
        except subprocess.TimeoutExpired:
            return "caught, never ended", source, old
    return "caught" if code else "NOT CAUGHT", source, old


said = sys.argv[2] if len(sys.argv) > 2 else "0/1"
lines = (here / "breaks.txt").read_text().splitlines()
part, parts = map(int, said.split("/")) if "/" in said else (0, 1)
lines = lines[part::parts] if "/" in said else [line for line in lines if any(line.startswith(word) for word in said.split(","))] if not said.isdigit() else lines[-int(said):]
missed = 0


took = {}


def sound(test):
    with tempfile.TemporaryDirectory() as folder:
        binary = folder + "/run"
        given(folder)
        built = subprocess.run(["gcc", "-std=gnu11", "-O2", "-w", "-fsanitize=address,undefined", "-fno-sanitize-recover=all", "-o", binary, str(here.resolve() / test), "-lm"])
        began = time.monotonic()
        good = not built.returncode and not subprocess.run([binary], cwd=folder, stdout=subprocess.DEVNULL, timeout=900).returncode
        took[test] = time.monotonic() - began
        return test, good


with concurrent.futures.ThreadPoolExecutor(4) as pool:
    red = {test for test, good in pool.map(sound, sorted({line.split("|")[1] for line in lines})) if not good}
for test in sorted(red):
    print("RED WITHOUT A BREAK, proves nothing", test, flush=True)
missed += len(red)
lines = [line for line in lines if line.split("|")[1] not in red]
with concurrent.futures.ThreadPoolExecutor(4) as pool:
    for verdict, source, old in pool.map(caught, lines):
        print(verdict, source, repr(old[:70]), flush=True)
        missed += not verdict.startswith("caught")
sys.exit(missed > 0)

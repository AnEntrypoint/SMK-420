import concurrent.futures, pathlib, subprocess, sys, tempfile

here = pathlib.Path(sys.argv[1])


def caught(line):
    source, test, old, new = (part.replace("\\n", "\n") for part in line.split("|", 3))
    with tempfile.TemporaryDirectory() as folder:
        for part in ("controls", "sound", "screen"):
            (pathlib.Path(folder) / part).mkdir()
            for f in (here.resolve().parent / part).glob("*.[ch]"):
                (pathlib.Path(folder) / part / f.name).write_text(f.read_text())
        broken = pathlib.Path(folder) / "controls" / source
        text = broken.read_text()
        if text.count(old) != 1:
            return "NOT ONE PLACE", source, old
        broken.write_text(text.replace(old, new))
        binary = folder + "/run"
        subprocess.run(["gcc", "-std=gnu11", "-O2", "-w", "-fsanitize=address,undefined", "-fno-sanitize-recover=all", "-o", binary, folder + "/controls/" + test], check=True)
        try:
            code = subprocess.run([binary], capture_output=True, timeout=240).returncode
        except subprocess.TimeoutExpired:
            return "caught, never ended", source, old
    return "caught" if code else "NOT CAUGHT", source, old


with concurrent.futures.ThreadPoolExecutor(4) as pool:
    results = list(pool.map(caught, (here / "breaks.txt").read_text().splitlines()))
for verdict, source, old in results:
    print(verdict, source, repr(old[:70]))
sys.exit(any(not verdict.startswith("caught") for verdict, _, _ in results))

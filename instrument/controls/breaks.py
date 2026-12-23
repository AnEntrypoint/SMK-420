import pathlib, subprocess, sys, tempfile

here = pathlib.Path(sys.argv[1])
missed = 0
for line in (here / "breaks.txt").read_text().splitlines():
    source, test, old, new = (part.replace("\\n", "\n") for part in line.split("|", 3))
    with tempfile.TemporaryDirectory() as folder:
        for f in here.glob("*.[ch]"):
            (pathlib.Path(folder) / f.name).write_text(f.read_text())
        broken = pathlib.Path(folder) / source
        text = broken.read_text()
        if text.count(old) != 1:
            print("NOT ONE PLACE:", source, old)
            missed += 1
            continue
        broken.write_text(text.replace(old, new))
        binary = folder + "/run"
        subprocess.run(["gcc", "-std=gnu11", "-O2", "-w", "-fsanitize=address,undefined", "-fno-sanitize-recover=all", "-o", binary, folder + "/" + test], check=True)
        try:
            caught = subprocess.run([binary], capture_output=True, timeout=600).returncode != 0
        except subprocess.TimeoutExpired:
            caught = True
    print("caught" if caught else "NOT CAUGHT", source, repr(old[:70]))
    missed += not caught
sys.exit(missed > 0)

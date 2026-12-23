import concurrent.futures, pathlib, re, shutil, subprocess, sys, tempfile

root = pathlib.Path(__file__).resolve().parents[3]
here = "instrument/audit/parsers/"
seconds = int(sys.argv[2]) if len(sys.argv) > 2 else 60
only = sys.argv[3].split(",") if len(sys.argv) > 3 else None
FUZZ = "clang -std=gnu11 -g -O1 -w -fsanitize=fuzzer,address,undefined -fno-sanitize-recover=all -fno-sanitize=pointer-overflow "
ASAN = "clang -std=gnu11 -g -O2 -w -fsanitize=address,undefined -fno-sanitize-recover=all "
BLE = "-DBLE_LINKS=2 -DBLE_CENTRAL=1 -Itests -Ifirmware/src "
INCLUDE = "-Ifirmware/hal -Ifirmware/src "
FUZZERS = {
    "loops_model": "", "loops_shift": "",
    "fuzz_usb": "-Itests -DBOARD_SMK37=1 " + INCLUDE,
    "fuzz_ota": INCLUDE, "fuzz_ble": BLE,
}
PLAIN = {"two_cores": "clang -std=gnu11 -g -O1 -w -fsanitize=thread " + INCLUDE, "ring_overflow": ASAN + INCLUDE}
PROOFS = {"proof_shift": 4, "proof_length": 12, "proof_ring": 5, "proof_pulse": 4, "proof_apart": 3, "proof_scale": 14, "proof_chord": 8}
KEPT = pathlib.Path("/tmp/audit-corpus")


def prepare(tree):
    text = (tree / "tests/usb_audio_driver_test.c").read_text()
    assert text.count("#define MELODEE_OTA 0") == 1
    (tree / "tests/gen_usb.c").write_text(text.replace("#define MELODEE_OTA 0", "#define MELODEE_OTA 1"))


def shell(command, tree, limit):
    try:
        done = subprocess.run(command, shell=True, cwd=tree, capture_output=True, text=True, timeout=limit, errors="replace")
        return done.returncode, done.stdout + done.stderr
    except subprocess.TimeoutExpired as late:
        return 124, "never ended " + str(late.stdout)[-500:]


def check(name, tree, first):
    if name in PROOFS:
        code, text = shell(f"cbmc --function {name} --unwind {PROOFS[name]} --unwinding-assertions --bounds-check --pointer-check --div-by-zero-check --signed-overflow-check --undefined-shift-check --slice-formula {here}proofs.c", tree, 900)
        return code, "\n".join(l for l in text.splitlines() if "FAILURE" in l or "VERIFICATION" in l or "error" in l.lower())[-3000:]
    binary = f"{tree}/{name}.run"
    if name in PLAIN:
        code, text = shell(f"{PLAIN[name]} -o {binary} {here}{name}.c -lm -lpthread", tree, 300)
        return (2, "DOES NOT BUILD\n" + text[-3000:]) if code else shell(binary, tree, 600)
    code, text = shell(f"{FUZZ}{FUZZERS[name]} -o {binary} {here}{name}.c -lm", tree, 300)
    if code:
        return 2, "DOES NOT BUILD\n" + text[-3000:]
    corpus = KEPT / name
    corpus.mkdir(parents=True, exist_ok=True)
    where = corpus if first else tree / "corpus"
    if not first:
        shutil.copytree(corpus, where)
    code, text = shell(f"{binary} -max_total_time={seconds} -max_len=1500 -len_control=20 -timeout=20 -rss_limit_mb=4000 -print_final_stats=1 -artifact_prefix={tree}/ {where}", tree, seconds + 300)
    for crash in tree.glob("*-[0-9a-f]*"):
        if crash.is_file() and re.match("(crash|timeout|oom|leak)-", crash.name):
            small, _ = shell(f"{binary} -minimize_crash=1 -max_total_time=30 -exact_artifact_path={tree}/small {crash}", tree, 90)
            best = tree / "small"
            text += "\nINPUT " + (best if best.exists() else crash).read_bytes().hex()
    return code, text[-6000:] if code else "\n".join(text.splitlines()[-12:])


def tree_copy(folder):
    tree = pathlib.Path(folder)
    for part in ("firmware", "instrument", "tests"):
        shutil.copytree(root / part, tree / part, ignore=shutil.ignore_patterns("target", "*.png", "fixtures"))
    return tree


def broken(line):
    name, source, old, new = (part.replace("\\n", "\n") for part in line.split("|", 2)[:2] + split_change(line))
    with tempfile.TemporaryDirectory() as folder:
        tree = tree_copy(folder)
        text = (tree / source).read_text()
        if text.count(old) != 1:
            return "NOT ONE PLACE", name, old
        (tree / source).write_text(text.replace(old, new))
        prepare(tree)
        code, text = check(name, tree, False)
        if "DOES NOT BUILD" in text or "error:" in text and name in PROOFS:
            return "DOES NOT BUILD", name, old + text[-600:]
        reason = re.search(r"\b(MODEL|SHIFT|USB|OTA|BLE): .*|runtime error: .*|ERROR: AddressSanitizer: \S+|WARNING: ThreadSanitizer: .*|.*FAILURE", text)
        return ("caught" if code else "NOT CAUGHT"), name, old[:60].replace("\n", " ") + "  ->  " + (reason.group(0)[:110] if reason else f"exit {code}")


def split_change(line):
    rest = line.split("|", 2)[2]
    middle = [m.start() for m in re.finditer(r"(?<!\|)\|(?!\|)", rest)]
    if len(middle) != 1:
        raise SystemExit("cannot split " + line)
    return [rest[:middle[0]], rest[middle[0] + 1:]]


names = [n for n in [*FUZZERS, *PLAIN, *PROOFS] if not only or n in only]
failed = False


def separate(tree, name):
    apart = tree / ("for_" + name)
    apart.mkdir()
    for part in ("firmware", "instrument", "tests"):
        (apart / part).symlink_to(tree / part)
    return apart


if sys.argv[1] == "checks":
    with tempfile.TemporaryDirectory() as folder:
        tree = tree_copy(folder)
        prepare(tree)
        with concurrent.futures.ThreadPoolExecutor(4) as pool:
            for name, (code, text) in zip(names, pool.map(lambda n: check(n, tree if n not in FUZZERS else separate(tree, n), True), names)):
                print(f"== {name}: {'RED' if code else 'green'}\n{text}", flush=True)
                failed |= code != 0
else:
    lines = [l for l in (root / here / "breaks.txt").read_text().splitlines() if l.split("|")[0] in names]
    with concurrent.futures.ThreadPoolExecutor(4) as pool:
        for verdict, name, what in pool.map(broken, lines):
            print(verdict, name, what, flush=True)
            failed |= verdict != "caught"
sys.exit(failed)

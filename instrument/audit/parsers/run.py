import concurrent.futures, os, pathlib, random, re, shutil, subprocess, sys, tempfile

root = pathlib.Path(__file__).resolve().parents[3]
here = "instrument/audit/parsers/"
seconds = int(sys.argv[2]) if len(sys.argv) > 2 else 60
only = sys.argv[3].split(",") if len(sys.argv) > 3 else None
GUIDED = shutil.which("clang") is not None
CC = "clang" if GUIDED else "gcc"
DRIVER = "" if GUIDED else here + "drive.c "
FUZZ = CC + " -std=gnu11 -g -O1 -w -fsanitize=" + ("fuzzer," if GUIDED else "") + "address,undefined -fno-sanitize-recover=all -fno-sanitize=pointer-overflow "
ASAN = CC + " -std=gnu11 -g -O2 -w -fsanitize=address,undefined -fno-sanitize-recover=all "
BLE = "-DBLE_LINKS=2 -DBLE_CENTRAL=1 -Itests -Ifirmware/src "
INCLUDE = "-Ifirmware/hal -Ifirmware/src "
FUZZERS = {
    "loops_model": "", "loops_shift": "", "loops_once": "", "loops_once_over": "",
    "fuzz_ways": "", "fuzz_store": "", "fuzz_store_legal": "", "fuzz_store_past": "", "fuzz_store_legal_past": "", "fuzz_store_hands": "", "fuzz_store_hands_past": "", "fuzz_store_whole": "", "fuzz_store_field": "", "fuzz_store_field_hands": "", "fuzz_moves": "", "fuzz_moves_past": "", "fuzz_held": "", "fuzz_held_past": "", "fuzz_link": "", "fuzz_link_past": "", "fuzz_link_voice": "",
    "fuzz_usb": "-Itests -DBOARD_SMK37=1 " + INCLUDE,
    "fuzz_ota": INCLUDE, "fuzz_ble": BLE, "fuzz_inputs": "-DBLE_LINKS=2 -Itests -Itests/ble_fake " + INCLUDE,
}
PLAIN = {"usb_lost": ASAN + "-Itests -DBOARD_SMK37=1 " + INCLUDE, "two_cores": CC + " -std=gnu11 -g -O1 -w -fsanitize=thread " + INCLUDE, "ring_overflow": ASAN + INCLUDE, "pulse_range": ASAN, "again_full": ASAN, "phrase_model": ASAN, "load_hands": ASAN, "load_moves": ASAN, "load_moves_32": "gcc -m32 -std=gnu11 -g -O1 -w -fsanitize=address,undefined -fno-sanitize-recover=all ", "counts": ASAN, "held_flat": ASAN, "round_stored": ASAN, "setups": ASAN, "setups_open": ASAN, "thrown": ASAN, "together": ASAN, "repaired": ASAN, "by_hand": ASAN, "let_go": ASAN, "no_room": ASAN, "coming": ASAN, "sleeping": ASAN, "all_off": ASAN + INCLUDE, "ble_burst": ASAN + "-DBLE_LINKS=2 -Itests -Itests/ble_fake " + INCLUDE, "undo_held": ASAN, "bad_key": ASAN, "flat_stored": ASAN, "early": ASAN, "stop_undo": ASAN, "held_speed": ASAN, "held_stop": ASAN, "voice_orders": ASAN, "flood": CC + " -std=gnu11 -O2 -w "}
PROOFS = {"proof_shift": 4, "proof_length": 12, "proof_ring": 5, "proof_pulse": 4, "proof_apart": 3, "proof_scale": 14, "proof_chord": 8}
FAULTS = re.findall(r'^    apart\("([^"]+)"', (root / here / "faults.c").read_text(), re.M)
STARTS = 60
RED_TODAY = ["usb_lost", "fuzz_store", "fuzz_moves", "fuzz_store_legal", "fuzz_store_hands", "fuzz_held", "round_stored", "stop_undo", "setups_open", "thrown", "undo_held", "by_hand", "fuzz_store_whole", "flat_stored", "flood"]
NO_START = r"ThreadSanitizer: (CHECK failed: tsan_platform_linux|unexpected memory mapping)"
KEPT = pathlib.Path(os.environ.get("AUDIT_CORPUS", "/tmp/audit-corpus"))
AT_COMMIT = os.environ.get("AUDIT_COMMIT")
AT_ONCE = int(os.environ.get("AUDIT_JOBS", "1"))


def prepare(tree):
    text = (tree / "tests/usb_audio_driver_test.c").read_text()
    assert text.count("#define MELODEE_OTA 0") == 1
    as_one_core_sees_the_other(tree)
    found = re.findall(r"^static void links_lost\(void\)\n\{\n.*?^\}\n", (tree / "firmware/src/instrument.c").read_text(), re.M | re.S)
    assert len(found) == 1
    (tree / "tests/gen_links.h").write_text(found[0])
    (tree / "tests/gen_usb.c").write_text(text.replace("#define MELODEE_OTA 0", "#define MELODEE_OTA 1"))
    peer = (tree / "tests/ble_stack_test.c").read_text()
    def part(begin, end):
        assert peer.count(begin) == 1 and peer.count(end) == 1
        return peer[peer.index(begin):peer.index(end)]
    fake = part("/* ------------------------------------------------------------------------------------- the fake driver */", "/* ------------------------------------------------------------------------------------------ the firmware */")
    central = part("/* ------------------------------------------------------------------------------------- the central */", "/* a control PDU op among")
    meet = part("static const uint8_t ADDR[6]", "static void test_advertising(void)")
    (tree / "tests/gen_ble_peer.h").write_text(fake.replace("void ble_app_central_keys(const struct ble_keys *k) { (void)k; }\n", "") + central + meet)


def as_one_core_sees_the_other(tree):
    source = tree / "firmware/src/instrument.c"
    text = source.read_text()
    for plain, whole in (("#define SND_LOAD(at) (*(at))", "#define SND_LOAD(at) __atomic_load_n(at, __ATOMIC_ACQUIRE)"), ("#define SND_STORE(at, value) (*(at) = (value))", "#define SND_STORE(at, value) __atomic_store_n(at, value, __ATOMIC_RELEASE)")):
        text = text.replace(plain, whole)
    source.write_text(text)


def shell(command, tree, limit):
    try:
        done = subprocess.run(command, shell=True, cwd=tree, capture_output=True, text=True, timeout=limit, errors="replace")
        return done.returncode, done.stdout + done.stderr
    except subprocess.TimeoutExpired as late:
        return 124, "never ended " + str(late.stdout)[-500:]


def newer(tree):
    return " -DLOOP_HELD " if "loop_unheld" in (tree / "instrument/controls/loops.h").read_text() else " "


def check(name, tree, first):
    if name in PROOFS:
        code, text = shell(f"cbmc --function {name} --unwind {PROOFS[name]} --unwinding-assertions --bounds-check --pointer-check --div-by-zero-check --signed-overflow-check --undefined-shift-check --slice-formula {here}proofs.c", tree, 900)
        return code, "\n".join(l for l in text.splitlines() if "FAILURE" in l or "VERIFICATION" in l or "error" in l.lower())[-3000:]
    binary = f"{tree}/{name}.run"
    if name in FAULTS:
        pedal = "" if "static void pedal_turn(" in (tree / "firmware/src/instrument.c").read_text() else "-DNO_PEDAL "
        code, text = shell(f"{ASAN}{INCLUDE}{pedal}-o {binary} {here}faults.c -lm -lpthread", tree, 300)
        return (2, "DOES NOT BUILD\n" + text[-3000:]) if code else shell(f"{binary} {name}", tree, 300)
    if name in PLAIN:
        code, text = shell(f"{PLAIN[name]} -o {binary} {here}{name}.c -lm -lpthread", tree, 300)
        if code:
            return 2, "DOES NOT BUILD\n" + text[-3000:]
        for _ in range(STARTS):
            code, text = shell(binary, tree, 600)
            if not re.search(NO_START, text):
                break
        return code, text
    code, text = shell(f"{FUZZ}{FUZZERS[name]}{newer(tree)}-o {binary} {here}{name}.c {DRIVER}-lm", tree, 300)
    if code:
        return 2, "DOES NOT BUILD\n" + text[-3000:]
    if not GUIDED:
        code, text = shell(f"{binary} {seconds} {tree}/found", tree, seconds + 60)
        if (tree / "found").exists():
            text += "\nINPUT " + (tree / "found").read_bytes().hex()
        return code, text[-6000:]
    corpus = KEPT / name
    corpus.mkdir(parents=True, exist_ok=True)
    for number, line in enumerate((root / here / "found.txt").read_text().splitlines()):
        fuzzer, given, _ = line.split("|", 2)
        if fuzzer == name:
            (corpus / f"found{number}").write_bytes(bytes.fromhex(given))
    if name.startswith(("fuzz_store", "fuzz_link", "fuzz_held", "fuzz_moves")):
        for seed in range(24):
            (corpus / f"seed{seed}").write_bytes(random.Random(seed).randbytes(60 * (seed + 1)))
    where = corpus if first else tree / "corpus"
    if not first:
        shutil.copytree(corpus, where)
    code, text = shell(f"{binary} -max_total_time={seconds} -max_len=1500 -len_control=20 -timeout=20 -rss_limit_mb=4000 -print_final_stats=1 -artifact_prefix={tree}/ {where}", tree, seconds + 300)
    for crash in tree.glob("*-[0-9a-f]*"):
        if crash.is_file() and re.match("(crash|timeout|oom|leak)-", crash.name):
            small, _ = shell(f"{binary} -minimize_crash=1 -max_total_time=30 -exact_artifact_path={tree}/small {crash}", tree, 90)
            best = tree / "small"
            shutil.copy(best if best.exists() else crash, tree / "found")
            text = text[-5000:] + "\nINPUT " + (tree / "found").read_bytes().hex()
            if name.startswith(("fuzz_link", "fuzz_store", "fuzz_held", "fuzz_moves", "loops_model")):
                text += "\nTALKS\n" + shell(f"AUDIT_TALKS=1 {binary} {tree}/found", tree, 60)[1][-3500:]
    return code, text[-9000:] if code else "\n".join(text.splitlines()[-12:])


def tree_copy(folder):
    tree = pathlib.Path(folder)
    if AT_COMMIT:
        packed = subprocess.run(["git", "archive", AT_COMMIT, "firmware", "instrument", "tests"], cwd=root, capture_output=True, check=True).stdout
        subprocess.run(["tar", "-x", "-C", str(tree)], input=packed, check=True)
        shutil.rmtree(tree / here)
        shutil.copytree(root / here, tree / here)
        return tree
    for part in ("firmware", "instrument", "tests"):
        shutil.copytree(root / part, tree / part, ignore=shutil.ignore_patterns("target", "*.png", "fixtures"))
    return tree


def whole_is_green(name, tree):
    if name not in FUZZERS:
        return check(name, tree, False)[0] == 0
    if not (tree / "found").exists():
        return False
    code, _ = shell(f"{FUZZ}{FUZZERS[name]}{newer(tree)}-o {tree}/whole.run {here}{name}.c {DRIVER}-lm", tree, 300)
    return code == 0 and shell(f"{tree}/whole.run " + ("-timeout=20 " if GUIDED else "0 ") + f"{tree}/found", tree, 60)[0] == 0


def broken(line):
    name, source, old, new = (part.replace("\\n", "\n") for part in line.split("|", 2)[:2] + split_change(line))
    with tempfile.TemporaryDirectory() as folder:
        tree = tree_copy(folder)
        original = text = (tree / source).read_text()
        if text.count(old) != 1:
            return "NOT ONE PLACE", name, old
        (tree / source).write_text(text.replace(old, new))
        prepare(tree)
        code, text = check(name, tree, False)
        if "DOES NOT BUILD" in text or "error:" in text and name in PROOFS:
            return "DOES NOT BUILD", name, old + text[-600:]
        if code:
            (tree / source).write_text(original)
            if not whole_is_green(name, tree):
                return "RED WITHOUT THE BREAK", name, old[:60].replace("\n", " ") + text[-600:]
        reason = re.search(r"OPEN +\S+: .*|\b(MODEL|SHIFT|USB|OTA|BLE|ONCE|WAYS|STORE|LINK|PULSE|AGAIN): .*|runtime error: .*|ERROR: AddressSanitizer: \S+|WARNING: ThreadSanitizer: .*|.*FAILURE", text)
        return ("caught" if code else "NOT CAUGHT"), name, old[:60].replace("\n", " ") + "  ->  " + (reason.group(0)[:110] if reason else f"exit {code}")


def split_change(line):
    rest = line.split("|", 2)[2]
    middle = [m.start() for m in re.finditer(r"(?<!\|)\|(?![|=])", rest)]
    if len(middle) != 1:
        raise SystemExit("cannot split " + line)
    return [rest[:middle[0]], rest[middle[0] + 1:]]


names = [n for n in [*FUZZERS, *PLAIN, *PROOFS, *FAULTS] if not only or n in only]
if not shutil.which("cbmc"):
    for name in [n for n in names if n in PROOFS]:
        print("NOT RUN, no cbmc here:", name, flush=True)
    names = [n for n in names if n not in PROOFS]
failed = False


def separate(tree, name):
    apart = tree / ("for_" + name)
    apart.mkdir()
    for part in ("firmware", "instrument", "tests"):
        (apart / part).symlink_to(tree / part)
    return apart


def starts():
    red = False
    with tempfile.TemporaryDirectory() as folder:
        tree = tree_copy(folder)
        lines = [l.split("|", 2) for l in (root / here / "found.txt").read_text().splitlines()]
        for name in dict.fromkeys(l[0] for l in lines if not only or l[0] in only):
            code, text = shell(f"{FUZZ}{FUZZERS[name]}{newer(tree)}-o {tree}/{name}.run {here}{name}.c {DRIVER}-lm", tree, 300)
            for _, given, what in [l for l in lines if l[0] == name]:
                (tree / "found").write_bytes(bytes.fromhex(given))
                if not code:
                    red_now, said = shell(f"{tree}/{name}.run " + ("" if GUIDED else "0 ") + f"{tree}/found", tree, 120)
                    if red_now and name in ("loops_model", "fuzz_link_voice"):
                        print(shell(f"AUDIT_TALKS=1 {tree}/{name}.run {tree}/found", tree, 60)[1][-3500:], flush=True)
                    reason = re.search(r"\b(LINK|STORE|MODEL): .*|runtime error: .*|ERROR: AddressSanitizer: \S+", said)
                    print(f"{'RED  ' if red_now else 'green'} {name} {given[:24]}: {what}" + (f"  ->  {reason.group(0)[:130]}" if reason else ""), flush=True)
                    red |= red_now != 0
                else:
                    print("DOES NOT BUILD", name, text[-500:], flush=True)
                    red = True
    return red


if sys.argv[1] == "starts":
    failed = starts()
elif sys.argv[1] == "builds":
    with tempfile.TemporaryDirectory() as folder:
        tree = tree_copy(folder)
        prepare(tree)
        for name in [n for n in names if n in PLAIN or n in FUZZERS]:
            code, text = shell(f"{PLAIN[name]} -o {tree}/{name}.run {here}{name}.c -lm -lpthread" if name in PLAIN else f"{FUZZ}{FUZZERS[name]}{newer(tree)}-o {tree}/{name}.run {here}{name}.c {DRIVER}-lm", tree, 300)
            print(f"{'DOES NOT BUILD' if code else 'builds, not run'} {name}\n{text[-3000:] if code else ''}", flush=True)
            failed |= code != 0
elif sys.argv[1] == "checks":
    with tempfile.TemporaryDirectory() as folder:
        tree = tree_copy(folder)
        prepare(tree)
        with concurrent.futures.ThreadPoolExecutor(AT_ONCE) as pool:
            for name, (code, text) in zip(names, pool.map(lambda n: check(n, tree if n not in FUZZERS else separate(tree, n), True), names)):
                print(f"== {name}: {'RED' if code else 'green'}\n{text}", flush=True)
                failed |= code != 0
else:
    lines = [l for l in (root / here / "breaks.txt").read_text().splitlines() if l.split("|")[0] in names]
    for name in names:
        if name not in {l.split("|")[0] for l in lines}:
            print("NO BREAK FOR", name, flush=True)
            failed |= name not in [*FAULTS, *RED_TODAY]
    with concurrent.futures.ThreadPoolExecutor(AT_ONCE) as pool:
        for verdict, name, what in pool.map(broken, lines):
            print(verdict, name, what, flush=True)
            failed |= verdict != "caught"
sys.exit(failed)

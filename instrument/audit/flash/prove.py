import concurrent.futures, os, pathlib, re, subprocess, sys, tempfile

here = pathlib.Path(__file__).resolve().parent
root = here.parents[2]
PLACES = {"map": "firmware/hal/fm1_flash_map.h", "driver": "firmware/hal/fm1_flash.h", "smk": "firmware/src/smk.c", "loader": "firmware/loader/loader.c", "ota": "firmware/src/ota.c", "cc": "firmware/hal/fm1_cc.h"}
DRIVER = ["fl_wait_ready", "fl_erase4k_ram", "fl_prog_ram"]
PAGE_STUB = """
static int fl_prog_ram(uint32_t off, const uint8_t *src, uint32_t n, uint32_t *took)
{
    (void)src; (void)took;
    assert(n && n <= 256u && (off & 0xFFu) + n <= 256u);
    allowed(off);
    allowed(off + n - 1u);
    return any_word() & 1u ? -4 : 0;
}
"""
PROOFS = {
    "the driver erases": dict(low=0xBB000, high=0xF4000, parts=[("driver", DRIVER)], call="uint32_t took; (void)fl_erase4k_ram(any_word(), &took);"),
    "the driver programs": dict(low=0xBB000, high=0xF4000, parts=[("driver", DRIVER)], call="uint32_t took; static uint8_t from[256]; (void)fl_prog_ram(any_word(), from, any_word(), &took);"),
    "the update erases": dict(low=0xBB000, high=0xC0000, parts=[("driver", DRIVER + ["fl_erase4k"]), ("smk", ["ota_inside", "ota_erase"])], call="(void)ota_erase(any_word());"),
    "the update programs": dict(low=0xBB000, high=0xC0000, stub=1, parts=[("driver", ["fl_write"]), ("smk", ["ota_inside", "ota_prog"])], call="static uint8_t from[0x5000]; (void)ota_prog(any_word(), from, any_word());"),
    "the loader erases": dict(low=0x4000, high=0xC0000, loader=1, parts=[("driver", DRIVER), ("loader", ["ldr_erase"])], call="(void)ldr_erase(any_word());"),
    "the loader programs": dict(low=0x4000, high=0xC0000, loader=1, parts=[("driver", DRIVER), ("loader", ["ldr_prog"])], call="static uint8_t from[256]; (void)ldr_prog(any_word(), from, any_word());"),
}


def body(text, name):
    found = re.search(r"^(?:static|RAMINL)[^\n;{]*\b" + name + r"\([^;{]*\{", text, re.M) or re.search(r"^(?:static|RAMINL)[^\n;{]*\b" + name + r"\([^;{]*\n\{", text, re.M)
    if not found:
        raise SystemExit("not found: " + name)
    depth, at = 0, found.end() - 1
    while True:
        depth += {"{": 1, "}": -1}.get(text[at], 0)
        at += 1
        if not depth:
            return text[found.start():at]


def number(text, name):
    return re.search(r"^#define\s+" + name + r"\s+(\S+)", text, re.M)[1]


def prove(name, texts):
    p = PROOFS[name]
    with tempfile.TemporaryDirectory() as folder:
        folder = pathlib.Path(folder)
        (folder / "fm1_flash_map.h").write_text(texts["map"])
        (folder / "fm1_cc.h").write_text(texts["cc"])
        (folder / "chip.h").write_text((here / "chip.h").read_text())
        smk = texts["ota"][texts["ota"].index("#if BOARD_SMK37"):]
        (folder / "bounds.h").write_text(f"#define WINDOW_LOW {p['low']:#x}u\n#define WINDOW_HIGH {p['high']:#x}u\n#define OTA_AREA {number(smk, 'OTA_AREA')}\n#define OTA_AREA_LEN {number(smk, 'OTA_AREA_LEN')}\n")
        source = ['#include "chip.h"', PAGE_STUB if p.get("stub") else ""]
        for place, names in p["parts"]:
            source += [body(texts[place], n) for n in names]
        source.append("int main(void) { " + p["call"] + " return 0; }")
        (folder / "proof.c").write_text("\n".join(source))
        flags = ["-DFOR_LOADER"] if p.get("loader") else []
        checked = subprocess.run(["gcc", "-std=gnu11", "-fsyntax-only", "-w", *flags, "proof.c"], cwd=folder, capture_output=True, text=True)
        if checked.returncode:
            stopped = "static assertion failed" in checked.stderr
            return "refused by a static assertion" if stopped else "DOES NOT COMPILE", checked.stderr[:300]
        ran = subprocess.run(["cbmc", "proof.c", *flags, "--unwind", "8", "--unwindset", "fl_prog_ram.0:258,fl_write.0:84", "--unwinding-assertions", "--bounds-check", "--pointer-check"], cwd=folder, capture_output=True, text=True, timeout=1500)
        if "VERIFICATION SUCCESSFUL" in ran.stdout:
            return "holds", ""
        if "VERIFICATION FAILED" in ran.stdout:
            return "fails", "; ".join(l.strip() for l in ran.stdout.splitlines() if l.endswith(": FAILURE"))[:500]
        return "NO ANSWER", (ran.stdout + ran.stderr)[-600:]


def main():
    texts = {k: (root / v).read_text() for k, v in PLACES.items()}
    jobs, wrong, unproven = [], 0, set()
    with concurrent.futures.ThreadPoolExecutor(int(os.environ.get("AUDIT_JOBS", "1"))) as pool:
        for name in PROOFS:
            jobs.append((name, None, pool.submit(prove, name, texts)))
        for line in (here / "breaks.txt").read_text().splitlines():
            name, *changes = (line + " ").split(" @@ ")
            changes[-1] = changes[-1][:-1]
            broken = dict(texts)
            for place, old, new in zip(*[iter(changes)] * 3):
                if old not in broken[place]:
                    print("BREAK FINDS NO PLACE", line)
                    wrong += 1
                broken[place] = broken[place].replace(old, new)
            jobs.append((name, line, pool.submit(prove, name, broken)))
        for name, line, job in jobs:
            verdict, why = job.result()
            good = verdict == "holds" if line is None else verdict in ("fails", "refused by a static assertion")
            if line is None and not good:
                unproven.add(name)
            counts = line is None or name not in unproven
            wrong += not good
            print("not counted, the source itself fails:" if not counts else "ok  " if good else "FAIL", name, "|", verdict, "|", line or "as it is", "|", why, flush=True)
    sys.exit(bool(wrong))


if __name__ == "__main__":
    main()

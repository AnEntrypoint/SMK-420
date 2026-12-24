import collections
import concurrent.futures, os, pathlib, re, shutil, subprocess, sys, tempfile
from prove import body, number, root, here

PLACES = {"hands": "instrument/controls/instrument.h", "places": "instrument/controls/places.h", "store": "instrument/controls/store.h", "player": "instrument/screen/player.h", "smk": "firmware/src/smk.c", "sound": "firmware/src/instrument.c", "driver": "firmware/hal/fm1_flash.h", "map": "firmware/hal/fm1_flash_map.h"}
LAST_PAGE = "    if (w->at % PAGE_BYTES) writer_page(w);\n    if (w->failed) return;\n"
SEALED = "    w->head.part++;\n    w->at = 0;\n"
HEADS_FIRST = [("places", LAST_PAGE, ""), ("places", SEALED, "    if (w->at % PAGE_BYTES) writer_page(w);\n" + SEALED)]
NO_DATA_CHECK = [("places", "return check == h->check;", "return 1;")]
NO_HEAD_CHECK = [("places", " || h->head_check != check_of(0, h, sizeof *h - 4u)", "")]
MENDS = [("store", "come.steps = JOB[job_of_key(key)].places != 0;", "come.steps = key_repeats(key) && JOB[job_of_key(key)].places != 0;")]
BREAKS = [
    ("a hit just before the pad is not taken", "S36", [("hands", "EARLY_MS = 60,", "EARLY_MS = 20,")]),
    ("the first page before the last one, and the data not checked", "S1", HEADS_FIRST + NO_DATA_CHECK),
    ("the first page before the last one", "other net", HEADS_FIRST),
    ("the data not checked", "S1", NO_DATA_CHECK),
    ("the data not checked, seen by the pairing", "S2", NO_DATA_CHECK),
    ("the head not checked", "S2", NO_HEAD_CHECK),
    ("store_may always 1", "S7", [("smk", "static uint8_t store_may;", "static uint8_t store_may = 1;"), ("smk", "    store_may = 0;\n", "")]),
    ("STORE erases without its own range", "S7", [("smk", "store_may && FL_IN(sector, SECTOR_BYTES, FL_GAP_LO, FL_GAP_HI)", "store_may")]),
    ("STORE writes without its own range", "S7", [("smk", "store_may && FL_IN(to, n, FL_GAP_LO, FL_GAP_HI)", "store_may")]),
    ("the first free sector instead of the next one", "S4", [("places", "(p->last + s) % PLACE_SECTORS", "s % PLACE_SECTORS")]),
    ("the old copy's sectors count as free", "S16", [("places", "if (!(taken >> at & 1u)) sector[frees++]", "if (taken | 1u) sector[frees++]")]),
    ("a set with a part missing is taken", "S1", [("places", "parts == (1u << head[s].parts) - 1u", "parts")]),
    ("STORE fills the last sectors too", "S13", [("places", "(spare > old ? spare - old : 0u)", "0u")]),
    ("what was written is not compared", "other net", [("places", "if (back[b] != ((const uint8_t *)from)[at + b]) return 0;", ";")]),
    ("a new one carries the serial of the last", "S0", [("places", ".serial = p->newest + 1u", ".serial = p->newest")]),
    ("the newest copy is taken away first", "S9", [("places", "h.serial < oldest", "h.serial > oldest")]),
    ("an unchanged pairing is written", "S5", [("smk", "return differs && (", "return (")]),
    ("a pairing is written under the hands", "S17", [("smk", " || !untouched_for(&instrument, HANDS_OFF_MS)", "")]),
    ("a quarter of the speed is stored as half", "S21", [("store", "speed < -2 ? 0", "speed < -1 ? 1")]),
    ("another layout is taken", "S25", [("places", " || h->layout != PLACE_LAYOUT", "")]),
    ("an unknown number ends the loading", "S26", [("store", "else if (part == PART_NOW) { i->bring.lost |= (uint8_t)take_set(r, &i->coming);", "else if (part == PART_NOW) { if (take_set(r, &i->coming)) break;")]),
    ("an unknown number is not told", "S26", [("store", "i->bring.lost |= (uint8_t)take_set(r, &i->coming);", "(void)take_set(r, &i->coming);")]),
    ("a value out of range is taken", "S27", [("store", "return v < 0 ? 0 : v > VALUE_TOP ? VALUE_TOP : v;", "return v;")]),
    ("a note may lie behind the end of its loop", "S27", [("store", "b->at >= p->content || ", "")]),
    ("a refused set leaves its notes behind", "S27", [("store", "if (built < 0) { bring_drops(i);", "if (built < 0) {")]),
    ("the last point of a move is stored too low", "S20", [("store", "int32_t by = here.value - value;", "int32_t by = here.value - value - (left == 1u);")]),
    ("a loop's values are stored, not made to work", "S24", [("store", "for (uint32_t own = 0; own < OWN_COUNT; own++) loop_derives(p, own);", "")]),
    ("the value before a move is lost", "S24", [("store", "value = e->before;", "value = PLAIN.own[own];")]),
    ("a set forgets its phrase", "S19", [("store", "if (holds == HOLDS_SET && i->phrase.count) put_phrase(w, &i->phrase);", "")]),
    ("a sound comes back with another chord", "S28", [("store", "writer_byte(w, i->now.chord[s]);", "writer_byte(w, 0);")]),
    ("the last note of a loop is stored too softly", "S19", [("store", "writer_byte(w, e->velocity);", "writer_byte(w, e->next == NO_NOTE ? 1u : e->velocity);")]),
    ("the loader refuses half a loop", "S23", [("store", "p->copied < SHORTEST", "p->copied < p->content")]),
    ("a set may be larger than what is free", "S22", [("places", "wants > w->frees", "parts > PLACE_SECTORS")]),
    ("emptying takes the newest copy first", "S30", [("places", "h.serial < oldest", "h.serial > oldest")]),
    ("the screen is told the whole room", "S33", [("store", "w->frees < kept ? 0u : w->frees - kept", "0 ? 0u : w->frees")]),
    ("a failed emptying is told as done", "S34", [("places", "return failed || p->place[place].holds ? PUT_FAILED : PUT_DONE;", "return PUT_DONE;")]),
    ("after a failed emptying the memory is not read again", "S34", [("places", "    places_find(p, f);\n    return failed ||", "    return failed ||")]),
    ("GONE is said when it still stands", "S34", [("player", "i->places.place[place].holds ? SCR_STORE_EMPTY_FAILED : SCR_STORE_GONE", "SCR_STORE_GONE")]),
    ("TOO BIG is rounded down", "S33", [("player", "* 100u + p->wants - 1u)", "* 100u)")]),
    ("EMPTY goes at the press", "S32", [("store", "{ i->store.empties_ms = i->ms ? i->ms : 1u; i->revision++; }", "store_goes(i);")]),
    ("letting go does not call EMPTY off", "S32", [("store", "if (button == OCTAVE_UP && !down) i->store.empties_ms = 0;", "")]),
    ("a turn does not call EMPTY off", "S32", [("store", "return 0;\n    i->store.empties_ms = 0;\n", "return 0;\n")]),
    ("a sound does not call EMPTY off", "S32", [("store", "if (s->empties_ms && !store_offers(i)) s->empties_ms = 0;", "")]),
    ("weighing uses the set to go back to", "S31", [("store", "put_set(w, &i->now, &i->coming);", "put_set(w, &i->now, &i->was);")]),
    ("weighing follows a point that is gone", "S31", [("store", "l->node[n % LINE_NODES]", "l->node[n]")]),
    ("weighing divides by a loop just emptied", "other net", [("store", " || !p->copied) continue;", ") continue;")]),
    ("weighing counts no notes", "other net", [("store", "n != NO_NOTE && left; n", "n != NO_NOTE; n")]),
    ("weighing is not repeated after a change", "S31", [("store", "i->store.wants = nothing ? 0 : w->parts;", "i->store.wants = 1;")]),
    ("a pairing waits 4 s only", "S17", [("smk", "HANDS_OFF_MS = 5000", "HANDS_OFF_MS = 4000")]),
    ("STORE writes when the sound does not rest", "S12", [("smk", "sound_rests() && flash_ok", "(sound_rests() | 1) && flash_ok")]),
    ("no limit to the pairings of a start", "S6", [("smk", " || pairing.writes >= PAIRINGS_A_START", "")]),
]


SHORT = [a for a in sys.argv[1:] if re.fullmatch(r"short|S\d+", a)]
LONG_CHECKS = ("S0", "S1", "S2", "S4", "S5", "S6", "S9", "S13", "S14", "S15", "S16", "S30", "other net")


def part(text, start, end):
    at = text.index(start)
    return text[at:text.index(end, at) + len(end)]


def build(folder, texts):
    folder = pathlib.Path(folder)
    for name in ("controls", "sound", "screen"):
        shutil.copytree(root / "instrument" / name, folder / name, ignore=lambda at, names: [n for n in names if (pathlib.Path(at) / n).is_file() and not n.endswith(".h")])
    (folder / "controls/places.h").write_text(texts["places"])
    (folder / "controls/store.h").write_text(texts["store"])
    (folder / "screen/player.h").write_text(texts["player"])
    (folder / "controls/instrument.h").write_text(texts["hands"])
    (folder / "fm1_flash_map.h").write_text(texts["map"])
    shutil.copy(root / "firmware/hal/fm1_cc.h", folder)
    for name in ("store_chip.h", "store_power.c", "store_cover.c"):
        shutil.copy(here / name, folder)
    (folder / "driver_parts.h").write_text("\n".join(body(texts["driver"], n) for n in ("fl_wait_ready", "fl_erase4k_ram", "fl_prog_ram", "fl_erase4k", "fl_write")))
    ble = (root / "firmware/src/midi_ble.h").read_text()
    saved = re.search(r"typedef struct \{[^}]*\} mel_ble_saved_t;", ble)[0]
    sizes = (root / "firmware/src/ble/ble_store.h").read_text()
    glue = part(texts["smk"], "_Static_assert(PLACES_FROM == FL_GAP_LO", "static const flash_t STORE_FLASH = {0, places_read, places_erase, places_write, places_rest};")
    pairing = part(texts["smk"], "typedef struct { uint8_t valid, flags, addr[6]", "\nstatic void store_turn(void)\n").removesuffix("static void store_turn(void)\n")
    defines = "".join(f"#define {n} {number(sizes, n)}\n" for n in ("BLE_DEV_STORE_SIZE", "BLE_DEV_BONDED")) + "#define BLE_RF_COPY_SIZE 32u\n#define FM1_TICKS_PER_US 24u\n" + "".join(re.findall(r"^enum \{ REST_BLOCKS = \d+ \};\n", texts["sound"], re.M))
    (folder / "smk_parts.h").write_text(defines + saved + "\nstatic mel_ble_saved_t mb_saved;\n" + glue + "\n" + pairing + body(texts["smk"], "store_turn") + "\n")
    covered = subprocess.run(["gcc", "-O2", "-c", "-o", folder / "cover.o", folder / "store_cover.c"], capture_output=True, text=True)
    if covered.returncode:
        return covered.stderr
    made = subprocess.run(["gcc", "-fsanitize-coverage=trace-pc", "-std=gnu11", "-O2", "-w", "-DBOARD_SMK37=1", "-fsanitize=address,undefined", "-fno-sanitize-recover=all", f"-I{folder}", f"-I{folder}/controls", "-o", folder / "run", folder / "store_power.c", folder / "cover.o"], capture_output=True, text=True)
    return made.stderr if made.returncode else ""


def run(changes, mended=True):
    texts = {k: (root / v).read_text() for k, v in PLACES.items()}
    for place, old, new in MENDS if mended else []:
        texts[place] = texts[place].replace(old, new)
    for place, old, new in changes:
        if texts[place].count(old) != 1:
            return "NOT ONE PLACE", old
        texts[place] = texts[place].replace(old, new)
    with tempfile.TemporaryDirectory() as folder:
        wrong = build(folder, texts)
        if wrong:
            return "DOES NOT COMPILE", wrong[:1500]
        try:
            ran = subprocess.run([folder + "/run"] + SHORT, capture_output=True, text=True, timeout=900, env={**os.environ, "ASAN_OPTIONS": "exitcode=99", "UBSAN_OPTIONS": "exitcode=99"})
        except subprocess.TimeoutExpired:
            return "NEVER ENDS", ""
    if ran.returncode not in (0, 1):
        return "stopped", ran.stdout + "\n  FAIL " + ([l.split()[1] for l in ran.stdout.splitlines() if l.startswith("begins ")] or ["S0"])[-1] + " stopped by the sanitizer\n" + ran.stderr[:1500]
    return ("green", ran.stdout) if ran.returncode == 0 else ("red", ran.stdout)


def main():
    verdict, said = run([], False)
    print(said, "as it is:", verdict, flush=True)
    wrong = verdict != "green"
    if verdict == "stopped":
        verdict, said = run([])
        print("\n".join(l for l in said.splitlines() if "S27" in l or "error" in l or "wrong" in l), "\n with the known reading behind a table mended:", verdict, flush=True)
    known = collections.Counter(l.strip() for l in said.splitlines() if l.strip().startswith("FAIL "))
    if "alone" in sys.argv[1:]:
        sys.exit(wrong)
    chosen = [b for b in BREAKS if not SHORT or (b[1] not in LONG_CHECKS if SHORT == ["short"] else b[1] in SHORT)]
    with concurrent.futures.ThreadPoolExecutor(int(os.environ.get("AUDIT_JOBS", "1"))) as pool:
        for (name, wanted, _), (verdict, said) in zip(chosen, pool.map(lambda b: run(b[2]), chosen)):
            fails = list((collections.Counter(l.strip() for l in said.splitlines() if l.strip().startswith("FAIL ")) - known).elements())
            red = sorted({m for l in fails for m in re.findall(r"\bS\d+\b", l[:12])})
            open_net = wanted == "other net"
            verdict = "green" if verdict == "red" and not fails else verdict
            good = verdict in ("red", "green", "stopped") if open_net else verdict in ("red", "stopped") and wanted in red
            wrong |= not good
            first = next((l for l in fails if l.startswith("FAIL " + wanted + " ")), said[-900:] if verdict not in ("green", "red") else "")
            print("ok  " if good else "FAIL", "break:", name, "|", "(another net may catch it)" if open_net else "wanted " + wanted, verdict, *red, "|", first, flush=True)
    sys.exit(bool(wrong))


if __name__ == "__main__":
    main()

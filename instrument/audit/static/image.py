import argparse
import json
import re
import sys
from collections import defaultdict
from pathlib import Path

TOOLS = Path(__file__).resolve().parents[3] / "tools"
sys.path.insert(0, str(TOOLS))
import stack_budget
from audio_ram import FUNCTION, REFERENCE

ROOTS = {"main": ["fm1_cstart"], "ble": ["isr_ble_event", "isr_ble_rx"], "sound": ["isr_alnk0"], "timer": ["isr_timer5"], "far": ["fm1_core1_main"]}
RANK = {"main": 0, "ble": 1, "sound": 2, "timer": 3}
SLOW = {"sound": {"arp_twice", "cable_put", "cable_ready", "cable_room", "effects_clean", "instrument_sends", "jack_put", "jack_ready", "jack_room", "link_tap", "places_read", "radio_put", "radio_ready", "radio_room", "repeat_twice", "scale_twice", "loop_place_of", "loop_plays", "loop_sound_of", "mc_get", "mc_hold", "mc_set", "mc_tap", "own_get", "own_hold", "own_set", "own_tap", "smo_bytes", "smo_put", "what_at"}, "timer": {"isr_timer5"}, "far": set()}
CLOSED = {"_start": 1, "fm1_core1_start": 1, "fl_write": 1, "fm1_alnk0_irq": 1, "fm1_enter_uboot": 1, "fm1_fault": 1, "fm1_fault_c": 1, "fm1_main": 2, "instrument_block": 1, "instrument_events": 1, "instrument_sends": 1, "mb_lock": 1, "mb_unlock": 1, "ota_erase": 1, "ota_prog": 1, "ota_session": 1, "pairing_now": 1, "places_erase": 1, "st_read": 1, "usb_prepare": 1, "usb_start": 1}
OTHER_TYPE = {"writer_byte": ("cable_", "jack_", "radio_")}
READS_STORE = "places_read"
DRIVER = ("fl_erase4k_ram", "fl_prog_ram", "fl_read_ram", "fl_jedec_ram", "fl_status_ram")
INSTRUCTION = re.compile(r"^\s*([0-9a-f]+):\s+((?:[0-9a-f]{2} )+)\s*\t(.*)$")


class FlashTable:
    def __init__(self, ir):
        held = re.findall(r"^@([\w.]+) = [^\n]*?(?:constant|global) %struct\.flash_t \{([^\n]*)\}", ir, re.M)
        self.names = {name for name, _ in held}
        rows = [re.findall(r"null|@[\w.]+", inside) for _, inside in held]
        self.fields = [{row[n][1:] for row in rows if n < len(row) and row[n] != "null"} for n in range(max(map(len, rows), default=0))]
        self.targets = set().union(*self.fields)

    def used(self, body):
        if re.search(r"load (?:volatile )?%struct\.flash_t,|bitcast \(?%struct\.flash_t\*(?!\*)|%struct\.flash_t, %struct\.flash_t\* (?:getelementptr|bitcast|inttoptr)", body):
            return set(self.targets)
        found = set().union(*(self.fields[int(n)] for n in re.findall(r"%struct\.flash_t, %struct\.flash_t\* [^,\n]+, i32 0, i32 (\d+)", body)))
        return found | (self.targets & set(re.findall(r"@([\w.]+)", body)))

    def paths(self, body):
        return sorted((self.used(body) - {READS_STORE}) | (self.names & set(re.findall(r"@([\w.]+)", body))))


class Image:
    def __init__(self, dis, ir, report):
        self.table = FlashTable(ir)
        self.code, name = {}, None
        for line in dis.splitlines():
            head = re.match(r"^([A-Za-z_][\w.]*):$", line)
            if head:
                name = head[1]
                self.code[name] = []
            elif name:
                m = INSTRUCTION.match(line)
                if m:
                    self.code[name].append((int(m[1], 16), len(m[2].split()), m[3].strip()))
        self.body = {m[2]: m[5] for m in FUNCTION.finditer(ir)}
        self.calls = {n: set() for n in self.code}
        for n, lines in self.code.items():
            for _, _, text in lines:
                for target in re.findall(r"(?:call|goto) -?\d+ <([\w.]+)", text):
                    if target != n and target in self.code:
                        self.calls[n].add(target)
            body = self.body.get(n, "")
            self.calls[n] |= {t for t in re.findall(r"\bcall\b[^\n@]*@([\w.]+)\(", body) if t in self.code}
            self.calls[n] |= {t[12:] for t in REFERENCE.findall(body) if t.startswith("__audio_far_") and t[12:] in self.code}
            stored = self.table.used(body)
            self.calls[n] |= {t for t in stored | set(report["indirect"].get(n, [])) if t in self.code and (t in stored or t not in self.table.targets) and not t.startswith(OTHER_TYPE.get(n, ("?",)))}
        self.reach = {}
        for context, roots in ROOTS.items():
            came, todo = {}, [(r, None) for r in roots if r in self.code]
            while todo:
                n, by = todo.pop()
                if n in came:
                    continue
                came[n] = by
                todo += [(t, n) for t in sorted(self.calls[n])]
            self.reach[context] = came

    def reached_without(self, roots, stops):
        came, todo = set(), [r for r in roots if r in self.code]
        while todo:
            n = todo.pop()
            if n in came or n in stops:
                continue
            came.add(n)
            todo += self.calls[n]
        return came

    def at(self, name):
        return self.code[name][0][0] if self.code[name] else 0

    def way(self, context, name):
        path = [name]
        while self.reach[context].get(path[-1]):
            path.append(self.reach[context][path[-1]])
        return " <- ".join(path)


def frame(lines):
    total = 0
    for _, _, text in lines:
        m = re.search(r"sp \+= -(\d+)", text)
        if m:
            total += int(m[1])
        m = re.search(r"sp = sp - (\d+)", text)
        if m:
            total += int(m[1])
        m = re.search(r"\[--sp\] = \{([^}]+)\}", text)
        if m:
            for part in m[1].split(","):
                p = re.match(r"r(\d+)-r(\d+)", part.strip())
                total += 4 * (abs(int(p[1]) - int(p[2])) + 1) if p else 4
    return total


def deepest(image, root):
    seen, known = [], {}

    def go(n):
        if n in seen:
            return 0, ["again " + n]
        if n in known:
            return known[n]
        seen.append(n)
        most = max((go(t) for t in image.calls[n]), default=(0, []))
        seen.pop()
        known[n] = (frame(image.code[n]) + most[0], [n] + most[1])
        return known[n]
    return go(root)


def loops(lines):
    count = 0
    for at, _, text in lines:
        if re.match(r"rep\b", text):
            count += 1
        for back in re.findall(r"goto (-\d+) <", text):
            count += 1
    return count


def closed(image):
    windows = []
    for name, lines in image.code.items():
        opened = None
        for i, (at, _, text) in enumerate(lines):
            if re.search(r"(^|\s)cli\b", text):
                opened = opened if opened is not None else i
            elif re.search(r"(^|\s)sti\b", text) and opened is not None:
                windows.append((name, lines[opened][0], at, lines[opened:i + 1]))
                opened = None
        if opened is not None:
            windows.append((name, lines[opened][0], lines[-1][0], lines[opened:]))
    return windows


ACCESS = re.compile(r"\b(load|store)\b( volatile)?")


def touches(body):
    found = defaultdict(set)
    names, shut = {}, False
    for line in body.splitlines():
        if 'asm' in line:
            if '"cli"' in line or 'cli' in re.findall(r'asm[^"]*"([^"]*)"', line)[:1]:
                shut = True
            elif re.search(r'asm[^"]*"[^"]*sti', line):
                shut = False
        m = re.match(r"\s*(%[\w.]+) = (?:getelementptr|bitcast|phi|select)(.*)", line)
        if m:
            places = place(m[2], names)
            if places:
                names[m[1]] = places
            continue
        m = ACCESS.search(line)
        if m and (line.lstrip().startswith("store") or "= load" in line):
            kind = m[1]
            target = line[m.end():]
            if kind == "store":
                target = target[split_at(target):]
            for p in place(target, names):
                found[p].add(("w" if kind == "store" else "r") + ("v" if m[2] else "") + ("c" if shut else ""))
        elif "call" in line and "@llvm.mem" in line:
            args = line.split("(", 1)[1].split(",")
            for p in place(args[0], names):
                found[p].add("w" + ("c" if shut else ""))
            if "memcpy" in line or "memmove" in line:
                for p in place(args[1], names):
                    found[p].add("r" + ("c" if shut else ""))
    return found


def split_at(text):
    depth = 0
    for i, c in enumerate(text):
        depth += (c in "([{<") - (c in ")]}>")
        if c == "," and depth == 0:
            return i + 1
    return 0


def place(text, names):
    result = set()
    for g in re.finditer(r"@([\w.]+)", text):
        tail = text[g.end():]
        inside = re.match(r"((?:, i32 (?:\d+|%[\w.]+))+)", tail)
        steps = re.findall(r"i32 (\d+|%[\w.]+)", inside[1]) if inside else []
        result.add((g[1], ".".join("n" if s[0] == "%" else s for s in steps[1:3])))
    for local in re.findall(r"%[\w.]+", text):
        result |= names.get(local, set())
    return result


def shared(image, ir):
    constant = set(re.findall(r"^@([\w.]+) = [^\n]*\bconstant\b", ir, re.M))
    table = defaultdict(lambda: defaultdict(lambda: defaultdict(set)))
    for name, body in image.body.items():
        contexts = [c for c in image.reach if name in image.reach[c]]
        if not contexts:
            continue
        for (g, part), kinds in touches(body).items():
            if g in constant or g in image.code or g.startswith("__audio_far_"):
                continue
            for c in contexts:
                for k in kinds:
                    table[(g, part)][c][k].add(name)
    result = {}
    for key, by in sorted(table.items()):
        writers = [c for c in by if any(k[0] == "w" for k in by[c])]
        if writers and len(by) > 1:
            result[key] = by
    return result


def memory(build, image, report, faults):
    at = {}
    for line in (build / "symbols.txt").read_text().splitlines():
        words = line.split()
        if len(words) > 2 and re.fullmatch(r"[0-9a-f]{8}", words[0]):
            at[words[-1]] = int(words[0], 16)
    header = (TOOLS.parent / "firmware/src/boot_lzma.h").read_text()
    number = {m[1]: m[2] for m in re.finditer(r"^#define (BL_\w+|BOOT_LZMA_(?:LC|LP|PB)) +(.+?)(?: */\*.*)?$", header, re.M)}
    rest = re.search(r"#define BOOT_LZMA_PROBS (.+?)(?: */\*.*)?$", header, re.M)[1]
    for _ in number:
        rest = re.sub(r"\b(BL_\w+|BOOT_LZMA_(?:LC|LP|PB))\b", lambda m: "(" + number[m[1]] + ")", rest)
    tables = 2 * eval(re.sub(r"(?<=[0-9a-fA-F])[uU]\b", "", rest), {"__builtins__": {}})
    images = sum(at[e] - at[b] for b, e in (("_audio_start", "_audio_end"), ("_dt_start", "_dt_end"), ("_data_start", "_data_end"), ("_rt_start", "_rt_end"), ("_dsp_start", "_dsp_end")))
    print("== memory")
    rows = [
        ("code for a busy flash chip", at["_rt_start"], at["_dt_end"], at.get("_low_start", 0x01C07F00)),
        ("low buffers, below the boot stub's status", at.get("_low_start", at["_dt_end"]), at.get("_low_end", at["_dt_end"]), 0x01C07F00),
        ("data and variables", at["_data_start"], at["_bss_end"], 0x01C20000),
        ("large buffers, sound code, stacks of the second core", at["_pool_start"], at["_cpu1_stacks_hi"], at["_guard0"]),
        ("tables of the start's decoder", at["_cpu1_stacks_hi"], at["_cpu1_stacks_hi"] + tables, at["_guard0"]),
        ("unpacked images at the start", at["_audio_end"] - images, at["_audio_end"], at["_cpu1_stacks_lo"]),
        ("kept over a restart", 0x01C7C020, at["_noinit_end"], 0x01C7FD50),
    ]
    for name, begin, end, limit in rows:
        print(f"{name}: {begin:#x}-{end:#x}, {limit - end} B free below {limit:#x}")
        if end > limit:
            faults.append(f"{name} overlaps what follows it")
    if at["_audio_end"] - images < at["_pool_start"]:
        faults.append("the unpacked images start below the large buffers")
    paths = {n: p[0] for n, p in report["paths"].items()}
    nested = max(paths.get("isr_ble_event", 0), paths.get("isr_ble_rx", 0)) + paths["isr_alnk0"] + paths["isr_timer5"] + paths["fm1_fault_c"] + 128
    (build / "stacks.txt").write_text(f"main {paths['fm1_cstart']}\ninterrupts {nested}\nfar {paths['fm1_core1_main']}\n")
    for name, need, room in (("main loop", paths["fm1_cstart"], at["_ustack_top"] - at["_ustack_lo"]), ("interrupts, nested", nested, at["_sstack_top"] - at["_sstack_lo"]),
                             ("second core", paths["fm1_core1_main"], at["_cpu1_ustack_top"] - at["_cpu1_stacks_lo"] - 256)):
        print(f"stack of the {name}: {need} of {room} B")
        if need > room:
            faults.append(f"stack of the {name} too small: {need} of {room} B")


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("build", type=Path)
    parser.add_argument("--full", action="store_true")
    a = parser.parse_args()
    dis, ir = (a.build / "melodee.dis").read_text(), (a.build / "melodee_audio.ll").read_text()
    report = stack_budget.analyze(ir, dis, TOOLS.parent / "firmware/src")
    image = Image(dis, ir, report)
    faults = []

    rare = {n for part in ("instrument", "firmware") for f in (TOOLS.parent / part).rglob("*.[ch]") for n in re.findall(r"^SND_RARE static [^;={(]*?(\w+)\(", f.read_text(errors="replace"), re.M)}
    print("== contexts")
    for context, came in image.reach.items():
        slow = sorted(n for n in came if image.at(n) >= 0x02000000)
        print(f"{context}: {len(came)} functions, {len(slow)} of them run from flash" + (": " + " ".join(slow) if context not in ("main", "ble") else ""))
        always = image.reached_without(ROOTS[context], rare)
        for n in slow:
            if context in SLOW and n not in SLOW[context] and n in always:
                faults.append(f"{context} runs {n} from flash")
        if context in SLOW:
            entered = sorted(n for n in slow if n in rare)
            print(f"{context}: {len([n for n in slow if n not in always])} of them only through {len(entered)} functions marked SND_RARE: " + " ".join(entered))
    print("== the flash driver")
    for context, came in image.reach.items():
        for n in DRIVER:
            if n in came:
                print(f"{context} reaches {n}: {image.way(context, n)}")
                if context != "main":
                    faults.append(f"{context} reaches {n}")
    if not image.table.targets:
        faults.append("the table of STORE's flash functions is not found")
    for context, came in image.reach.items():
        for n in sorted(came):
            for to in image.table.paths(image.body.get(n, "")) if context != "main" else ():
                faults.append(f"{context} has a new path to STORE's flash, {to}: {image.way(context, n)}")
    lonely = sorted(n for n in image.code if image.code[n] and not any(n in came for came in image.reach.values()))
    print(f"== in the image, reached by no context: {len(lonely)}, {sum(sum(size for _, size, _ in image.code[n]) for n in lonely)} B")
    print(" ".join(lonely))
    print("== handlers")
    for line in sorted(set(re.findall(r"call [^\n]*@fm1_irq_attach[^\n]*|store volatile i32 ptrtoint \(void \(\)\* @isr[^\n]*|[^\n]*@isr_\w+[^\n]*", ir))):
        print(line.strip()[:200])
    print("== stack, read again from the machine code")
    for context, roots in ROOTS.items():
        for r in roots:
            size, path = deepest(image, r)
            theirs = report["paths"].get(r, (0,))[0]
            print(f"{r}: {size} B, the build's own audit {theirs} B: {' -> '.join(path)}")
            if size > theirs:
                faults.append(f"{r} needs {size} B, the build's audit says {theirs}")
    memory(a.build, image, report, faults)
    print("== closed interrupts")
    seen = defaultdict(int)
    for name, *_ in closed(image):
        seen[name] += 1
    for name, count in sorted(seen.items()):
        if count > CLOSED.get(name, 0):
            faults.append(f"new closed interrupts in {name}: {count}")
    for name, begin, end, lines in sorted(closed(image)):
        inside = sorted({t for _, _, text in lines for t in re.findall(r"call -?\d+ <([\w.]+)", text)})
        contexts = [c for c in image.reach if name in image.reach[c]]
        print(f"{name} {begin:x}-{end:x}: {len(lines)} instructions, {loops(lines)} loops, {'indirect call, ' if any(re.search(r'call r[0-9]', t) for _, _, t in lines) else ''}in {','.join(contexts) or 'nothing'}, calls {' '.join(inside) or '-'}")
    print("== loops on the way of a block")
    for n in sorted(set(image.reach["sound"]) | set(image.reach["far"])):
        k = loops(image.code[n])
        print(f"{n}: {len(image.code[n])} instructions, {k} loops, {'flash' if image.at(n) >= 0x02000000 else 'RAM'}")
    print("== shared")
    known = {l.split("|")[0]: set(l.split("|")[1].split()) for l in (Path(__file__).parent / "shared.txt").read_text().splitlines()}
    met = defaultdict(set)
    for (g, part), by in shared(image, ir).items():
        met[g] |= set(by)
        if a.full: print(f"{g}[{part}] " + "; ".join(f"{c} " + " ".join(f"{k}:{','.join(sorted(v))}" for k, v in sorted(kinds.items())) for c, kinds in by.items()))
    for g, by in sorted(met.items()):
        if not by <= known.get(g, set()):
            faults.append(f"{g} is newly shared by {' '.join(sorted(by))}")
    print(f"{len(met)} objects shared by two or more contexts, {len(known)} read and judged")
    for f in faults:
        print("FAULT", f)
    return bool(faults)


if __name__ == "__main__":
    sys.exit(main())

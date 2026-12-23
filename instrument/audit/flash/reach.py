import collections, pathlib, re, struct, sys

DRIVER = {"fl_jedec_ram", "fl_status_ram", "fl_erase4k_ram", "fl_prog_ram", "fl_read_ram"}
SPI0 = range(0x11C00, 0x11D00)
CACHE_PORT = range(0x40200, 0x40300)
FLASH_PINS = range(0x500C0, 0x50100)
LINE = re.compile(r"^\s*([0-9a-f]+):\s+(?:[0-9a-f]{2} )+\s*\t(.*)$")
NUMBER = r"(-?(?:0x[0-9A-Fa-f]+|\d+))"
SET = re.compile(r"^\s*(r\d+) = " + NUMBER + r"(?:\s|$)")
ADD = re.compile(r"^\s*(r\d+) = (r\d+) ([+-]) " + NUMBER + r"(?:\s|$)")
COPY = re.compile(r"^\s*(r\d+) = (r\d+)\s*#?\s*$")
WRITES = re.compile(r"^\s*(r\d+)(?:_r\d+)? (?:=|\+=|-=|&=|\|=|\^=|\*=|<<=|>>=)")
MEMORY = re.compile(r"\[(r\d+)\s*\+\s*" + NUMBER + r"\]")


def functions(text):
    out, name = collections.OrderedDict(), None
    for line in text.splitlines():
        if re.match(r"^[A-Za-z_][\w.]*:$", line):
            name = line[:-1]
            out.setdefault(name, [])
        found = LINE.match(line)
        if found and name:
            out[name].append((int(found[1], 16), found[2]))
    return {k: v for k, v in out.items() if v}


def word(text):
    return int(text, 0) & 0xFFFFFFFF


def touched(code):
    known, seen = {}, set()
    for _, text in code:
        for base, offset in MEMORY.findall(text):
            if base in known:
                seen.add(known[base] + word(offset) & 0xFFFFFFFF)
        for value in re.findall(NUMBER, re.sub(r"<[^>]*>|: [0-9a-f]+ >", "", text)):
            if value.lstrip("-") != "":
                seen.add(word(value))
        for part in text.split("#"):
            add, copy, fixed = ADD.match(part), COPY.match(part), SET.match(part)
            if add and add[2] in known:
                known[add[1]] = known[add[2]] + (word(add[4]) if add[3] == "+" else -word(add[4])) & 0xFFFFFFFF
                seen.add(known[add[1]])
            elif copy and copy[2] in known:
                known[copy[1]] = known[copy[2]]
            elif fixed:
                known[fixed[1]] = word(fixed[2])
            else:
                gone = WRITES.match(part)
                if gone:
                    known.pop(gone[1], None)
    return seen


def sizes(folder, program):
    out = {}
    for line in (folder / (program + ".sym")).read_text().splitlines():
        parts = line.split()
        if " F " in line and len(parts) >= 5:
            out[parts[-1]] = (int(parts[0], 16), int(parts[-2], 16))
    return out


def look(folder, program):
    code = functions((folder / (program + ".dis")).read_text())
    starts = {lines[0][0]: name for name, lines in code.items()}
    spans = sizes(folder, program)
    callers = collections.defaultdict(set)
    facts = collections.defaultdict(set)
    for name, lines in code.items():
        seen = touched(lines)
        for what, block in (("SPI0", SPI0), ("the cache port", CACHE_PORT), ("the flash pins", FLASH_PINS)):
            if any(value in block for value in seen):
                facts[what].add(name)
        for _, text in lines:
            for value in re.findall(r": ([0-9a-f]+) >", text):
                target = starts.get(int(value, 16))
                if target and target != name:
                    callers[target].add(name)
    for name in {"fl_erase4k_ram", "fl_prog_ram"} & set(spans):
        low, size = spans[name]
        for other, lines in code.items():
            if other in DRIVER:
                continue
            for value in touched(lines):
                if low < value < low + size:
                    facts["an address inside the driver"].add(f"{other} {value:#x} in {name}")
    return code, callers, facts


def paths(callers, first):
    seen, left, out = set(), [first], []
    while left:
        name = left.pop()
        if name in seen:
            continue
        seen.add(name)
        above = sorted(callers.get(name, ()))
        out.append(name + " <- " + (", ".join(above) or "nobody"))
        left += above if len(out) < 40 else []
    return sorted(out)


IN_FLASH = range(0x02000000, 0x03000000)
LATER = re.compile(r"\b(?:call|goto)s? +(r\d+)\b")


def early(folder):
    code = functions((folder / "melodee.dis").read_text())
    if "door_held" not in code:
        return ["melodee: before unpacking: no door_held"], 0
    starts = {lines[0][0]: name for name, lines in code.items()}
    seen, left, wrong = set(), ["door_held", "fm1_enter_uboot"], []
    while left:
        name = left.pop()
        if name in seen:
            continue
        seen.add(name)
        if code[name][0][0] not in IN_FLASH:
            wrong.append(f"{name} lies at {code[name][0][0]:#x}")
        for at, text in code[name]:
            if LATER.search(text):
                wrong.append(f"{name} jumps through a register at {at:#x}")
            for value in re.findall(r": ([0-9a-f]+) >", text):
                target = int(value, 16)
                if target in starts:
                    left.append(starts[target])
                elif target not in IN_FLASH:
                    wrong.append(f"{name} reaches {target:#x}")
    memory = sorted({v for name in seen for v in touched(code[name]) if 0x01C00000 <= v < 0x01C80000})
    return ["melodee: before unpacking: " + ", ".join(sorted(seen)), "melodee: before unpacking, memory named: " + ", ".join(f"{v:#x}" for v in memory)] + ["melodee: before unpacking, WRONG: " + w for w in wrong], len(wrong)


def report(folder):
    lines = []
    for program in ("melodee", "loader", "stub"):
        code, callers, facts = look(folder, program)
        for what in ("SPI0", "the cache port", "the flash pins", "an address inside the driver"):
            lines.append(f"{program}: {what}: " + (", ".join(sorted(facts[what])) or "nobody"))
        for name in ("fl_erase4k_ram", "fl_prog_ram"):
            lines += [f"{program}: {name}: {path}" for path in paths(callers, name) if name in code]
    spans = sizes(folder, "melodee")
    code = [(at, at + size) for at, size in spans.values()]
    wanted = {spans[name][0] for name in ("fl_erase4k_ram", "fl_prog_ram") if name in spans}
    for blob, home in (("text", 0x02001000), ("data", 0), ("dsptables", 0), ("smkx", 0)):
        path = folder / (blob + ".bin")
        data = path.read_bytes() if path.exists() else b""
        hits = [i for i in range(0, len(data) - 3, 2) if struct.unpack_from("<I", data, i)[0] in wanted and not (home and any(a <= home + i < b for a, b in code))]
        lines.append(f"tables in {blob}: pointers to the writing driver: {len(hits)}")
    return lines


folder = pathlib.Path(sys.argv[1])
now = report(folder)
before, unready = early(folder)
print("\n".join(before))
lock = pathlib.Path(__file__).with_name("reach.txt")
if "--write" in sys.argv:
    lock.write_text("\n".join(now) + "\n")
print("\n".join(now))
want = lock.read_text().splitlines() if lock.exists() else []
new, gone = [l for l in now if l not in want], [l for l in want if l not in now]
for l in new:
    print("NEW ", l)
for l in gone:
    print("GONE", l)
sys.exit(bool(new or gone or unready))

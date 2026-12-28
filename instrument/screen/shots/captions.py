import pathlib, re, struct, sys, zlib


def table(path):
    return dict(line.split("\t", 1) for line in path.read_text().splitlines())


def png(source, target):
    held = source.read_bytes()
    head = re.match(rb"P6\s+(\d+)\s+(\d+)\s+255\s", held)
    wide, high, dots = int(head[1]), int(head[2]), held[head.end():]
    rows = b"".join(b"\0" + dots[y * wide * 3:(y + 1) * wide * 3] for y in range(high))

    def chunk(kind, body):
        return struct.pack(">I", len(body)) + kind + body + struct.pack(">I", zlib.crc32(kind + body))

    head = struct.pack(">IIBBBBB", wide, high, 8, 2, 0, 0, 0)
    target.write_bytes(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", head) + chunk(b"IDAT", zlib.compress(rows, 9)) + chunk(b"IEND", b""))


seen, shots, folders = pathlib.Path(sys.argv[1]), pathlib.Path(sys.argv[2]), sys.argv[3:]
emulated, built = table(shots / "captions.txt"), table(shots / "built.txt")
setups = {"S": "SMK-37 alone", "M": "with an MC-420", "K": "with a KO"}
rows, without, found = [], [], set()
for picture in sorted(seen.glob("*.png")):
    case, setup = picture.stem.rsplit("-", 1)
    found.add(case)
    if case in emulated:
        rows.append(f"{picture.name}\t{emulated[case]} ({setups.get(setup, setup)}; real firmware in the emulator)")
    else:
        without.append(picture.name)
drawn = set()
for folder in folders:
    for picture in sorted(pathlib.Path(folder).glob("*.ppm")):
        name = re.sub(r"^\d+-", "", picture.stem)
        if name not in built:
            continue
        plain = name.replace(" ", "-").replace("'", "")
        target = seen / f"screen-build-{plain}.png"
        png(picture, target)
        if name not in drawn:
            rows.append(f"{target.name}\t{built[name]} (screen build, drawn by the screen's own code on a host)")
        drawn.add(name)
(seen / "captions.txt").write_text("\n".join(rows) + "\n")
missing = sorted(set(emulated) - found) + sorted(set(built) - drawn)
print(f"{len(rows)} pictures captioned; without caption: {without}; without picture: {missing}")
sys.exit(1 if without or missing else 0)

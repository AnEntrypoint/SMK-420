import pathlib, sys

seen, captions = pathlib.Path(sys.argv[1]), pathlib.Path(sys.argv[2])
said = dict(line.split("\t", 1) for line in captions.read_text().splitlines())
setups = {"S": "SMK-37 alone", "M": "with an MC-420", "K": "with a KO"}
rows, without = [], []
for picture in sorted(seen.glob("*.png")):
    case, setup = picture.stem.rsplit("-", 1)
    if case in said:
        rows.append(f"{picture.name}\t{said[case]} ({setups.get(setup, setup)}; real firmware in the emulator)")
    else:
        without.append(picture.name)
(seen / "captions.txt").write_text("\n".join(rows) + "\n")
missing = sorted(set(said) - {p.stem.rsplit("-", 1)[0] for p in seen.glob("*.png")})
print(f"{len(rows)} pictures captioned; without caption: {without}; without picture: {missing}")
sys.exit(1 if without or missing else 0)

import pathlib, re, sys

folder, kind = pathlib.Path(sys.argv[1]), sys.argv[2]
EDGES = ["E" + format(at, "05x") for at in (0x0, 0x3FFF, 0xC0000, 0xC1000, 0xC1FFF, 0xC2000, 0xEA000, 0xEAFFF, 0xF4000, 0xFF000, 0xFFFFF)]
RED = {
    "torn": ["D8", "S10"],
    "edges": EDGES,
    "before": ["A2", "A3", "A4", "A5", "A6", "K11"],
    "broken": ["D1", "K10"],
}
lines = [l.strip() for f in sorted(folder.glob("play-*.txt")) for l in f.read_text(errors="replace").splitlines()]
failed = [l for l in lines if l.startswith("FAIL")]
passed = [l for l in lines if l.startswith("ok")]
marks = lambda part: {m for l in part for m in re.findall(r"\b(?:[ADKSW]\d+|E[0-9a-f]{5})\b", l[:20])}
if kind in RED:
    blind = [m for m in RED[kind] if m not in marks(failed)]
    HALF = ("D8 no half written application is started", "D8 the application starts only when it is whole")
    if kind == "torn" and "D8" not in blind and not any(h in l for l in failed for h in HALF):
        blind.append("D8")
    print("red as it must be:", [m for m in RED[kind] if m not in blind])
    print("BLIND:", blind)
    sys.exit(bool(blind))
print(len(passed), "hold,", len(failed), "do not")
for l in failed:
    print(l)
sys.exit(bool(failed) or len(passed) < 20)

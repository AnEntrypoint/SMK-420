import pathlib, re, sys

folder, kind = pathlib.Path(sys.argv[1]), sys.argv[2]
RED = {
    "before": ["A2", "A3", "A4", "A5", "A6", "K11"],
    "broken": ["D1", "K10"],
}
lines = [l.strip() for f in sorted(folder.glob("play-*.txt")) for l in f.read_text(errors="replace").splitlines()]
failed = [l for l in lines if l.startswith("FAIL")]
passed = [l for l in lines if l.startswith("ok")]
marks = lambda part: {m for l in part for m in re.findall(r"\b[ADKSW]\d+\b", l[:20])}
if kind in RED:
    blind = [m for m in RED[kind] if m not in marks(failed)]
    print("red as it must be:", [m for m in RED[kind] if m not in blind])
    print("BLIND:", blind)
    sys.exit(bool(blind))
print(len(passed), "hold,", len(failed), "do not")
for l in failed:
    print(l)
sys.exit(bool(failed) or len(passed) < 20)

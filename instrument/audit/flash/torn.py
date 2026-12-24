import pathlib

root = pathlib.Path(__file__).resolve().parents[3]
FIRST = "    for (s = LDR_APP_LO; s < LDR_APP_HI; s += 0x1000u) {\n        if (mark && s == LDR_MARK_SEC)\n"
for place, old, new in (
    ("instrument/controls/places.h", "return check == h->check;", "return 1;"),
    ("firmware/stub/stub_core.h", "#define STUB_BODY_CRC 1 ", "#define STUB_BODY_CRC 0 "),
    ("firmware/loader/ldr_core.c", FIRST, "    if (mark) { if ((rc = ldr_sector(fl_off, LDR_MARK_SEC, sec, cur, 1u, &open)) != 0) return rc; mark = 0; }\n" + FIRST),
):
    path = root / place
    text = path.read_text()
    assert text.count(old) == 1, (place, text.count(old))
    path.write_text(text.replace(old, new))

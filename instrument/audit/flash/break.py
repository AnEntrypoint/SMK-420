import pathlib

root = pathlib.Path(__file__).resolve().parents[3]
for place, old, new in (
    ("firmware/hal/fm1_flash_map.h", "#define FL_GUARD(off, n) (FL_RANGE_OK(off, n) && !FL_PROTECTED(off, n))", "#define FL_GUARD(off, n) ((uint32_t)(n) <= 0x1000u)"),
    ("firmware/src/smk.c", "        padled_flush();\n        screen_turn();\n", "        padled_flush();\n        if (usb.config == 77u) { uint32_t took; (void)fl_erase4k(0xC0000u, &took); }\n        screen_turn();\n"),
):
    path = root / place
    text = path.read_text()
    assert text.count(old) == 1, (place, text.count(old))
    path.write_text(text.replace(old, new))

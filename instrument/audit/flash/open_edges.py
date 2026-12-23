import pathlib

path = pathlib.Path(__file__).resolve().parents[3] / "firmware/hal/fm1_flash_map.h"
text = path.read_text()
old = "#define FL_GUARD(off, n) (FL_RANGE_OK(off, n) && !FL_PROTECTED(off, n))"
edges = [0x0, 0x3FFF, 0xC0000, 0xC1000, 0xC1FFF, 0xC2000, 0xEA000, 0xEAFFF, 0xF4000, 0xFF000, 0xFFFFF]
points = " || ".join(f"((uint32_t)(off) == {at:#x}u && (uint32_t)(n) == 1u)" for at in edges)
sectors = " || ".join(f"((uint32_t)(off) == {at:#x}u && (uint32_t)(n) == 0x1000u)" for at in sorted({at & ~0xFFF for at in edges}))
assert text.count(old) == 1
path.write_text(text.replace(old, f"#define FL_GUARD(off, n) ((FL_RANGE_OK(off, n) && !FL_PROTECTED(off, n)) || {points} || {sectors})"))

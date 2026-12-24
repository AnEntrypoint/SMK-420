import ast
import pathlib
import re
import struct

SOURCE = pathlib.Path(__file__).resolve().parents[1] / "tools" / "build.py"
tree = ast.parse(SOURCE.read_text())
wanted = [n for n in tree.body if isinstance(n, ast.FunctionDef) and n.name == "unchecked_data"]
space = {"re": re, "struct": struct, "APP_XIP": 0x1000}
exec(compile(ast.Module(wanted, []), str(SOURCE), "exec"), space)
AT = {"smkx_want": 0x1000, "res_want": 0x100C}


def stops(tail, resources, syms):
    image = struct.pack("<6I", 0x54575853, tail, 0, 0x544E5752, resources, 0)
    try:
        space["unchecked_data"](image, AT.__getitem__, syms)
    except SystemExit:
        return True
    return False


assert not stops(0, 0, "")
assert stops(4, 0, "")
assert stops(0, 4, "")
assert stops(4, 4, "01 l O .bss 00000001 smkx_ok\n")
assert not stops(4, 4, "01 l O .bss 00000001 smkx_ok\n02 l O .bss 00000001 res_open.12\n")
print("data nobody checks stops the build")

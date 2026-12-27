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


def guards(nodes, held):
    for node in nodes:
        if isinstance(node, ast.If):
            yield from guards(node.body, held + [ast.unparse(node.test)])
            yield from guards(node.orelse, held + ["not " + ast.unparse(node.test)])
        elif any(isinstance(n, ast.Call) and getattr(n.func, "id", None) == "unchecked_data" for n in ast.walk(node)):
            yield held


build = next(n for n in tree.body if isinstance(n, ast.FunctionDef) and n.name == "build_app")
assert list(guards(build.body, [])) == [["BOARD == 'smk37'"]], "every SMK-37 build is held to it"
print("data nobody checks stops the build")

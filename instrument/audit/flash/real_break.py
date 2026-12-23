import pathlib, sys

path = pathlib.Path(sys.argv[1]) / "instrument/controls/places.h"
text = path.read_text()
assert text.count("return check == h->check;") == 1
path.write_text(text.replace("return check == h->check;", "return 1;"))

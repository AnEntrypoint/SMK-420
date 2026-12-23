import pathlib, sys

path = pathlib.Path(sys.argv[1]) / "instrument/controls/places.h"
text = path.read_text()
PAGES_DONE = "    if (!w->failed && w->at % PAGE_BYTES) writer_page(w);\n"
HEADS_DONE = "    uint32_t serial = p->newest + 1u;\n    places_find(p, f);\n"
AGAIN = """    for (uint32_t n = 0; n < parts; n++) (void)f->erase(f->self, sector_at(w->sector[n]));
"""
PAGES_LAST = """    static flash_t pages_only;
    pages_only = *f;
    pages_only.erase = stays_as_it_is;
    w->flash = &pages_only;
    w->at = w->part = 0;
    w->bytes = 0;
    say(self, w);
    if (!w->failed && w->at % PAGE_BYTES) writer_page(w);
"""
for old, new in (
    (PAGES_DONE, PAGES_DONE + AGAIN),
    (HEADS_DONE, PAGES_LAST + HEADS_DONE),
    ("return check == h->check;", "return 1;"),
    ("typedef void (*says_t)", "static int stays_as_it_is(void *self, uint32_t sector) { (void)self; (void)sector; return 0; }\ntypedef void (*says_t)"),
):
    assert text.count(old) == 1, (old, text.count(old))
    text = text.replace(old, new)
path.write_text(text)

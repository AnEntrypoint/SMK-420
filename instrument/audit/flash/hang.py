import pathlib, sys

CHANGES = {
    "data": ("instrument/controls/places.h", "return check == h->check;", "return 1;"),
    "usb": ("firmware/src/usb.c", "static void usb_start(void)\n{\n", "volatile uint32_t audit_reached;\nstatic void usb_start(void)\n{\n    audit_reached = 0x51C4ED1Au;\n    while (audit_reached) __asm__ volatile(\"\" ::: \"memory\");\n"),
    "second": ("firmware/hal/fm1_multicore.h", "void __attribute__((section(\".dsp_text\"), noreturn, used)) fm1_core1_main(void)\n{\n", "volatile uint32_t audit_reached;\nvoid __attribute__((section(\".dsp_text\"), noreturn, used)) fm1_core1_main(void)\n{\n    audit_reached = 0x51C4ED1Au;\n    while (audit_reached) __asm__ volatile(\"\" ::: \"memory\");\n"),
    "dead": ("firmware/src/smk.c", "void fm1_cstart(void)\n{\n    uint32_t *s, *d, p3, src, wdt;\n", "void fm1_cstart(void)\n{\n    uint32_t *s, *d, p3, src, wdt;\n    volatile uint32_t stays = 1;\n    while (stays) __asm__ volatile(\"\" ::: \"memory\");\n"),
}
for name in sys.argv[2:]:
    where, old, new = CHANGES[name]
    path = pathlib.Path(sys.argv[1]) / where
    text = path.read_text()
    assert text.count(old) == 1, name
    path.write_text(text.replace(old, new))

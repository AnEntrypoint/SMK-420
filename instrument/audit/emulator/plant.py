import pathlib
import sys

firmware = pathlib.Path(sys.argv[1]) / "firmware/src"


def into(name, anchor, before, inside):
    path = firmware / name
    text = path.read_text()
    if text.count(anchor) != 1:
        sys.exit(f"{name}: {text.count(anchor)} places for {anchor!r}")
    path.write_text(text.replace(anchor, before + anchor + inside))


if sys.argv[2:] == ["counts"]:
    into("smk.c", "static int power_was_away(uint32_t p3, uint32_t src) { ", "", "(void)p3; (void)src; return 0; ")
    print("planted: switching off and on counts as a failed start")
    sys.exit()

if sys.argv[2:] == ["feeds"]:
    into("smk.c", "    fm1_timer5_ack();\n", "", "    fm1_wdt_feed();\n")
    print("planted: the timer feeds the watchdog")
    sys.exit()

into("instrument.c", "static void job_timed(snd_rig_t *r, uint32_t job, uint32_t core)\n{\n", """
volatile uint32_t planted_shared;
volatile uint8_t planted_small[5];
volatile uint8_t planted_next[8];
volatile uint32_t planted_both;
volatile uint32_t planted_keep;
static __attribute__((noinline)) void planted_race(void) { planted_shared++; }
static __attribute__((noinline)) void planted_beyond(uint32_t n) { for (uint32_t i = 0; i < n; i++) planted_small[i] = (uint8_t)i; }
static __attribute__((noinline)) void planted_unset(void) { volatile uint32_t room[8]; __asm__ volatile("" ::: "memory"); if (room[3] > 5u) planted_keep++; }
""", "    planted_race();\n")
into("smk.c", "void fm1_timer5_irq(void)\n{\n", """
static __attribute__((noinline)) void planted_interrupts(void) { planted_both++; }
static __attribute__((noinline)) void planted_loses(void) { for (uint32_t i = 0; i < 2000u; i++) { uint32_t was = planted_both; __asm__ volatile("" ::: "memory"); planted_both = was + 1u; } }
""", "    planted_interrupts();\n")
into("smk.c", "static void screen_turn(int seen)\n{\n", "", "    planted_beyond(9);\n    planted_unset();\n    planted_loses();\n")
into("smk.c", "static void audio_block(int32_t *out, uint32_t n)\n{\n    instrument_block(out, n);\n", """
uint32_t planted_leftover __attribute__((section(".noinit")));
""", "    out[0] ^= (int32_t)(planted_leftover & 0xFFFFu) << 7;\n")
print("planted")

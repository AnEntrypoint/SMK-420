#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "play.h"

static uint32_t bad, checks;
#define EXPECT(what, ok) do { checks++; if (!(ok) && ++bad < 30) printf("FAIL line %d: %s\n", __LINE__, what); } while (0)

enum { HELD = 512 };
typedef struct { uint32_t tick, note, velocity; } hit_t;
static hit_t got[HELD];
static uint32_t gots;
static void strike(void *self, uint32_t tick, uint32_t note, uint32_t velocity)
{
    (void)self;
    if (gots < HELD) got[gots++] = (hit_t){tick, note, velocity};
}
static uint32_t ons(uint32_t *ticks, uint32_t *notes, uint32_t *velocities, uint32_t most)
{
    uint32_t n = 0;
    for (uint32_t i = 0; i < gots && n < most; i++) if (got[i].velocity) {
        if (ticks) ticks[n] = got[i].tick;
        if (notes) notes[n] = got[i].note;
        if (velocities) velocities[n] = got[i].velocity;
        n++;
    }
    return n;
}

static uint32_t mask_of(const int *steps, uint32_t n)
{
    uint32_t m = 0;
    for (uint32_t i = 0; i < n; i++) m |= 1u << steps[i];
    return m;
}

static void scales(void)
{
    static const int MINOR[] = {0, 2, 3, 5, 7, 8, 10}, PHRYGIAN[] = {0, 1, 3, 5, 7, 8, 10}, DORIAN[] = {0, 2, 3, 5, 7, 9, 10}, HARMONIC[] = {0, 2, 3, 5, 7, 8, 11},
        PENTA[] = {0, 3, 5, 7, 10}, MAJOR[] = {0, 2, 4, 5, 7, 9, 11}, BLUES[] = {0, 3, 5, 6, 7, 10}, WHOLE[] = {0, 2, 4, 6, 8, 10};
    const uint32_t want[SCALES] = {mask_of(MINOR, 7), mask_of(PHRYGIAN, 7), mask_of(DORIAN, 7), mask_of(HARMONIC, 7), mask_of(PENTA, 5), mask_of(MAJOR, 7), mask_of(BLUES, 6), mask_of(WHOLE, 6)};
    for (uint32_t s = 0; s < SCALES; s++) for (uint32_t root = 0; root < 12; root++) for (uint32_t note = 24; note < 48; note++) {
        uint32_t low = note;
        while (!(want[s] >> (low + 12u - root) % 12u & 1u)) low--;
        EXPECT("a note goes down to the nearest one of the scale", scale_fit(s, root, note) == low);
    }
    EXPECT("the lowest note stays", scale_fit(0, 1, 0) == 0);
    EXPECT("one step up in minor", scale_step(0, 0, 60, 1) == 62);
    EXPECT("two steps up in minor", scale_step(0, 0, 60, 2) == 63);
    EXPECT("one step down in minor", scale_step(0, 0, 60, -1) == 58);
    EXPECT("no step", scale_step(0, 0, 60, 0) == 60);
    EXPECT("two steps in D major", scale_step(5, 2, 62, 2) == 66);
    EXPECT("from outside the scale to the next in it", scale_step(5, 2, 60, 1) == 61);
    EXPECT("the top is the end", scale_step(0, 0, 126, 5) == 127);
    EXPECT("the bottom is the end", scale_step(0, 0, 1, -5) == 0);
}

static int chord_is(uint32_t chord, uint32_t inversion, uint32_t spread, uint32_t root, const int *want, uint32_t n)
{
    uint8_t out[CHORD_NOTES + 1];
    if (chord_notes(chord, inversion, spread, root, out) != n) return 0;
    for (uint32_t i = 0; i < n; i++) if (out[i] != (uint8_t)want[i]) return 0;
    return 1;
}

static void chords(void)
{
    static const int SHAPES[CHORDS][CHORD_NOTES] = {{0, 3, 7}, {0, 4, 7}, {0, 3, 7, 10}, {0, 4, 7, 11}, {0, 3, 7, 10, 14}, {0, 2, 7}, {0, 5, 7}, {0, 3, 6}, {0, 7, 12}, {0, 12, 24}, {0, 5, 10, 15}, {0, 7, 15, 26}};
    static const uint32_t SIZE[CHORDS] = {3, 3, 4, 4, 5, 3, 3, 3, 3, 3, 4, 4};
    for (uint32_t c = 0; c < CHORDS; c++) {
        int want[CHORD_NOTES];
        for (uint32_t i = 0; i < SIZE[c]; i++) want[i] = 48 + SHAPES[c][i];
        EXPECT("the chord as named", chord_is(c, 0, 0, 48, want, SIZE[c]));
    }
    static const int ONE[] = {72, 64, 67}, TWO[] = {72, 76, 67}, WIDE[] = {60, 76, 67}, WIDER[] = {60, 88, 67}, TOP[] = {120, 124, 127}, OVER[] = {124, 116, 119};
    EXPECT("first inversion", chord_is(1, 1, 0, 60, ONE, 3));
    EXPECT("second inversion", chord_is(1, 2, 0, 60, TWO, 3));
    EXPECT("spread lifts every other note", chord_is(1, 0, 1, 60, WIDE, 3));
    EXPECT("spread by two octaves", chord_is(1, 0, 2, 60, WIDER, 3));
    EXPECT("127 is still a note", chord_is(1, 0, 0, 120, TOP, 3));
    EXPECT("past the top an octave lower", chord_is(1, 0, 0, 124, OVER, 3));
}

static arp_t a;
static void arp_of(uint32_t direction, uint32_t octaves)
{
    arp_start(&a, 7);
    a.direction = (uint8_t)direction;
    a.octaves = (uint8_t)octaves;
    arp_press(&a, 67, 100);
    arp_press(&a, 60, 90);
    arp_press(&a, 64, 80);
}
static int next_is(const int *want, uint32_t n)
{
    int ok = 1;
    for (uint32_t i = 0; i < n; i++) {
        gots = 0;
        arp_strike(&a, i * 240u, 0, strike, 0);
        uint32_t note = 0;
        ok &= ons(0, &note, 0, 1) == 1 && note == (uint32_t)want[i];
    }
    return ok;
}

static void arp_order(void)
{
    arp_start(&a, 0);
    EXPECT("the bass pulse has one octave", a.octaves == 1 && a.rate == 0 && a.gate == 128 && !a.latch);
    arp_start(&a, 7);
    EXPECT("a rate arpeggio has two octaves", a.octaves == 2 && a.rate == 7 && a.gate == 128);
    static const int UP[] = {60, 64, 67, 60}, DOWN[] = {67, 64, 60, 67}, BOTH[] = {60, 64, 67, 64, 60, 64}, PLAYED[] = {67, 60, 64, 67},
        UP2[] = {60, 64, 67, 72, 76, 79, 60}, DOWN2[] = {79, 76, 72, 67, 64, 60, 79}, BOTH2[] = {60, 64, 67, 72, 76, 79, 76, 72, 67, 64, 60, 64}, PLAYED2[] = {67, 60, 64, 79, 72, 76};
    arp_of(ARP_UP, 1); EXPECT("up", next_is(UP, 4));
    arp_of(ARP_DOWN, 1); EXPECT("down", next_is(DOWN, 4));
    arp_of(ARP_BOTH, 1); EXPECT("up and down", next_is(BOTH, 6));
    arp_of(ARP_PLAYED, 1); EXPECT("as played", next_is(PLAYED, 4));
    arp_of(ARP_UP, 2); EXPECT("up two octaves", next_is(UP2, 7));
    arp_of(ARP_DOWN, 2); EXPECT("down two octaves", next_is(DOWN2, 7));
    arp_of(ARP_BOTH, 2); EXPECT("up and down two octaves", next_is(BOTH2, 12));
    arp_of(ARP_PLAYED, 2); EXPECT("as played two octaves", next_is(PLAYED2, 6));
    arp_start(&a, 7); a.octaves = 1; a.direction = ARP_BOTH; arp_press(&a, 50, 70);
    static const int ALONE[] = {50, 50, 50};
    EXPECT("one note up and down", next_is(ALONE, 3));
    arp_of(ARP_RANDOM, 1);
    uint32_t seen = 0, other = 0, last = 0;
    for (uint32_t n = 0; n < 64; n++) {
        gots = 0;
        arp_strike(&a, n * 240u, 0, strike, 0);
        uint32_t note = 0;
        (void)ons(0, &note, 0, 1);
        EXPECT("random stays among the held", note == 60 || note == 64 || note == 67);
        seen |= note == 60 ? 1u : note == 64 ? 2u : 4u;
        static const uint32_t ROUND[3] = {60, 64, 67};
        other += note != ROUND[n % 3u];
        last = note;
    }
    EXPECT("random reaches all of them in no fixed round", seen == 7u && other > 16u && last);
}

static void arp_hands(void)
{
    arp_of(ARP_PLAYED, 1);
    uint32_t v[3], n[3];
    gots = 0;
    for (uint32_t i = 0; i < 3; i++) arp_strike(&a, i * 240u, 0, strike, 0);
    EXPECT("each note keeps its strength", ons(0, n, v, 3) == 3 && v[0] == 100 && v[1] == 90 && v[2] == 80);
    arp_press(&a, 60, 50);
    EXPECT("a note is held once", a.count == 3 && a.down == 4);
    arp_release(&a, 60);
    EXPECT("released, the others stay in order", a.count == 2 && a.note[0] == 67 && a.note[1] == 64 && a.velocity[0] == 100 && a.velocity[1] == 80 && a.down == 3);
    arp_release(&a, 67);
    EXPECT("the first goes", a.count == 1 && a.note[0] == 64 && a.velocity[0] == 80);
    arp_release(&a, 64);
    arp_release(&a, 64);
    EXPECT("no finger is down below none", a.down == 0 && a.count == 0);

    arp_of(ARP_UP, 1);
    static const int TWO[] = {60, 64}, AGAIN[] = {60};
    EXPECT("two of three", next_is(TWO, 2));
    arp_release(&a, 67); arp_release(&a, 60); arp_release(&a, 64);
    arp_press(&a, 67, 100); arp_press(&a, 60, 100); arp_press(&a, 64, 100);
    EXPECT("a new chord starts at its bottom", next_is(AGAIN, 1));

    arp_start(&a, 7); a.octaves = 1;
    arp_press(&a, 60, 100); arp_press(&a, 64, 100);
    static const int FIRST[] = {60}, ADDED[] = {64, 67};
    EXPECT("starts low", next_is(FIRST, 1));
    arp_press(&a, 67, 100);
    EXPECT("an added note does not start it over", next_is(ADDED, 2));

    arp_start(&a, 7); a.latch = 1; a.octaves = 1;
    arp_press(&a, 60, 100); arp_press(&a, 64, 100);
    arp_release(&a, 60);
    arp_press(&a, 67, 100);
    EXPECT("latched, a finger still down adds", a.count == 3 && a.down == 2);
    arp_release(&a, 64); arp_release(&a, 67);
    EXPECT("latched, it plays on without a finger", a.count == 3 && a.down == 0);
    static const int ONE[] = {60};
    EXPECT("the latched round", next_is(ONE, 1));
    arp_press(&a, 72, 100);
    static const int NEW[] = {72, 72};
    EXPECT("the next first finger starts a new chord", a.count == 1 && a.down == 1 && next_is(NEW, 2));

    arp_start(&a, 7);
    for (uint32_t i = 0; i < 17; i++) arp_press(&a, 40 + i, 100);
    EXPECT("sixteen notes at most", ARP_NOTES == 16 && a.count == 16 && a.note[15] == 55);
}

static void arp_sound(void)
{
    arp_start(&a, 7); a.octaves = 1;
    arp_press(&a, 60, 100);
    a.accent = 80;
    uint32_t v[3], n[3];
    gots = 0;
    for (uint32_t s = 0; s < 3; s++) arp_strike(&a, s * 240u, s, strike, 0);
    EXPECT("every second step is softer by the accent", ons(0, 0, v, 3) == 3 && v[0] == 100 && v[1] == 50 && v[2] == 100);
    EXPECT("each ends the one before", gots == 5 && got[1].velocity == 0 && got[1].note == 60 && got[1].tick == 240);
    a.velocity[0] = 1; a.accent = 127; gots = 0;
    arp_strike(&a, 720, 1, strike, 0);
    EXPECT("never silent by the accent", ons(0, 0, v, 1) == 1 && v[0] == 1);
    a.transpose = 12; gots = 0;
    arp_strike(&a, 960, 0, strike, 0);
    EXPECT("transposed", ons(0, n, 0, 1) == 1 && n[0] == 72 && a.sounding == 73);
    a.note[0] = 115; gots = 0;
    arp_strike(&a, 1200, 0, strike, 0);
    EXPECT("127 sounds", ons(0, n, 0, 1) == 1 && n[0] == 127);
    a.note[0] = 116; gots = 0;
    arp_strike(&a, 1440, 0, strike, 0);
    EXPECT("past the top nothing, the last one ends", gots == 1 && got[0].velocity == 0 && got[0].note == 127 && !a.sounding);
    a.note[0] = 12; a.transpose = -12; gots = 0;
    arp_strike(&a, 1680, 0, strike, 0);
    EXPECT("note 0 sounds", ons(0, n, 0, 1) == 1 && n[0] == 0);
    a.note[0] = 11; gots = 0;
    arp_strike(&a, 1920, 0, strike, 0);
    EXPECT("below the bottom nothing", ons(0, n, 0, 1) == 0 && !a.sounding);
    a.note[0] = 60; a.transpose = 0; a.gate = 1; a.rate = 10; gots = 0;
    arp_strike(&a, 2000, 0, strike, 0);
    EXPECT("the shortest gate is still a tick", a.off_at == 2001);
    gots = 0;
    arp_clear(&a, 2100, strike, 0);
    EXPECT("cleared: it ends and forgets", gots == 1 && got[0].tick == 2100 && got[0].velocity == 0 && got[0].note == 60 && !a.count && !a.down && !a.sounding);
    gots = 0;
    arp_quiet(&a, 2200, strike, 0);
    EXPECT("nothing to end twice", !gots);
}

static void arp_time(void)
{
    static const uint32_t EVERY[ARP_RATES] = {240, 3840, 1920, 960, 640, 480, 320, 240, 160, 120, 80};
    uint32_t t[8];
    for (uint32_t r = 1; r < ARP_RATES; r++) {
        arp_start(&a, r); a.on = 1; arp_press(&a, 60, 100);
        gots = 0;
        arp_run(&a, 0, 0, 2u * EVERY[r] + 1u, strike, 0);
        EXPECT("its rate", ons(t, 0, 0, 8) == 3 && t[0] == 0 && t[1] == EVERY[r] && t[2] == 2u * EVERY[r]);
    }
    arp_start(&a, 0); a.on = 1; arp_press(&a, 40, 100);
    gots = 0;
    for (uint32_t at = 0; at < 1200; at += 8) arp_run(&a, 0, at, at + 8, strike, 0);
    EXPECT("the bass pulse: three sixteenths between the kicks", ons(t, 0, 0, 8) == 3 && t[0] == 240 && t[1] == 480 && t[2] == 720);

    arp_start(&a, 7); a.on = 1; arp_press(&a, 60, 100);
    gots = 0;
    for (uint32_t at = 0; at < 480; at += 8) arp_run(&a, 0, at, at + 8, strike, 0);
    EXPECT("half gate", gots == 4 && got[0].tick == 0 && got[0].velocity && got[1].tick == 120 && !got[1].velocity && got[2].tick == 240 && got[2].velocity && got[3].tick == 360 && !got[3].velocity);

    arp_start(&a, 7); a.on = 1; arp_press(&a, 60, 100);
    gots = 0;
    arp_run(&a, 0, 0, 120, strike, 0);
    EXPECT("an end due on the edge waits", gots == 1);
    arp_run(&a, 0, 200, 208, strike, 0);
    EXPECT("an end overdue comes at once", gots == 2 && got[1].tick == 200 && !got[1].velocity);

    arp_start(&a, 7); a.on = 1; arp_press(&a, 60, 100);
    arp_run(&a, 0, 0, 8, strike, 0);
    a.on = 0; gots = 0;
    arp_run(&a, 0, 8, 1000, strike, 0);
    EXPECT("off: only the sounding one ends", gots == 1 && !got[0].velocity && got[0].tick == 120);

    static const uint32_t RATE[3] = {7, 8, 3}, FOUR[3][4] = {{0, 300, 480, 780}, {0, 200, 320, 520}, {0, 960, 1920, 2880}};
    for (uint32_t k = 0; k < 3; k++) {
        arp_start(&a, RATE[k]); a.on = 1; a.swing = 60; arp_press(&a, 60, 100);
        gots = 0;
        arp_run(&a, 0, 0, FOUR[k][3] + 1u, strike, 0);
        EXPECT("swing moves every second short step only", ons(t, 0, 0, 8) == 4 && t[0] == FOUR[k][0] && t[1] == FOUR[k][1] && t[2] == FOUR[k][2] && t[3] == FOUR[k][3]);
    }
    arp_start(&a, 7); a.on = 1; arp_press(&a, 60, 100);
    gots = 0;
    arp_run(&a, 1000, 1100, 1721, strike, 0);
    EXPECT("counted from the top", ons(t, 0, 0, 8) == 3 && t[0] == 1240 && t[1] == 1480 && t[2] == 1720);
    gots = 0;
    arp_run(&a, 1000, 1960, 1960, strike, 0);
    EXPECT("nothing in an empty stretch", ons(t, 0, 0, 8) == 0);
}

static repeat_t r;
static uint32_t heard, loud;
static void run_bar(uint32_t drum, uint32_t bar)
{
    gots = 0;
    heard = loud = 0;
    for (uint32_t at = bar * 3840u; at < (bar + 1u) * 3840u; at += 240) repeat_run(&r, 0, at, at + 240, strike, 0);
    for (uint32_t i = 0; i < gots; i++) if (got[i].note == drum) {
        uint32_t place = got[i].tick % 3840u / 240u;
        heard |= 1u << place;
        if (got[i].velocity == 100) loud |= 1u << place;
        else EXPECT("soft is softer by the accent", got[i].velocity == 50);
    }
}
static void fresh_repeat(void) { memset(&r, 0, sizeof r); r.on = 1; r.accent = 80; }

static void repeats(void)
{
    static const uint16_t STEPS[DRUM_KEYS] = {0x1111, 0x9249, 0x1010, 0x1010, 0x4000, 0x4924, 0xFFFF, 0x2492, 0xFFFF, 0xA400, 0x4444, 0x5555};
    static const uint16_t LOUD[DRUM_KEYS] = {0x1111, 0x0049, 0x1010, 0x1010, 0x4000, 0x0104, 0x4444, 0x0410, 0x4444, 0x2000, 0x4444, 0x1111};
    for (uint32_t d = 0; d < DRUM_KEYS; d++) for (uint32_t bar = 0; bar < 2; bar++) {
        fresh_repeat();
        repeat_press(&r, d, 100);
        run_bar(d, bar);
        EXPECT("the drum's own beat", heard == STEPS[d]);
        EXPECT("its weight", loud == (uint32_t)(STEPS[d] & LOUD[d]));
    }
    fresh_repeat();
    repeat_press(&r, 6, 100); repeat_press(&r, 10, 100);
    run_bar(6, 0);
    EXPECT("the closed one leaves the open one room", heard == 0x3333u);
    run_bar(10, 0);
    EXPECT("the open one plays", heard == 0x4444u);
    r.steps[6] = 0xFFFF;
    run_bar(6, 0);
    EXPECT("a kit's own pulse stands as written", heard == 0xFFFFu);
    fresh_repeat();
    r.steps[2] = 0x0005;
    repeat_press(&r, 2, 100);
    run_bar(2, 0);
    EXPECT("a kit's pulse, weight on the beats", heard == 0x0005u && loud == 0x0001u);

    static const uint32_t EVERY[REPEAT_RATES] = {240, 960, 640, 480, 320, 240, 160, 120, 80};
    uint32_t t[8], v[8];
    for (uint32_t rate = 1; rate < REPEAT_RATES; rate++) {
        fresh_repeat(); r.rate = (uint8_t)rate;
        repeat_press(&r, 0, 100);
        gots = 0;
        repeat_run(&r, 0, 0, 2u * EVERY[rate] + 1u, strike, 0);
        EXPECT("the fixed rate, every second softer", ons(t, 0, v, 8) == 3 && t[0] == 0 && t[1] == EVERY[rate] && t[2] == 2u * EVERY[rate] && v[0] == 100 && v[1] == 50 && v[2] == 100);
    }
    static const uint32_t RATE[3] = {5, 6, 1}, THREE[3][3] = {{0, 300, 480}, {0, 200, 320}, {0, 960, 1920}};
    for (uint32_t k = 0; k < 3; k++) {
        fresh_repeat(); r.rate = (uint8_t)RATE[k]; r.swing = 60;
        repeat_press(&r, 0, 100);
        gots = 0;
        repeat_run(&r, 0, 0, THREE[k][2] + 1u, strike, 0);
        EXPECT("swing moves every second short step only", ons(t, 0, 0, 8) == 3 && t[0] == THREE[k][0] && t[1] == THREE[k][1] && t[2] == THREE[k][2]);
    }
    fresh_repeat(); r.rate = 5;
    repeat_press(&r, 0, 100);
    gots = 0;
    repeat_run(&r, 1000, 1100, 1481, strike, 0);
    EXPECT("counted from the top", ons(t, 0, 0, 8) == 2 && t[0] == 1240 && t[1] == 1480);
    r.velocity[0] = 1; r.accent = 127; gots = 0;
    repeat_run(&r, 0, 240, 241, strike, 0);
    EXPECT("never silent by the accent", ons(0, 0, v, 1) == 1 && v[0] == 1);

    fresh_repeat();
    repeat_press(&r, 3, 100); repeat_press(&r, 5, 100);
    repeat_release(&r, 3);
    EXPECT("lift a finger and that drum drops out", repeat_playing(&r) == 1u << 5);
    r.on = 0;
    EXPECT("off, nothing", !repeat_playing(&r));
    fresh_repeat(); r.latch = 1;
    repeat_press(&r, 2, 100); repeat_press(&r, 4, 100);
    repeat_release(&r, 2); repeat_release(&r, 4);
    EXPECT("latched they go on", repeat_playing(&r) == (1u << 2 | 1u << 4));
    repeat_press(&r, 2, 100);
    EXPECT("struck again it ends", repeat_playing(&r) == 1u << 4);
    for (uint32_t k = 0; k < RATE_KEYS; k++) EXPECT("the eight rate keys in order", RATE_OF_KEY[k] == k + 1u);
}

int main(void)
{
    scales();
    chords();
    arp_order();
    arp_hands();
    arp_sound();
    arp_time();
    repeats();
    printf("audit play: %u of %u checks failed\n", bad, checks);
    return bad != 0;
}

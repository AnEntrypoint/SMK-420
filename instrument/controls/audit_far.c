/* SPDX-License-Identifier: GPL-3.0-only */
#include <stdio.h>
#include "far.h"

static uint32_t bad;
#define EXPECT(ok) do { if (!(ok) && ++bad < 30) printf("FAIL line %d\n", __LINE__); } while (0)

static far_t f;

static int told(uint32_t type, const uint8_t *payload, uint32_t count, uint32_t now)
{
    uint8_t frame[64] = {0xF0, 0x7D, 0x4D, 0x34, 0x01, (uint8_t)type};
    for (uint32_t i = 0; i < count; i++) frame[6 + i] = payload[i];
    frame[6 + count] = 0xF7;
    return far_message(&f, frame, 7 + count, now);
}
#define TOLD(type, now, ...) told(type, (const uint8_t[]){__VA_ARGS__}, sizeof (const uint8_t[]){__VA_ARGS__}, now)

static int32_t wide(uint32_t seven) { return seven < 64u ? (int32_t)seven * 128 : 8192 + (int32_t)(seven - 64u) * 8191 / 63; }

static void the_base_state(void)
{
    memset(&f, 0xA5, sizeof f);
    far_start(&f);
    EXPECT(f.picked == 255 && f.text_of == 255);
    EXPECT(f.page_told == PAGE_FIXED && f.page_held == PAGE_FIXED);
    EXPECT(f.sound_number == 127 && f.kit_number == 127);
    EXPECT(f.synth[K7] == 8192 && f.synth[K8] == 8192 && !f.synth[K1]);
    EXPECT(f.value[PAGE_FIXED][K4] == 0 && f.value[PAGE_FIXED][K6] == 16383 && f.value[PAGE_SHAPES][F4] == job_base(job_at(PAGE_SHAPES, SIDE_MC420, F4)));
    EXPECT(FAR_PARTS == 128 && FAR_NUMBERS == 50 && sizeof f.number == 50 && sizeof f.dial == 12 && sizeof f.not_there == 8 && sizeof f.moves_synth == 5);
    EXPECT(FAR_ANY_BEAT == 1 && FAR_IN1 == 2 && FAR_IN2 == 4);
    EXPECT(FAR_HOLDS_DRUMS == 1 && FAR_HOLDS_KEYS == 2 && FAR_HOLDS_INPUT == 4);
}

static void the_count_runs(void)
{
    far_start(&f);
    f.count = 10; f.rest = 9374; f.at_ms = 1000; f.tempo = 1200;
    EXPECT(far_count(&f, 1000) == 10);
    EXPECT(far_count(&f, 1001) == 11);
    far_start(&f);
    f.tempo = 9375;
    EXPECT(far_count(&f, 59999) == 59999);
    EXPECT(far_count(&f, 70000) == 60000);
    far_runs_to(&f, 70000);
    EXPECT(f.count == 60000 && !f.rest && f.at_ms == 70000);
    far_start(&f);
    f.tempo = 1201;
    far_runs_to(&f, 1000);
    EXPECT(f.count == 128 && f.rest == 1000 && f.at_ms == 1000);
    far_runs_to(&f, 2000);
    EXPECT(f.count == 256 && f.rest == 2000);
}

static void words_and_pairs(void)
{
    static const char *const STATION[] = {"DUB", "DUB 2", "BUILD", "SAMPLER", "CLOUD", "SYNTH", "SYNTH 2", "ARP", "SEQUENCE", "BUILD+", "CLOUD+"};
    for (uint32_t i = 0; i < 11u; i++) EXPECT(far_page_named(STATION[i]) == PAGE_FIXED);
    EXPECT(far_page_named("BIG MOVES") == PAGE_BIG);
    EXPECT(far_page_named("FX") == PAGE_FX);
    EXPECT(far_page_named("A1") == 255 && far_page_named("DU") == 255 && far_page_named("DUBB") == 255 && far_page_named("") == 255);
    char to[FAR_TEXT];
    memset(to, 'z', sizeof to);
    const uint8_t from[14] = {1, 31, 32, 33, 'e', 'f', 'g', 'h', 'i', 'j', 'k', 'l', 'm', 'n'};
    far_text(to, from, 14);
    EXPECT(!memcmp(to, "   !efghij", 11) && to[11] == 'z');
    far_text(to, from + 4, 2);
    EXPECT(!memcmp(to, "ef", 3));
    uint8_t pairs[FAR_LOOPS];
    const uint8_t packed[10] = {1 | 2 << 3, 3 | 4 << 3, 5 | 6 << 3, 7, 0, 0, 0, 0, 0, 4 | 7 << 3};
    far_pairs(pairs, packed);
    EXPECT(pairs[0] == 1 && pairs[1] == 2 && pairs[2] == 3 && pairs[3] == 4 && pairs[4] == 5 && pairs[5] == 6 && pairs[6] == 7 && pairs[7] == 0 && pairs[18] == 4 && pairs[19] == 7);
}

static void the_beat_is_followed(void)
{
    far_start(&f);
    far_beat(&f, 12000, 100 * 16, 0);
    EXPECT(f.ahead == 100 && f.beats == 1);
    far_beat(&f, 12000, 104 * 16, 0);
    EXPECT(f.ahead == 104 && f.beats == 2);
    far_beat(&f, 12000, 100 * 16, 0);
    EXPECT(f.ahead == 104 && f.beats == 3);
    far_beat(&f, 12000, 109 * 16, 0);
    EXPECT(f.ahead == 109 && f.beats == 1);
    far_beat(&f, 12000, 104 * 16, 0);
    EXPECT(f.ahead == 104 && f.beats == 1);
    far_beat(&f, 12001, 104 * 16, 0);
    EXPECT(f.beats == 1);
    far_beat(&f, 12001, 104 * 16, 0);
    EXPECT(f.beats == 2);
    far_start(&f);
    far_beat(&f, 12000, 104 * 16, 0);
    for (uint32_t i = 0; i < 15; i++) far_beat(&f, 12000, 100 * 16, 0);
    EXPECT(f.ahead == 104 && f.beats == 16);
    far_beat(&f, 12000, 100 * 16, 0);
    EXPECT(f.ahead == 100 && f.beats == 16);
    for (uint32_t i = 0; i < 40; i++) far_beat(&f, 12000, 100 * 16, 0);
    EXPECT(f.ahead == 100 && f.beats == 16);
    far_start(&f);
    far_beat(&f, 12000, 8190 * 16, 0);
    far_beat(&f, 12000, 2 * 16, 0);
    EXPECT(f.ahead == 2 && f.beats == 2);
    far_start(&f);
    f.count = 50;
    far_beat(&f, 12000, 100 * 16, 0);
    EXPECT(f.ahead == 50);
}

static void primed(uint32_t now)
{
    far_start(&f);
    f.count = 1000; f.at_ms = now; f.tempo = 1200; f.beats = 1; f.ahead = 10;
}

#define SEVENS(n) (uint8_t)((n) & 127u), (uint8_t)((n) >> 7)

static void times_and_places(void)
{
    primed(5000);
    f.beats = 0;
    EXPECT(TOLD(0x10, 5000, 1, SEVENS(1200u), 0, SEVENS(100u), 2));
    EXPECT(f.flags == 1 && f.tempo == 1200 && f.origin == 900 && f.save == 2);
    primed(5000);
    EXPECT(TOLD(0x10, 5000, 1, SEVENS(1200u), 0, SEVENS(100u), 0, SEVENS(990u)));
    EXPECT(f.origin == 880);
    primed(5000);
    EXPECT(TOLD(0x10, 5000, 1, SEVENS(1200u), 0, SEVENS(100u), 0, SEVENS(968u)));
    EXPECT(f.origin == 858);
    primed(5000);
    EXPECT(TOLD(0x10, 5000, 1, SEVENS(1200u), 0, SEVENS(100u), 0, SEVENS(967u)));
    EXPECT(f.origin == 900);
    primed(5000);
    EXPECT(TOLD(0x10, 5000, 1, SEVENS(1200u), 0, SEVENS(100u), 0, 990u & 127u));
    EXPECT(f.origin == 900);
    primed(5000);
    f.tempo = 0;
    EXPECT(TOLD(0x10, 5000, 2, SEVENS(1200u), 0, SEVENS(100u), 0));
    EXPECT(f.flags == 2 && f.tempo == 0);
    primed(4000);
    EXPECT(TOLD(0x10, 5000, 1, SEVENS(1200u), 0, SEVENS(0u), 0));
    EXPECT(f.count == 1128 && f.at_ms == 5000 && f.origin == 1128);

    primed(5000);
    f.tempo = 0; f.beats = 0;
    EXPECT(TOLD(0x11, 5000, 19, 3, 99, SEVENS(500u), SEVENS(300u)));
    EXPECT(f.volume[19] == 99 && f.length[19] == 500 && f.start[19] == 700);
    primed(5000);
    EXPECT(TOLD(0x11, 5000, 2, 3, 99, SEVENS(500u), SEVENS(300u), SEVENS(990u)));
    EXPECT(f.volume[2] == 99 && f.start[2] == 680);
    EXPECT(TOLD(0x11, 5000, 3, 3, 99, SEVENS(500u), SEVENS(300u), 990u & 127u));
    EXPECT(f.start[3] == 700);
    primed(5000);
    EXPECT(TOLD(0x11, 5000, 20, 3, 55, SEVENS(500u), SEVENS(300u)));
    EXPECT(!f.holds[0] && !f.state[0]);

    primed(5000);
    EXPECT(TOLD(0x1F, 5000, 1, 5, SEVENS(100u), SEVENS(990u)));
    EXPECT(f.pending == 1 && f.pending_loop == 5 && f.pending_at == 1080);
    EXPECT(TOLD(0x1F, 5000, 1, 5, SEVENS(10u), SEVENS(990u)));
    EXPECT(f.pending_at == 1000);
    EXPECT(TOLD(0x1F, 5000, 1, 5, SEVENS(100u), 990u & 127u));
    EXPECT(f.pending_at == 1100);
    EXPECT(TOLD(0x1F, 5000, 1, 5, SEVENS(100u)));
    EXPECT(f.pending_at == 1100);
}

static void the_link_comes_and_goes(void)
{
    far_start(&f);
    uint32_t was = f.revision;
    EXPECT(TOLD(0x01, 100, 0, SEVENS(300u), 0, 0));
    EXPECT(f.there && f.session == 300 && !f.lost && !f.frames && f.heard_ms == 100 && f.revision != was);
    for (uint32_t i = 0; i < 127; i++) EXPECT(TOLD(0x16, 100, 0));
    EXPECT(f.frames == 127);
    EXPECT(TOLD(0x01, 100, 0, SEVENS(300u), 127, 0));
    EXPECT(!f.lost && f.frames == 127);
    EXPECT(TOLD(0x16, 100, 0));
    EXPECT(f.frames == 0);
    EXPECT(TOLD(0x16, 100, 0));
    EXPECT(f.frames == 1);
    f.moves_dials = 5; f.moves_synth[2] = 3;
    was = f.revision;
    EXPECT(TOLD(0x01, 100, 0, SEVENS(300u), 3, 0));
    EXPECT(f.lost && f.moves_dials == 5 && f.revision == was);
    EXPECT(TOLD(0x01, 100, 0, SEVENS(301u), 0, 0));
    EXPECT(!f.frames && f.session == 301 && !f.moves_dials && !f.moves_synth[2] && f.revision != was);
    f.moves_dials = 5; f.moves_synth[4] = 3;
    was = f.revision;
    EXPECT(told(0x0F, 0, 0, 200));
    EXPECT(!f.there && !f.moves_dials && !f.moves_synth[4] && f.revision != was && f.heard_ms == 200);
    EXPECT(TOLD(0x01, 300, 0, SEVENS(301u), 0, 0));
    EXPECT(f.there);
    f.moves_dials = 5;
    was = f.revision;
    far_turn(&f, 3299);
    EXPECT(f.there && f.moves_dials == 5);
    far_turn(&f, 3300);
    EXPECT(!f.there && !f.moves_dials && f.revision != was);
}

static void what_is_refused(void)
{
    far_start(&f);
    uint8_t frame[64] = {0xF0, 0x7D, 0x4D, 0x34, 0x01, 0x0F, 0xF7};
    EXPECT(far_message(&f, frame, 7, 1) == 1);
    EXPECT(far_message(&f, frame, 6, 2) == 0);
    frame[6] = 0x77;
    EXPECT(far_message(&f, frame, 7, 3) == 0);
    frame[6] = 0xF7;
    for (uint32_t i = 0; i < 5; i++) { frame[i] ^= 1; EXPECT(far_message(&f, frame, 7, 4) == 0); frame[i] ^= 1; }
    EXPECT(f.heard_ms == 1);
    uint8_t many[40] = {0};
    EXPECT(told(0x1A, many, 32, 5) == 1);
    EXPECT(told(0x1A, many, 33, 6) == 0);
    many[1] = 0x80;
    EXPECT(told(0x1A, many, 2, 7) == 0);
    EXPECT(f.heard_ms == 5);
    static const uint8_t LEAST[][2] = {
        {0x01, 5}, {0x10, 7}, {0x11, 7}, {0x12, 1}, {0x13, 2}, {0x14, 6}, {0x15, 2}, {0x16, 1}, {0x18, 2}, {0x19, 2},
        {0x1A, 1}, {0x1B, 5}, {0x1C, 10}, {0x1D, 18}, {0x1E, 10}, {0x1F, 4}, {0x21, 2}, {0x22, 7}, {0x23, 2},
    };
    uint8_t zeros[32] = {0};
    for (uint32_t i = 0; i < sizeof LEAST / sizeof LEAST[0]; i++) {
        far_start(&f);
        EXPECT(told(LEAST[i][0], zeros, LEAST[i][1] - 1u, 9) == 0);
        EXPECT(told(LEAST[i][0], zeros, LEAST[i][1], 9) == 1);
    }
    far_start(&f);
    uint32_t was = f.revision;
    EXPECT(told(0x24, zeros, 0, 10) == 1);
    EXPECT(f.revision == was && f.frames == 1 && f.heard_ms == 10);
    EXPECT(told(0x20, zeros, 0, 11) == 1);
    EXPECT(f.revision != was && f.frames == 2);
}

static void what_is_told_is_kept(void)
{
    far_start(&f);
    uint32_t was = f.revision;
    EXPECT(TOLD(0x12, 1000, 32, 'D', 'U', 'B'));
    EXPECT(f.revision != was && !strcmp(f.name, "DUB") && f.page_told == PAGE_FIXED && f.fresh && f.due_ms == 1040);
    EXPECT(TOLD(0x12, 1010, 32, 'F', 'X'));
    EXPECT(f.page_told == PAGE_FX && f.due_ms == 1050);
    f.due_ms = 1200;
    EXPECT(TOLD(0x12, 1020, 32, 'A', '1'));
    EXPECT(f.page_told == 255 && f.due_ms == 1200);
    f.fresh = 0;
    EXPECT(TOLD(0x12, 1030, 34, 'S', 'o'));
    EXPECT(TOLD(0x12, 1030, 35, 'F', 'a'));
    EXPECT(TOLD(0x12, 1030, 33, 'N', 'o'));
    EXPECT(!strcmp(f.sound, "So") && !strcmp(f.family, "Fa") && !strcmp(f.name, "A1") && !f.fresh);

    far_start(&f);
    EXPECT(TOLD(0x13, 1000, 10, 77, 78, 79));
    EXPECT(f.dial[10] == 77 && f.dial[11] == 78 && !f.number[0] && f.fresh && f.due_ms == 1040);
    EXPECT(TOLD(0x13, 1000, 0, 1, 2));
    EXPECT(f.dial[0] == 1 && f.dial[1] == 2 && !f.dial[2]);
    far_start(&f);
    EXPECT(TOLD(0x19, 1000, 48, 5, 6, 7));
    EXPECT(f.number[48] == 5 && f.number[49] == 6 && !f.not_there[0] && f.fresh);
    EXPECT(TOLD(0x19, 1000, 0, 1, 2));
    EXPECT(f.number[0] == 1 && f.number[1] == 2 && !f.number[2]);
    f.fresh = 0;
    EXPECT(TOLD(0x1A, 1000, 20, 'H', 'i'));
    EXPECT(f.text_of == 20 && !strcmp(f.text, "Hi") && !f.fresh);
    EXPECT(TOLD(0x19, 1000, 20, 0, 9));
    EXPECT(f.text_of == 20);
    EXPECT(TOLD(0x19, 1000, 20, 3));
    EXPECT(f.text_of == 255);

    far_start(&f);
    EXPECT(TOLD(0x14, 1234, 3, 7, SEVENS(1000u), SEVENS(2000u)));
    EXPECT(f.hold == 3 && f.hold_loop == 7 && f.held == 1000 && f.needed == 2000 && f.hold_ms == 1234);
    EXPECT(TOLD(0x15, 1, 1, 5));
    EXPECT(f.undo == 1 && f.undo_loop == 5);
    EXPECT(TOLD(0x16, 1, 3));
    EXPECT(f.limits == 1);
    EXPECT(TOLD(0x16, 1, 2));
    EXPECT(f.limits == 0);
    EXPECT(TOLD(0x18, 1, SEVENS(3000u)));
    EXPECT(f.places == 3000);
    EXPECT(TOLD(0x1B, 1, SEVENS(200u), SEVENS(300u), 1, 2, 3, 4, 5, 6, 7, 8, 9));
    EXPECT(f.missing_big == 200 && f.missing_fx == 300 && f.not_there[0] == 1 && f.not_there[7] == 8 && !f.moves_synth[0]);
    EXPECT(TOLD(0x1B, 1, SEVENS(200u), SEVENS(300u), 11));
    EXPECT(f.not_there[0] == 11 && f.not_there[1] == 2);
    EXPECT(TOLD(0x21, 1, 1, 2));
    EXPECT(f.live_automation == 1 && f.switches == 2);
    EXPECT(TOLD(0x22, 1, SEVENS(200u), 1, 2, 3, 4, 5));
    EXPECT(f.moves_dials == 200 && f.moves_synth[0] == 1 && f.moves_synth[4] == 5);
    EXPECT(TOLD(0x23, 1, 3, 4));
    EXPECT(f.sound_number == 3 && f.kit_number == 4);
    EXPECT(TOLD(0x1E, 1, 1 | 2 << 3, 0, 0, 0, 0, 0, 0, 0, 0, 4 | 7 << 3));
    EXPECT(f.holds[0] == 1 && f.holds[1] == 2 && f.holds[18] == 4 && f.holds[19] == 7);

    far_start(&f);
    f.groups[0] = 2; f.groups[2] = 3;
    EXPECT(TOLD(0x1C, 1, 1 | 3 << 3, 0, 0, 0, 0, 0, 0, 0, 0, 4 << 3));
    EXPECT(f.state[0] == 1 && f.state[1] == 3 && f.state[19] == 4 && !f.state[2] && f.picked == 0 && f.groups[0] == 2 && !f.groups[2]);
    f.picked = 7;
    EXPECT(TOLD(0x1C, 1, 1 | 3 << 3, 0, 0, 0, 0, 0, 0, 0, 0, 4 << 3));
    EXPECT(f.picked == 7);
    EXPECT(TOLD(0x1C, 1, 1 | 3 << 3, 0, 1 << 3, 0, 0, 0, 0, 0, 0, 4 << 3));
    EXPECT(f.picked == 5);
}

static void outline_told(uint32_t loop, uint32_t group, uint32_t groups, uint32_t low)
{
    uint8_t p[18] = {(uint8_t)loop, (uint8_t)(group | (groups - 1u) << 2)};
    for (uint32_t i = 0; i < 16; i++) p[2 + i] = (uint8_t)(((i + low) & 7u) | (7u - ((i + low) & 7u)) << 3);
    EXPECT(told(0x1D, p, 18, 1));
}

static int group_is(uint32_t loop, uint32_t group, uint32_t low)
{
    int same = 1;
    for (uint32_t i = 0; i < 16; i++) same &= far_part(&f, loop, group * 32u + 2u * i) == ((i + low) & 7u) && far_part(&f, loop, group * 32u + 2u * i + 1u) == 7u - ((i + low) & 7u);
    return same;
}

static void outlines_come_in_groups(void)
{
    far_start(&f);
    outline_told(2, 1, 2, 0);
    EXPECT(f.groups[2] == 2 && group_is(2, 1, 0) && !f.outline[2][0]);
    outline_told(2, 0, 2, 3);
    EXPECT(group_is(2, 0, 3) && group_is(2, 1, 0));
    outline_told(2, 1, 1, 5);
    EXPECT(f.groups[2] == 2 && group_is(2, 0, 3) && group_is(2, 1, 0));
    outline_told(2, 0, 1, 1);
    EXPECT(f.groups[2] == 1 && group_is(2, 0, 1) && !f.outline[2][16] && !f.outline[2][63]);
    outline_told(19, 3, 4, 2);
    EXPECT(f.groups[19] == 4 && group_is(19, 3, 2) && !f.outline[19][0]);
    far_start(&f);
    outline_told(20, 0, 1, 1);
    EXPECT(!f.dial[0] && !f.groups[0]);
}

static void a_news(uint32_t due)
{
    far_start(&f);
    for (uint32_t c = 0; c < 12; c++) f.dial[c] = (uint8_t)(20 + c);
    for (uint32_t n = 0; n < 50; n++) f.number[n] = (uint8_t)(n + 3);
    f.fresh = 1;
    f.due_ms = due;
}

static void values_are_taken_over(void)
{
    static const uint8_t STATION[8] = {31, 32, 33, 12, 13, 15, 30, 29};
    a_news(1000);
    far_turn(&f, 999);
    EXPECT(f.fresh && f.value[PAGE_FIXED][K1] == 0 && f.at_ms == 0);
    far_turn(&f, 1000);
    EXPECT(!f.fresh && f.due_ms == 1040 && f.at_ms == 1000);
    for (uint32_t c = 0; c < 8; c++) EXPECT(f.value[PAGE_FIXED][c] == wide(20 + c));
    for (uint32_t c = 0; c < 12; c++) EXPECT(f.value[PAGE_PARA][c] == wide(c + 3));
    for (uint32_t k = 0; k < 8; k++) EXPECT(f.synth[k] == wide(STATION[k] + 3u));
    EXPECT(f.value[PAGE_FIXED][F1] == wide(19) && f.value[PAGE_FIXED][F2] == wide(29) && f.value[PAGE_FIXED][F3] == wide(31) && f.value[PAGE_FIXED][F4] == wide(48));
    a_news(1000);
    f.at_ms = 500;
    far_turn(&f, 1499);
    EXPECT(f.at_ms == 500);

    for (uint32_t which = 0; which < 7; which++) {
        a_news(1000);
        int16_t *value = which == 0 ? &f.value[PAGE_FIXED][K3] : which == 1 ? &f.value[PAGE_PARA][K2] : which == 2 ? &f.synth[K3] : &f.value[PAGE_FIXED][F1 + which - 3];
        uint32_t *ours = which == 0 ? &f.ours_ms[PAGE_FIXED][K3] : which == 1 ? &f.ours_ms[PAGE_PARA][K2] : which == 2 ? &f.synth_ms[K3] : &f.ours_ms[PAGE_FIXED][F1 + which - 3];
        *value = 100;
        *ours = 900;
        far_turn(&f, 1000);
        EXPECT(*value == 100 && f.fresh && f.due_ms == 1040);
        far_turn(&f, 1400);
        EXPECT(*value != 100 && !f.fresh && !*ours);
    }

    a_news(1000);
    f.page_held = PAGE_BIG;
    f.value[PAGE_BIG][K1] = 5;
    far_turn(&f, 1000);
    EXPECT(f.value[PAGE_BIG][K1] == 5 && f.value[PAGE_PARA][K1] == wide(3));
    a_news(1000);
    f.page_held = f.page_told = PAGE_BIG;
    far_turn(&f, 1000);
    EXPECT(f.value[PAGE_BIG][K1] == wide(20) && f.value[PAGE_BIG][K8] == wide(27));
    a_news(1000);
    f.page_held = PAGE_LOOPS; f.shapes = 1; f.inputs = 1;
    far_turn(&f, 1000);
    EXPECT(f.value[PAGE_LOOPS][K1] == wide(20) && f.value[PAGE_LOOPS][K2] == wide(21));
    a_news(1000);
    f.inputs = 1;
    int16_t reverb = f.value[PAGE_FIXED][K1];
    far_turn(&f, 1000);
    EXPECT(f.value[PAGE_GLOBE][K1] == wide(20) && f.value[PAGE_FIXED][K1] == reverb && f.value[PAGE_FIXED][K2] == wide(21));
    a_news(1000);
    f.page_held = f.page_told = 255;
    far_turn(&f, 1000);
    EXPECT(!f.fresh && f.value[PAGE_FIXED][K2] == 0 && f.value[PAGE_PARA][K2] == wide(4));
}

static void one_value_is_taken(void)
{
    far_start(&f);
    f.value[0][0] = 1290;
    EXPECT(far_take_over(&f, 0, 0, 10, 100) && f.value[0][0] == 1290);
    f.value[0][0] = 1350;
    EXPECT(far_take_over(&f, 0, 0, 10, 100) && f.value[0][0] == 1350);
    f.value[0][0] = 16370;
    EXPECT(far_take_over(&f, 0, 0, 127, 100) && f.value[0][0] == 16383);
    f.value[0][0] = 50;
    EXPECT(far_take_over(&f, 0, 0, 0, 100) && f.value[0][0] == 0);
    uint32_t was = f.revision;
    EXPECT(far_take_over(&f, 0, 0, 0, 100) && f.revision == was);
    f.value[0][0] = 5000;
    f.ours_ms[0][0] = 1000;
    EXPECT(!far_take_over(&f, 0, 0, 63, 1499) && f.value[0][0] == 5000 && f.ours_ms[0][0] == 1000 && f.revision == was);
    EXPECT(far_take_over(&f, 0, 0, 63, 1500) && f.value[0][0] == 8064 && !f.ours_ms[0][0] && f.revision != was);
    EXPECT(far_take_over(&f, 0, 0, 64, 1500) && f.value[0][0] == 8064 + 128);
    EXPECT(far_take_over(&f, 0, 0, 100, 1500) && f.value[0][0] == 12872);
}

static void holds_and_inputs(void)
{
    static const struct { uint8_t hold, shows; } HELD[] = {{FX, PAGE_FX}, {PATCH, 255}, {KNOB_BANK, PAGE_BIG}, {PARA, 255}, {FADER_BANK, PAGE_FIXED}};
    far_start(&f);
    far_held(&f, NO_HOLD, 100);
    EXPECT(!f.fresh && f.page_held == PAGE_FIXED);
    for (uint32_t i = 0; i < 5; i++) {
        far_held(&f, HELD[i].hold, 1000 * i + 1000);
        EXPECT(f.page_held == HELD[i].shows && f.fresh && f.due_ms == 1000 * i + 1080);
        f.fresh = 0;
        far_held(&f, HELD[i].hold, 1000 * i + 1500);
        EXPECT(!f.fresh && f.due_ms == 1000 * i + 1080);
    }
    f.shapes = 1;
    far_held(&f, PARA, 9000);
    EXPECT(f.page_held == PAGE_LOOPS);
    EXPECT(far_page_of(NO_HOLD) == PAGE_FIXED && far_page_of(18) == PAGE_FIXED && far_page_of(17) == PAGE_FIXED && far_page_of(GLOBE) == PAGE_GLOBE);
    far_start(&f);
    uint32_t was = f.revision;
    far_input(&f, 1, 1, 500);
    EXPECT(f.inputs == 1 && f.fresh && f.due_ms == 700 && f.revision != was);
    far_input(&f, 2, 1, 500);
    EXPECT(f.inputs == 3);
    far_input(&f, 1, 0, 600);
    EXPECT(f.inputs == 2 && f.due_ms == 800);
}

static void what_is_missing_and_moves(void)
{
    far_start(&f);
    f.not_there[4] = 1 << 3;
    EXPECT(far_missing(&f, NO_HOLD, K1 | 128) && far_missing(&f, FX, K1 | 128) && !far_missing(&f, NO_HOLD, K2 | 128) && !far_missing(&f, NO_HOLD, K1));
    f.not_there[0] = 1 << 5; f.not_there[1] = 1 << 2;
    EXPECT(far_missing(&f, PARA, K6) && far_missing(&f, PARA, F2) && !far_missing(&f, PARA, K5) && !far_missing(&f, NO_HOLD, K6));
    far_start(&f);
    f.missing_big = 0xF08; f.missing_fx = 0xF10;
    EXPECT(far_missing(&f, KNOB_BANK, K4) && !far_missing(&f, KNOB_BANK, K5) && !far_missing(&f, NO_HOLD, K4) && !far_missing(&f, FX, K4));
    EXPECT(far_missing(&f, FX, K5) && !far_missing(&f, KNOB_BANK, K5) && !far_missing(&f, NO_HOLD, K5));
    EXPECT(!far_missing(&f, KNOB_BANK, F1) && !far_missing(&f, FX, F1));
    EXPECT(far_missing(&f, GLOBE, K1) && !far_missing(&f, GLOBE, K2) && !far_missing(&f, NO_HOLD, K1));
    f.inputs = 2;
    EXPECT(!far_missing(&f, GLOBE, K1));

    far_start(&f);
    f.moves_synth[4] = 1 << 3;
    EXPECT(far_moves(&f, NO_HOLD, K1 | 128) && !far_moves(&f, NO_HOLD, K2 | 128) && !far_moves(&f, NO_HOLD, K1));
    f.moves_synth[2] = 1 << 2; f.moves_synth[1] = 1 << 2;
    EXPECT(far_moves(&f, NO_HOLD, F1) && !far_moves(&f, FX, F1) && far_moves(&f, PARA, F2) && !far_moves(&f, PARA, K1) && !far_moves(&f, NO_HOLD, F2));
    far_start(&f);
    f.moves_dials = 0xF04;
    EXPECT(far_moves(&f, NO_HOLD, K3) && !far_moves(&f, NO_HOLD, K4) && !far_moves(&f, KNOB_BANK, K3) && !far_moves(&f, FX, K3) && !far_moves(&f, NO_HOLD, F2));
    f.page_told = PAGE_BIG;
    EXPECT(far_moves(&f, KNOB_BANK, K3) && !far_moves(&f, NO_HOLD, K3) && !far_moves(&f, KNOB_BANK, F1));
    f.page_told = PAGE_FX;
    EXPECT(far_moves(&f, FX, K3));
    f.page_told = PAGE_LOOPS;
    EXPECT(!far_moves(&f, FADER_BANK, K3));
}

static void values_shown_and_turned(void)
{
    far_start(&f);
    f.synth[K3] = 111;
    EXPECT(far_value(&f, NO_HOLD, K3 | 128) == 111);
    f.number[34] = 100;
    EXPECT(far_value(&f, PATCH, K4) == 12872);
    EXPECT(far_value(&f, NO_HOLD, 12) == 0);
    f.value[PAGE_FIXED][K4] = 222; f.value[PAGE_PATCH][K1] = 223; f.value[PAGE_BIG][K1] = 224; f.value[PAGE_BIG][K6] = 225; f.value[PAGE_FIXED][F1] = 226;
    f.value[PAGE_FIXED][K1] = 227; f.value[PAGE_LOOPS][K1] = 228;
    EXPECT(far_value(&f, NO_HOLD, K4) == 222 && far_value(&f, PATCH, K1) == 223 && far_value(&f, KNOB_BANK, K1) == 224 && far_value(&f, KNOB_BANK, K6) == 225 && far_value(&f, KNOB_BANK, F1) == 226);
    for (uint32_t i = 0; i < 20; i++) f.volume[i] = (uint8_t)(i + 1);
    f.picked = 6;
    for (uint32_t i = 0; i < 4; i++) EXPECT(far_value(&f, FADER_BANK, F1 + i) == wide(5 + i));
    EXPECT(far_value(&f, FADER_BANK, K1) == 227);
    f.shapes = 1;
    EXPECT(far_value(&f, FADER_BANK, K1) == 228);
    f.picked = 16;
    f.value[PAGE_LOOPS][F1] = 229;
    EXPECT(far_value(&f, FADER_BANK, F1) == 229);
    static const struct { uint16_t tempo; int32_t shows; } TEMPO[] = {{1200, 6553}, {0, 0}, {400, 0}, {401, 8}, {2399, 16374}, {2400, 16383}, {3000, 16383}};
    for (uint32_t i = 0; i < 7; i++) { f.tempo = TEMPO[i].tempo; EXPECT(far_value(&f, GLOBE, K3) == TEMPO[i].shows); }

    far_start(&f);
    uint32_t was = f.revision;
    far_turned(&f, NO_HOLD, K3 | 128, 20000, 0);
    EXPECT(f.synth[K3] == 16383 && f.synth_ms[K3] == 1 && f.revision != was);
    far_turned(&f, NO_HOLD, K3 | 128, -5, 77);
    EXPECT(f.synth[K3] == 0 && f.synth_ms[K3] == 77);
    was = f.revision;
    far_turned(&f, NO_HOLD, 12, 5, 77);
    EXPECT(f.revision == was);
    far_turned(&f, NO_HOLD, K2, 300, 0);
    EXPECT(f.value[PAGE_FIXED][K2] == 300 && f.ours_ms[PAGE_FIXED][K2] == 1 && f.revision != was);
    far_turned(&f, KNOB_BANK, F1, 301, 88);
    EXPECT(f.value[PAGE_FIXED][F1] == 301 && f.ours_ms[PAGE_FIXED][F1] == 88);
    far_turned(&f, FX, K1, -1, 88);
    EXPECT(f.value[PAGE_FX][K1] == 0);
    f.picked = 6;
    was = f.revision;
    far_turned(&f, FADER_BANK, F2, 8192, 90);
    EXPECT(f.volume[5] == 64 && f.revision != was);
    f.picked = 15;
    far_turned(&f, FADER_BANK, F4, 16383, 90);
    EXPECT(f.volume[15] == 127);
    f.picked = 16;
    far_turned(&f, FADER_BANK, F1, 400, 90);
    EXPECT(f.value[PAGE_LOOPS][F1] == 400 && !f.volume[16]);
}

int main(void)
{
    the_base_state();
    the_count_runs();
    words_and_pairs();
    the_beat_is_followed();
    times_and_places();
    the_link_comes_and_goes();
    what_is_refused();
    what_is_told_is_kept();
    outlines_come_in_groups();
    values_are_taken_over();
    one_value_is_taken();
    holds_and_inputs();
    what_is_missing_and_moves();
    values_shown_and_turned();
    if (bad) printf("audit_far: %u failed\n", bad);
    return bad != 0;
}

/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../sound/filter.h"
#include "live.h"

static unsigned long checks, bad;
static loops_t loops;
static screen_live_t live;
static screen_view_t view;
static uint8_t volume[LOOP_COUNT];
static uint32_t played_to = 960;

static void expect(int right, const char *what, int32_t a, int32_t b)
{
    checks++;
    if (!right && ++bad <= 40) printf("%s: %d, %d\n", what, a, b);
}

static uint32_t dice(uint32_t sides) { static uint32_t seed = 5; seed = seed * 1103515245u + 12345u; return (seed >> 16) % sides; }
static void nothing(void *self, uint32_t tick, uint32_t part, uint32_t note, uint32_t velocity, uint32_t pad) { (void)self; (void)tick; (void)part; (void)note; (void)velocity; (void)pad; }
static float under(uint32_t volume_of_127) { return -6.0206f * snd_octaves((float)volume_of_127 / 127.0f); }

static void quieter(void)
{
    for (uint32_t v = 1; v < 128u; v++) expect(snd_abs((float)scr_quieter(v) - under(v)) < 1.3f, "how far a volume is under the most, in dB", (int32_t)v, (int32_t)scr_quieter(v));
    expect(scr_quieter(0) > 60u, "no volume is silent", 0, (int32_t)scr_quieter(0));
    for (uint32_t loud = 0; loud < 8u; loud++) for (uint32_t v = 0; v < 128u; v++) {
        uint32_t is = scr_level_heard(loud, v);
        float far = (float)(7u - loud) * 5.0f + (v ? under(v) : 99.0f), wanted = loud && far < 35.0f ? (35.0f - far) * 4.0f / 35.0f : 0.0f;
        expect(snd_abs((float)is - wanted) < 0.68f, "how high a loop's level stands", (int32_t)(loud * 1000u + v), (int32_t)is);
    }
    expect(scr_level_heard(7, 127) == SCR_STEPS && scr_level_heard(7, 0) == 0, "the most and nothing", 0, 0);
}

static void falls(void)
{
    scr_levels_t s;
    memset(&s, 0, sizeof s);
    expect(scr_level_turn(&s, 3, 4) == 4, "a level rises at once", 0, 0);
    static const uint8_t THEN[8] = {4, 3, 3, 2, 2, 1, 1, 0};
    for (uint32_t n = 0; n < 8u; n++) { uint32_t is = scr_level_turn(&s, 3, 0); expect(is == THEN[n], "a level falls a step in two turns", (int32_t)n, (int32_t)is); }
    scr_level_turn(&s, 3, 4);
    scr_level_turn(&s, 3, 0);
    scr_level_turn(&s, 3, 4);
    expect(scr_level_turn(&s, 3, 0) == 4, "a level heard again waits anew", 0, 0);
    expect(!s.step[2] && !s.step[4], "only its own level moves", s.step[2], s.step[4]);
}

static uint32_t loudest(const loop_t *p, uint32_t from, uint32_t until, uint32_t period, uint32_t parts)
{
    uint32_t most = 0;
    for (uint32_t i = loops.chain[p->chain].head, left = NOTE_COUNT; i < NOTE_COUNT && left--; i = loops.note[i].next) {
        const note_t *n = &loops.note[i];
        for (uint32_t start = n->at; n->at < p->content && start < p->copied && start < period; start += p->content) {
            uint32_t last = n->part == DRUM_PART || !n->length ? start : start + n->length - 1u;
            if (start * parts / period < until && last * parts / period >= from && n->velocity > most) most = n->velocity;
        }
    }
    return most;
}

static void make_loop(uint32_t pad, uint32_t beats, uint32_t part, uint32_t notes)
{
    uint32_t now = played_to;
    loops_record(&loops, pad, now, 0);
    for (uint32_t n = 0; n < notes; n++) {
        uint32_t at = now + dice(beats * TICKS_A_BEAT - 300u), note = 36u + n % 24u;
        loops_note(&loops, part, note, 1u + dice(127), at);
        loops_note(&loops, part, note, 0, at + 100u + dice(190));
    }
    played_to = now += beats * TICKS_A_BEAT;
    loops_finish(&loops, now, 0);
    loops_run(&loops, now, now + 1u);
}

static void outlines(void)
{
    static const uint8_t BEATS[8] = {1, 2, 4, 8, 16, 32, 64, 4};
    loops_start(&loops, nothing, 0);
    for (uint32_t pad = 0; pad < 8u; pad++) make_loop(pad, BEATS[pad], pad % 5u, 3u + pad * 3u);
    loops.loop[7].room = 960;
    loops.loop[2].copied = (uint16_t)(loops.loop[2].content * 2u + loops.loop[2].content / 2u);
    for (uint32_t pad = 0; pad < LOOP_COUNT; pad++) {
        uint8_t part[SCR_PARTS_MOST];
        const loop_t *p = &loops.loop[pad];
        memset(part, 9, sizeof part);
        scr_outline_loop(part, &loops, pad);
        uint32_t period = loop_period(p), many = scr_parts(period / SCR_FINE), some = 0;
        expect(pad >= 8u || (loop_full(p) && many == (period > 16u * TICKS_A_BEAT ? 128u : period > 8u * TICKS_A_BEAT ? 64u : 32u)), "how many parts a loop's column has", (int32_t)pad, (int32_t)many);
        for (uint32_t at = 0; at < SCR_PARTS_MOST; at++) {
            uint32_t most = pad < 8u && at < many ? loudest(p, at, at + 1u, period, many) : 0u;
            some += most > 0;
            if (!most) { expect(!part[at], "silence is drawn as silence", (int32_t)(pad * 1000u + at), part[at]); continue; }
            float wanted = 7.0f - under(most) / 5.0f;
            expect(part[at] >= 1u && part[at] <= 7u && snd_abs((float)part[at] - (wanted < 1.0f ? 1.0f : wanted)) < 1.3f, "a part is as wide as its loudest note", (int32_t)(pad * 1000u + at), part[at]);
        }
        expect(pad >= 8u || some, "a loop with notes has an outline", (int32_t)pad, 0);
    }
    uint32_t since = 5u * 64u, length = loop_period(&loops.loop[4]) / SCR_FINE;
    uint8_t part[SCR_PARTS_MOST] = {0};
    part[since % length * 64u / length] = 7;
    expect(scr_level(part, since, length, 127) == 4u && scr_level(part, since + length, length, 127) == 4u && !scr_level(part, since + 40u, length, 127) && !scr_level(part, 0, 0, 127), "the level at the place being played", (int32_t)length, 0);
}

static void letters(void)
{
    static const char LETTER[6] = "BLSPD";
    for (uint32_t pad = 0; pad < 8u; pad++) expect(scr_sign_of(&loops, &loops.loop[pad]) == LETTER[pad % 5u], "a loop's letter is its sound", (int32_t)pad, scr_sign_of(&loops, &loops.loop[pad]));
    expect(!scr_sign_of(&loops, &loops.loop[12]), "no letter without a loop", 0, 0);
    uint32_t first = loops.chain[loops.loop[3].chain].head;
    for (uint32_t i = first; i != NO_NOTE; i = loops.note[i].next) loops.note[i].part = i == first ? 0 : 1;
    expect(scr_sign_of(&loops, &loops.loop[3]) == 'L', "the sound with the most notes gives the letter", 0, 0);
    for (uint32_t i = first; i != NO_NOTE; i = loops.note[i].next) loops.note[i].part = i == first ? 2 : DRUM_PART;
    expect(scr_sign_of(&loops, &loops.loop[3]) == 'S', "any keys come before drums", 0, 0);
}

static void looks(uint32_t now, uint32_t ms) { screen_loops(&live, &loops, now, ms, 9, volume, &view); }

static void whole_view(void)
{
    uint32_t now = played_to + 3u * TICKS_A_BEAT + 500u, ms = 5000;
    memset(volume, 100, sizeof volume);
    memset(&live, 0, sizeof live);
    looks(now, ms);
    uint32_t longest = loop_ticks(&loops.loop[6], loop_period(&loops.loop[6])), at = (now - loops.loop[6].origin) % longest;
    expect(view.now_ms == ms && view.runs && view.take == NO_PAD && view.picked == 9u && view.next_free == 9u, "what stands beside the loops", view.picked, view.next_free);
    expect(view.bars_of == longest / (4u * TICKS_A_BEAT) && view.bars_at == at / (4u * TICKS_A_BEAT) + 1u, "the bar of the longest loop", view.bars_of, view.bars_at);
    for (uint32_t pad = 0; pad < LOOP_COUNT; pad++) {
        const scr_loop_t *to = &view.loop[pad];
        const loop_t *p = &loops.loop[pad];
        expect(to->state == (pad < 8u ? SCR_PLAYS : SCR_EMPTY) && to->coming == to->state && to->level == 100u, "a loop's state", (int32_t)pad, to->state);
        expect(to->length == (pad < 8u ? loop_period(p) / 15u : 0u), "a loop's length", (int32_t)pad, to->length);
        if (pad < 8u) { int32_t away = (int32_t)((view.beat - to->start) % to->length) - (int32_t)((now - p->origin) % loop_period(p) / 15u); expect(away >= -1 && away <= 1, "a loop's place", (int32_t)pad, away); }
        if (pad < 8u) expect(to->sign == scr_sign_of(&loops, p), "a loop's letter", (int32_t)pad, to->sign);
    }
    loops.waits = 1u << 1;
    loops.loop[2].state = LOOP_MUTED;
    loops.waits |= 1u << 2 | 1u << 12;
    volume[4] = 0;
    looks(now, ms + 1000u);
    expect(view.loop[1].state == SCR_PLAYS && view.loop[1].coming == SCR_MUTED && view.loop[2].state == SCR_MUTED && view.loop[2].coming == SCR_PLAYS && view.loop[12].coming == SCR_EMPTY && view.loop[0].coming == SCR_PLAYS, "what a loop does next", view.loop[1].coming, view.loop[2].coming);
    loops.waits = 0;
    loops.loop[2].state = LOOP_PLAYING;
    uint32_t origin = loops.loop[0].origin;
    uint16_t room = loops.loop[0].room;
    loops.loop[0].room = (uint16_t)(room + TICKS_A_BEAT);
    loops.loop[0].origin = now + 200u;
    looks(now, ms + 1010u);
    expect((view.beat - view.loop[0].start) % view.loop[0].length < view.loop[0].length && view.beat - view.loop[0].start < 1u << 20, "a loop that begins later has a place now", (int32_t)(view.beat - view.loop[0].start), 0);
    uint32_t early = (view.beat - view.loop[0].start) % view.loop[0].length;
    loops.loop[0].origin = now + 200u + 3u * loop_ticks(&loops.loop[0], loop_period(&loops.loop[0]));
    looks(now, ms + 1010u);
    expect((view.beat - view.loop[0].start) % view.loop[0].length == early, "the same place when it begins rounds later", (int32_t)((view.beat - view.loop[0].start) % view.loop[0].length), (int32_t)early);
    loops.loop[0].origin = origin;
    loops.loop[0].room = room;
    loops_record(&loops, 10, now, 0);
    loops_note(&loops, 1, 60, 90, now);
    looks(now + 10u, ms + 1020u);
    expect(view.take == 10u && view.picked == 10u && view.loop[10].state == SCR_RECORDS && view.loop[10].coming == SCR_RECORDS && view.next_free == 9u, "a take", view.take, view.loop[10].state);
    looks(loops.loop[10].origin + 7u * TICKS_A_BEAT, ms + 1030u);
    expect(view.take_length == 8u * SCR_BEAT, "the length a take will get", view.take_length, 8 * SCR_BEAT);
    loops_finish(&loops, now + 8u * TICKS_A_BEAT, 0);
    looks(now + 8u * TICKS_A_BEAT + 5u, ms + 1040u);
    expect(!view.take_length || view.take != NO_PAD, "no take, no length", view.take_length, view.take);
    loops.stopped = 1;
    looks(now, ms + 1050u);
    expect(!view.runs, "stopped", view.runs, 0);
    loops.stopped = 0;
}

static uint32_t loudest_passed(const uint8_t *part, uint32_t since, uint32_t passed, uint32_t length)
{
    uint32_t most = scr_level(part, since, length, 127), was = length ? (since - passed) % length * scr_parts(length) / length : 0u;
    for (uint32_t back = 1; length && back < passed && back < length && back <= since; back++) {
        uint32_t is = scr_level(part, since - back, length, 127);
        if (is > most && (since - back) % length * scr_parts(length) / length != was) most = is;
    }
    return most;
}

static void short_hits(void)
{
    static const uint8_t LENGTH[3] = {32, 64, 128};
    for (uint32_t which = 0; which < 3u; which++) for (uint32_t hit = 0; hit < 32u; hit++) for (uint32_t phase = 0; phase < 16u; phase++) {
        uint8_t part[SCR_PARTS_MOST] = {0};
        uint32_t length = LENGTH[which], most = 0, since = 1024u + phase;
        part[hit] = 7;
        for (uint32_t gone = 0; gone < length + 16u; gone += 16u) { since += 16u; uint32_t is = scr_level_since(part, since, 16, length, 127); if (is > most) most = is; }
        expect(most == 4u, "a hit in a short loop is seen, wherever the looks fall", (int32_t)(which * 1000u + hit), (int32_t)phase);
    }
}

static void levels_move(void)
{
    static uint8_t heard[LOOP_COUNT];
    uint32_t start = played_to + 80u * TICKS_A_BEAT;
    memset(&live, 0, sizeof live);
    memset(volume, 127, sizeof volume);
    for (uint32_t n = 0; n < 2000u; n++) {
        uint32_t now = start + n * 24u, ms = 9000u + n * 13u, turned = live.turned_ms, at = live.turned_at;
        uint8_t was[LOOP_COUNT];
        memcpy(was, live.levels.step, sizeof was);
        looks(now, ms);
        int turns = ms - turned >= SCR_LEVEL_MS;
        expect(live.turned_ms == (turns ? ms : turned), "levels turn twenty times a second", (int32_t)ms, (int32_t)live.turned_ms);
        for (uint32_t pad = 0; pad < 8u; pad++) {
            uint32_t since = view.beat - view.loop[pad].start, sounds = turns ? loudest_passed(live.outline[pad], since, view.beat - at, view.loop[pad].length) : 0u, is = view.loop[pad].loud;
            heard[pad] |= is > 0;
            if (!turns) expect(is == was[pad], "between turns a level stands", (int32_t)pad, (int32_t)is);
            else expect(is >= sounds && (is == sounds || is == was[pad] || is + 1u == was[pad]), "a level follows its loop", (int32_t)pad, (int32_t)is);
        }
        expect(!view.loop[14].loud, "an empty pad has no level", view.loop[14].loud, 0);
    }
    for (uint32_t pad = 0; pad < 8u; pad++) expect(heard[pad], "each loop is seen playing", (int32_t)pad, 0);
}

static void changed(void)
{
    uint32_t pad = 5, was = scr_shape_of(&loops, &loops.loop[pad]);
    loop_t kept = loops.loop[pad];
    loops.loop[pad].content /= 2u;
    expect(scr_shape_of(&loops, &loops.loop[pad]) != was, "another content is another shape", 0, 0);
    loops.loop[pad] = kept;
    loops.loop[pad].copied = (uint16_t)(loops.loop[pad].copied + 960u);
    expect(scr_shape_of(&loops, &loops.loop[pad]) != was, "another length is another shape", 1, 0);
    loops.loop[pad] = kept;
    loops.loop[pad].room += 960u;
    expect(scr_shape_of(&loops, &loops.loop[pad]) != was, "a rest behind it is another shape", 2, 0);
    loops.loop[pad] = kept;
    loops.loop[pad].speed++;
    expect(scr_shape_of(&loops, &loops.loop[pad]) != was, "another speed is another shape", 3, 0);
    loops.loop[pad] = kept;
    loops.step++;
    expect(scr_shape_of(&loops, &loops.loop[pad]) != was, "a step of editing is another shape", 4, 0);
    loops.step--;
    loops.chain[loops.loop[pad].chain].count++;
    expect(scr_shape_of(&loops, &loops.loop[pad]) != was, "a note more is another shape", 5, 0);
    loops.chain[loops.loop[pad].chain].count--;
    expect(scr_shape_of(&loops, &loops.loop[pad]) == was && was, "the same loop is the same shape", 6, 0);
    const loop_t *p = &loops.loop[pad];
    uint32_t begins = p->origin + loop_ticks(p, loop_period(p)) * ((played_to - p->origin) / loop_ticks(p, loop_period(p)) + 1u);
    loops_overdub(&loops, pad);
    loops_note(&loops, SOUND_PAD, 60, 127, begins + 240u);
    looks(begins + 241u, 9000);
    uint8_t open[SCR_PARTS_MOST];
    memcpy(open, live.outline[pad], sizeof open);
    loops_note(&loops, SOUND_PAD, 60, 0, begins + 260u);
    looks(begins + 261u, 9001);
    expect(memcmp(open, live.outline[pad], sizeof open) != 0, "a note let go is as long on the glass as it was held", 7, 0);
    loops_note(&loops, SOUND_PAD, 62, 127, begins + 300u);
    looks(begins + 301u, 9002);
    memcpy(open, live.outline[pad], sizeof open);
    loops_overdub_end(&loops, begins + 320u);
    looks(begins + 321u, 9003);
    expect(memcmp(open, live.outline[pad], sizeof open) != 0, "and one that ends with the take too", 8, 0);
}

static void routes(void)
{
    for (uint32_t n = 0; n < 16u; n++) {
        route_t r = {.drums_low = n & 1u, .out = n >> 1 & 1u, .far = n >> 2 & 1u, .last_was_out = n >> 3 & 1u};
        screen_route(&r, &view);
        int to_ko = r.out && !r.drums_low && (!r.far || r.last_was_out);
        uint32_t keys = to_ko ? SCR_TO_KO : r.far ? SCR_TO_MC420 : SCR_TO_SMK;
        expect(view.keys_to == keys, "where the keys go", (int32_t)n, view.keys_to);
        expect(view.low_to == (r.drums_low && r.out ? SCR_TO_KO : keys), "where the low keys go", (int32_t)n, view.low_to);
    }
}

int main(void)
{
    quieter();
    falls();
    outlines();
    letters();
    whole_view();
    short_hits();
    levels_move();
    changed();
    routes();
    printf("%lu looks at levels, outlines and loops, %lu wrong\n", checks, bad);
    return bad != 0;
}

/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#include "hands.h"
#include "lines_sound.h"
enum { LAP = 7680, NOTES = 16, HEARD = 40, STEP_MS = 20 };
typedef struct { uint8_t note; int32_t at; } heard_t;
static heard_t heard[HEARD], wanted[HEARD];
static uint32_t heards, wanteds, status, have, first_byte;
static int listens;
static uint32_t play_at;
static void hears(void *self, uint32_t ports, uint32_t tick, uint8_t byte)
{
    (void)self; (void)ports;
    if (byte >= 0xF8u) return;
    if (byte & 0x80u) { status = byte; have = 0; return; }
    if (!have) { first_byte = byte; have = 1; return; }
    have = 0;
    if ((status & 0xF0u) == 0x90u && byte && listens && heards < HEARD) heard[heards++] = (heard_t){(uint8_t)first_byte, (int32_t)(tick - play_at)};
}
static uint32_t place_now(void) { const loop_t *p = &in.loops.loop[0]; return loop_position(p, instrument_tick(&in)) % loop_period(p); }
static void loop_ahead(uint32_t pad, uint32_t ahead)
{
    uint32_t from = in.loops.top + ahead;
    if (!loops_record(&in.loops, pad, from, 0)) { printf("no take\n"); exit(2); }
    for (uint32_t n = 0; n < NOTES; n++) (void)chain_add(&in.loops, in.loops.loop[pad].chain, (note_t){(uint16_t)(LAP / NOTES * n), 100, 0, (uint8_t)(40u + n), 100, KO_PART, 0});
    if (loops_finish(&in.loops, from + LAP, 0) != LAP) { printf("no loop\n"); exit(2); }
    in.loops.any_beat = 1;
}
static void begins(uint32_t ahead)
{
    memset(stub_chip, 0xFF, sizeof stub_chip);
    power_on();
    in.out.send = hears;
    wait(9000);
    loop_ahead(0, ahead);
    in.picked = 0;
    wait(700);
}
static void taps_play(void) { press(PLAY); wait(STEP_MS); let(PLAY); }
static void goes_until(uint32_t from, uint32_t to) { for (uint32_t most = 40000; most && (place_now() < from || place_now() >= to); most--) turn(); }
static void stops_and_plays(uint32_t ahead)
{
    if (ahead) goes_until(LAP / 5u, LAP / 2u); else goes_until(LAP * 7u / 10u, LAP * 19u / 20u);
    taps_play();
    wait(333);
    heards = 0;
    press(PLAY);
    listens = 1;
    play_at = instrument_tick(&in);
    wait(750);
    listens = 0;
    let(PLAY);
}
static int32_t value_for(uint32_t own, int second) { return own == OWN_PITCH ? place_value(J_TRANSPOSE, second ? 31u : 26u) : own == OWN_START ? place_value(J_START, second ? 5u : 2u) : place_value(J_LOOP_SPEED, second ? 1u : 3u); }
static uint32_t flat_one(uint32_t own, uint32_t ahead, int second)
{
    begins(ahead);
    hand_moves(&in, own_key(0, own), value_for(own, second), 1, 0);
    wait(12000);
    stops_and_plays(ahead);
    return heards;
}
static int as_wanted(int32_t apart)
{
    if (heards != wanteds) return 0;
    for (uint32_t n = 0; n < heards; n++) if (heard[n].note != wanted[n].note || heard[n].at - wanted[n].at > apart || wanted[n].at - heard[n].at > apart) return 0;
    return 1;
}
static void says_heard(const char *what, const heard_t *h, uint32_t count) { printf("  %s:", what); for (uint32_t n = 0; n < count && n < 6u; n++) printf(" %u at %d", h[n].note, h[n].at); printf("\n"); }
static void after_play(uint32_t own, const char *name, uint32_t ahead)
{
    static heard_t other[HEARD];
    int late = ahead != 0;
    char what[160];
    uint32_t others = flat_one(own, ahead, !late);
    memcpy(other, heard, sizeof heard);
    wanteds = flat_one(own, ahead, late);
    memcpy(wanted, heard, sizeof heard);
    memcpy(heard, other, sizeof heard);
    heards = others;
    int differs = !as_wanted(30);
    begins(ahead);
    for (uint32_t ms = 0; ms < 14000u; ms += STEP_MS) { hand_turns(&in, own_key(0, own), value_for(own, place_now() >= LAP * 3u / 5u && place_now() < LAP * 49u / 50u)); wait(STEP_MS); }
    wait(900);
    const line_t *e = lines_find(&in.lines, own_key(0, own));
    int moves = e && line_runs(e);
    stops_and_plays(ahead);
    int right = as_wanted(30);
    if (!right) { says_heard("heard", heard, heards); says_heard("wanted", wanted, wanteds); }
    snprintf(what, sizeof what, "%s: %s moved, origin %u ticks after the top: after PLAY as at that place, %d %d %u", own == OWN_SPEED && !ahead ? "A61 A63" : "A63", name, ahead, differs, moves, wanteds);
    told(what, right && differs && moves && wanteds);
}

static void a_speed_after_play(void)
{
    uint32_t odd = 0;
    for (uint32_t n = 0; n < 6u; n++) {
        begins(0);
        for (uint32_t ms = 0; ms < 9000u; ms += STEP_MS) { hand_turns(&in, own_key(0, OWN_SPEED), value_for(OWN_SPEED, place_now() >= LAP / 2u)); wait(STEP_MS); }
        wait(900 + n * 310u);
        uint32_t before = place_now();
        taps_play(); wait(200);
        press(PLAY); turn(); turn();
        uint32_t after = place_now();
        let(PLAY);
        if (after > 60u && odd++ < 3u) printf("  stopped at %u, after PLAY at %u of %u\n", before, after, (uint32_t)LAP);
    }
    told("A61: a loop whose speed moves begins at its beginning after PLAY", !odd);
}

static void a_muted_speed_after_play(void)
{
    begins(0);
    loop_ahead(1, 0);
    for (uint32_t ms = 0; ms < 9000u; ms += STEP_MS) { hand_turns(&in, own_key(0, OWN_SPEED), value_for(OWN_SPEED, place_now() >= LAP / 2u)); wait(STEP_MS); }
    wait(900);
    goes_until(LAP * 7u / 10u, LAP * 19u / 20u);
    uint32_t headed = in.loops.headed & 1u;
    loop_mute(&in.loops, 0, instrument_tick(&in));
    turn();
    taps_play(); wait(333);
    press(PLAY); wait(STEP_MS); let(PLAY);
    wait(400);
    loop_mute(&in.loops, 0, instrument_tick(&in));
    turn(); turn();
    const loop_t *p = &in.loops.loop[0];
    int32_t here = (int32_t)(loop_position(p, instrument_tick(&in)) % loop_period(p)), read = (int32_t)(in.loops.head[0] / 4u);
    uint32_t paced = in.loops.paced & 1u;
    if (read - here > 200 || here - read > 200) printf("  read at %d, the loop is at %d of %u\n", read, here, (uint32_t)LAP);
    char what[160];
    snprintf(what, sizeof what, "A61: a muted loop whose speed moves is read where it is when it sounds again after PLAY, %u %u %u", headed, paced, loop_sounds(p));
    told(what, headed && paced && loop_sounds(p) && read - here <= 200 && here - read <= 200);
}

enum { WAIT_SPEED, WAIT_LONGER, WAIT_SHORTER, WAIT_ROOM, WAIT_EMPTY, WAIT_ERASED, WAITS };
static void a_change_that_waits(uint32_t kind, int stopped)
{
    static const char *const KIND[WAITS] = {"speed", "longer", "shorter", "room", "nothing copied", "loop erased"};
    begins(0);
    loop_ahead(1, 0);
    wait(300);
    if (kind == WAIT_SHORTER) { loop_set(&in, K1, J_COPY, place_value(J_COPY, 3)); wait(9000); }
    for (uint32_t n = 0; n < 5u; n++) { hand_turns(&in, own_key(1, OWN_SHAPES), (int32_t)(2000u + n * 2000u)); wait(23); }
    wait(800);
    goes_until(LAP / 10u, LAP / 3u);
    if (kind == WAIT_SPEED) hand_moves(&in, own_key(0, OWN_SPEED), place_value(J_LOOP_SPEED, 3), 1, 0);
    if (kind == WAIT_LONGER || kind == WAIT_ERASED) loop_set(&in, K1, J_COPY, place_value(J_COPY, 3));
    if (kind == WAIT_SHORTER) loop_set(&in, K1, J_COPY, place_value(J_COPY, 1));
    if (kind == WAIT_ROOM) loop_set(&in, K2, J_ROOM, place_value(J_ROOM, 2));
    if (kind == WAIT_EMPTY) { loop_t to = loop_wanted(&in.loops, 0); to.copied = 0; to.room = BAR_TICKS; loop_change(&in.loops, 0, to); }
    int waits = in.loops.changes & 1u, none = kind == WAIT_EMPTY || kind == WAIT_ERASED;
    if (kind == WAIT_ERASED) { loops_erase(&in.loops, 0, instrument_tick(&in)); loops_settle(&in, in.loops.step, 0, 0); wait(30); }
    if (stopped) { taps_play(); wait(100); }
    loop_t to = loop_wanted(&in.loops, 0);
    stores();
    power_on();
    loads();
    wait(300);
    loop_t is = loop_wanted(&in.loops, 0);
    const line_t *e = lines_find(&in.lines, own_key(1, OWN_SHAPES));
    int beside = loop_full(&in.loops.loop[1]) && e && line_runs(e), right = none ? !loop_full(&in.loops.loop[0]) : loop_full(&in.loops.loop[0]) && is.speed == to.speed && is.copied == to.copied && is.room == to.room && is.content == to.content && in.loops.chain[is.chain].count == NOTES;
    char what[160];
    snprintf(what, sizeof what, "A62: %s, waiting for the lap, stored %s: speed %d of %d, copied %u of %u, room %u of %u, waited %d, the loop beside it %d", KIND[kind], stopped ? "stopped" : "playing", is.speed, to.speed, is.copied, to.copied, is.room, to.room, waits, beside);
    told(what, right && beside && waits);
}

static void a_sound_of_its_kind(uint32_t kind, int touched)
{
    static const char *const KIND[SOUND_DRUMS] = {"bass", "lead", "stab", "pad"};
    int16_t was[J_IN_SET];
    memset(stub_chip, 0xFF, sizeof stub_chip);
    power_on();
    set_t *s = &in.now;
    s->sound = in.route.sound = (uint8_t)kind;
    uint32_t apart = 0, lost = 0, one = 0;
    for (uint32_t j = 1; j < J_COUNT; j++) if (JOB[j].scope == PER_SOUND && j != J_SOUND && set_base(s, SOUND_BASS, j) != set_base(s, kind, j)) { apart++; if (touched) s->value[kind][j] = (int16_t)set_base(s, SOUND_BASS, j); }
    memcpy(was, s->value[kind], sizeof was);
    in.store.what = 2; in.store.place = 1; in.store.state = STORE_WRITES;
    for (uint32_t n = 0; n < 4000u && in.store.state == STORE_WRITES; n++) turn();
    power_on();
    loads();
    wait(100);
    for (uint32_t j = 1; j < J_COUNT; j++) if (JOB[j].scope == PER_SOUND && in.now.value[kind][j] != was[j]) { lost++; one = j; }
    char what[160];
    snprintf(what, sizeof what, "A64: a stored %s, %s: %u of its values lost, the last %u; %u rest elsewhere than those of a bass", KIND[kind], touched ? "set to the bass's resting values" : "untouched", lost, one, apart);
    told(what, !lost && in.now.sound == kind && (apart || kind == SOUND_BASS));
}

static uint32_t same_place;
static int in_order(const line_t *e)
{
    uint32_t last = 0;
    if (!e || !line_runs(e)) return 1;
    for (uint32_t left = e->nodes - 1u, n = in.lines.node[e->head].next; left; left--, n = in.lines.node[n].next) { uint32_t here = line_since(e, in.lines.node[n].at, e->from); if (here < last) return 0; same_place += here == last && last; last = here; }
    return 1;
}
static void a_take_under_the_hand(int first)
{
    uint32_t odd = 0, runs = 0, moved = 0;
    for (uint32_t ms = 900; ms <= 4200u; ms += 170u) for (uint32_t every = 5; every <= 23u; every += 9u) for (uint32_t after = 0; after <= 900u; after += 300u) {
        if (first) { memset(stub_chip, 0xFF, sizeof stub_chip); power_on(); wait(300); } else one_loop();
        uint32_t pad = first ? 0u : 1u, key = own_key(pad, OWN_SHAPES), bad = 0;
        instrument_pad(&in, pad, 100); wait(20); instrument_pad(&in, pad, 0);
        instrument_key(&in, 20, 100); wait(60); instrument_key(&in, 20, 0);
        for (uint32_t t = 0, n = 0; t < ms + after; t += every, n++) {
            if (t >= ms && in.loops.take == pad) { instrument_pad(&in, pad, 100); turn(); instrument_pad(&in, pad, 0); }
            hand_turns(&in, key, (int32_t)((n * 1777u) % (VALUE_TOP + 1u)));
            wait(every);
            bad |= !in_order(lines_find(&in.lines, key));
        }
        if (in.loops.take == pad) { instrument_pad(&in, pad, 100); turn(); instrument_pad(&in, pad, 0); }
        for (uint32_t n = 0; n < 1000u; n++) { turn(); bad |= !in_order(lines_find(&in.lines, key)); }
        const line_t *e = lines_find(&in.lines, key);
        moved += e && line_runs(e);
        runs++;
        if (bad && odd++ < 3u) printf("  take of %u ms, a value each %u ms, the hand goes on for %u ms: points out of order\n", ms, every, after);
    }
    char what[160];
    snprintf(what, sizeof what, "A60: the points of a move stay in order when a %s take ends under the hand, %u of %u, %u moves", first ? "first" : "later", odd, runs, moved);
    if (same_place) printf("  %u looks at two points in one place\n", same_place);
    same_place = 0;
    told(what, !odd && moved > runs / 2u);
}

int main(void)
{
    a_take_under_the_hand(0);
    a_take_under_the_hand(1);
    a_speed_after_play();
    a_muted_speed_after_play();
    for (uint32_t kind = 0; kind < WAITS; kind++) for (int stopped = 0; stopped < 2; stopped++) a_change_that_waits(kind, stopped);
    for (uint32_t ahead = 0; ahead <= 1920u; ahead += 1920u) { after_play(OWN_PITCH, "pitch", ahead); after_play(OWN_START, "start", ahead); if (!ahead) after_play(OWN_SPEED, "speed", ahead); }
    for (uint32_t kind = SOUND_BASS; kind < SOUND_DRUMS; kind++) { a_sound_of_its_kind(kind, 0); a_sound_of_its_kind(kind, 1); }
    return wrong != 0;
}

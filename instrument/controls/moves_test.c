#include "test_homes.h"
#include "instrument.h"
#include <stdio.h>
#include <stdlib.h>

static instrument_t in;
static snd_rig_t rig;
static uint8_t tape[66400];
static int16_t room[SND_REVERB_WORDS];
static uint32_t ms_whole, frames, checks, bad;
static float left[SND_BLOCK], right[SND_BLOCK];
#define EXPECT(what, that) do { checks++; if (!(that)) { bad++; if (bad < 60u) printf("FAIL line %d: %s\n", __LINE__, what); } } while (0)

static void sent(void *self, uint32_t ports, uint32_t tick, uint8_t byte) { (void)self; (void)ports; (void)tick; (void)byte; }
static void turn(void) { instrument_run(&in, ms_whole, SND_BLOCK); frames += SND_BLOCK; ms_whole = (uint32_t)((uint64_t)frames * 17u / 750u); }
static void sounding(void) { snd_rig_block(&rig, left, right, SND_BLOCK); }
static void wait(uint32_t ms) { for (uint32_t until = ms_whole + ms; ms_whole < until;) turn(); }
static void fresh(void)
{
    memset(&rig, 0, sizeof rig);
    snd_rig_start(&rig, tape, sizeof tape, room);
    instrument_begin(&in, &rig, sent, 0);
    ms_whole = frames = 0;
    wait(1000);
}
static void press(uint32_t button) { instrument_button(&in, button, 1); wait(40); }
static void let(uint32_t button) { instrument_button(&in, button, 0); wait(10); }
static void tap(uint32_t button) { press(button); let(button); if (button == BACK) wait(6); }
static void tap_pad(uint32_t pad) { instrument_pad(&in, pad, 100); wait(30); instrument_pad(&in, pad, 0); }
static void key(uint32_t k, uint32_t held) { instrument_key(&in, k, 100); wait(held); instrument_key(&in, k, 0); }
static void choose(uint32_t k) { press(GLOBE); wait(400); key(k, 30); let(GLOBE); }
static int32_t is(uint32_t sound, uint32_t job) { return in.now.value[sound][job]; }
static int32_t own(uint32_t pad, uint32_t n) { return in.loops.loop[pad].own[n]; }
static void loop_of(uint32_t pad, uint32_t k, uint32_t beats) { tap_pad(pad); for (uint32_t n = 0; n < beats; n++) { key(k, 60); wait(440); } tap_pad(pad); }
static uint32_t at_of(uint32_t pad) { return loop_position(&in.loops.loop[pad], instrument_tick(&in)) % loop_period(&in.loops.loop[pad]); }
static void goes_to(uint32_t pad, uint32_t place) { for (uint32_t was = at_of(pad), n = 0; n < 200000u; n++) { turn(); uint32_t at = at_of(pad); if (at >= place && (was < place || was > at)) return; was = at; } }
static uint32_t lines_on(void) { uint32_t on = 0; for (uint32_t n = 0; n < LINE_COUNT; n++) on += in.lines.line[n].state == LINE_ON; return on; }

static int32_t drawn(uint32_t n) { return 2000 + (int32_t)(n < 40 ? n : 80 - n) * 250; }
static void draw(uint32_t control, uint32_t hold) { for (uint32_t n = 0; n < 80; n++) { own_set(&in, hold, control, drawn(n)); wait(10); } }

static void every_move_repeats(void)
{
    static const struct { uint8_t control, hold, places; } MOVED[] = {{K4, NO_HOLD, 0}, {K5, NO_HOLD, 0}, {K6, NO_HOLD, 0}, {K7, NO_HOLD, 1}, {K8, NO_HOLD, 0}, {F4, NO_HOLD, 0}, {K1, PARA, 0}, {K2, PARA, 0}, {K3, PARA, 1}, {K4, PARA, 0}, {K5, PARA, 0}, {K6, PARA, 0}, {K7, PARA, 1}, {K8, PARA, 0}, {F1, PARA, 0}, {F2, PARA, 0}, {F3, PARA, 0}, {F4, PARA, 0}, {K3, SEQ, 1}, {K4, SEQ, 0}, {K5, SEQ, 0}, {K6, SEQ, 0}, {K7, SEQ, 1}, {K8, SEQ, 1}};
    for (uint32_t m = 0; m < sizeof MOVED / sizeof MOVED[0]; m++) {
        static int32_t heard[4000];
        uint32_t control = MOVED[m].control, hold = MOVED[m].hold;
        fresh();
        loop_of(0, 20, 4);
        wait(700);
        goes_to(0, 960);
        uint32_t period = loop_period(&in.loops.loop[0]);
        EXPECT("four beats", period == 3840u);
        if (hold != NO_HOLD) press(hold);
        goes_to(0, 960);
        memset(heard, 0xFF, sizeof heard);
        uint32_t from = at_of(0);
        for (uint32_t n = 0; n < 1400u; n++) { if (n < 900u && n % 14u == 0u) own_set(&in, hold, control, drawn(n / 14u)); turn(); heard[at_of(0)] = own_get(&in, hold, control); }
        int32_t last = own_get(&in, hold, control);
        EXPECT("the last value stays while the loop comes round", MOVED[m].places || abs(last - drawn(64)) < 8);
        goes_to(0, from > 40 ? from - 40 : 0);
        EXPECT("until the place of the touch", own_get(&in, hold, control) == last);
        goes_to(0, from + 30);
        uint32_t wrong = 0, seen = 0;
        for (uint32_t n = 0; n < 4000u * 9u; n++) {
            turn();
            uint32_t at = at_of(0);
            int32_t now = own_get(&in, hold, control), least = VALUE_TOP, most = -1;
            for (uint32_t near = at > 24 ? at - 24 : 0; near < at + 24 && near < 4000u; near++) if (heard[near] >= 0) { least = heard[near] < least ? heard[near] : least; most = heard[near] > most ? heard[near] : most; }
            if (most < 0 || at - from < 30u || from - at < 30u) continue;
            seen++;
            wrong += now < least - 40 || now > most + 40;
        }
        if (wrong) printf("control %u hold %u: %u of %u away\n", control, hold, wrong, seen);
        EXPECT("nine rounds the same, at the same place", seen > 14000u && !wrong);
        if (hold != NO_HOLD) let(hold);
    }
}

static void a_jump_stays_a_jump(void)
{
    fresh();
    loop_of(0, 20, 4);
    goes_to(0, 700);
    own_set(&in, NO_HOLD, K4, 3000);
    wait(60);
    own_set(&in, NO_HOLD, K4, 3010);
    goes_to(0, 1500);
    own_set(&in, NO_HOLD, K4, 3020);
    uint32_t place[2][2] = {{0}};
    int32_t was = 3020;
    goes_to(0, 1510);
    for (uint32_t n = 0; n < 60; n++) { own_set(&in, NO_HOLD, K4, n < 20 ? 3020 : n < 40 ? 14000 : 6000); if (n == 20) place[0][0] = at_of(0); if (n == 40) place[0][1] = at_of(0); turn(); }
    goes_to(0, 1490);
    for (uint32_t n = 0; n < 200; n++) {
        turn();
        int32_t now = is(0, J_FILTER);
        if (was < 8500 && now >= 8500 && !place[1][0]) place[1][0] = at_of(0);
        if (was >= 10000 && now < 10000 && !place[1][1]) place[1][1] = at_of(0);
        was = now;
    }
    printf("a flick up at %u and down at %u comes back at %u and %u\n", place[0][0], place[0][1], place[1][0], place[1][1]);
    EXPECT("both edges within six milliseconds", abs((int32_t)(place[1][0] - place[0][0])) <= 12 && abs((int32_t)(place[1][1] - place[0][1])) <= 12);
}

static void the_seam_has_no_step(void)
{
    fresh();
    loop_of(0, 20, 4);
    goes_to(0, 2000);
    for (uint32_t n = 0; n < 40; n++) { own_set(&in, NO_HOLD, K4, 2000 + (int32_t)n * 300); wait(10); }
    int32_t was = is(0, J_FILTER), most = 0;
    wait(700);
    for (uint32_t n = 0; n < 9000; n++) { turn(); int32_t now = is(0, J_FILTER), by = abs(now - was); most = by > most ? by : most; was = now; }
    printf("largest step of a move: %d of 11700\n", most);
    EXPECT("the seam is a slope of five milliseconds", most > 0 && most < 11700 / 4);
}

static void only_its_own_dial(void)
{
    fresh();
    loop_of(0, 20, 4);
    draw(K4, NO_HOLD);
    wait(800);
    draw(K5, NO_HOLD);
    wait(800);
    EXPECT("two moves", lines_on() == 2);
    const line_t *other = lines_find(&in.lines, sound_key(0, J_FILTER));
    uint32_t born = other ? other->born : 0u;
    draw(K5, NO_HOLD);
    wait(800);
    other = lines_find(&in.lines, sound_key(0, J_FILTER));
    EXPECT("a new touch replaces that dial's move, the other stays", lines_on() == 2 && other && other->born == born);
    draw(K1, NO_HOLD);
    draw(F1, NO_HOLD);
    draw(K1, FX);
    draw(K4, KNOB_BANK);
    draw(K4, ARP);
    EXPECT("sends, levels, effects and big moves never repeat", lines_on() == 2);
}

static void a_hand_goes_on_past_the_end_of_a_take(void)
{
    fresh();
    line_t *e = lines_begin(&in.lines, 5, 0, 100, 50, 1);
    EXPECT("begins", line_moves(&in.lines, e, LONGEST, 0, 100));
    e->taking = 1;
    for (uint32_t at = 10; at <= 4000u; at += 10) { e->live = (int16_t)(at * 7919u % 16000u); EXPECT("written", line_goes_on(&in.lines, e, at)); }
    line_fits(&in.lines, e, 3840, 3840, 0);
    for (uint32_t at = 4010; at <= 7000u; at += 10) {
        e->live = (int16_t)(at * 7919u % 16000u);
        EXPECT("written on", line_goes_on(&in.lines, e, at) && line_runs(e));
        uint32_t last = 0, wrong = 0;
        for (uint32_t k = in.lines.node[e->head].next; k != NO_NODE; k = in.lines.node[k].next) { uint32_t here = line_since(e, in.lines.node[k].at, e->from); wrong += here <= last && last; last = here; }
        EXPECT("its points stand in order", !wrong);
    }
}

static void a_knob_passes_over_when_its_button_is_let_go(void)
{
    static const uint8_t HOLDS[] = {PATCH, PARA, FX, SEQ, ARP, NOTE_REPEAT, SCALE, CHORD, GLOBE, KNOB_BANK};
    for (uint32_t h = 0; h < sizeof HOLDS; h++) for (uint32_t early = 0; early <= 40u; early += 10u) {
        fresh();
        wait(500);
        uint32_t sound = in.now.sound;
        int32_t was = is(sound, J_FILTER);
        instrument_button(&in, HOLDS[h], 1);
        wait(HOLDS[h] == PATCH ? 60u : 400u);
        for (uint32_t at = 0; at < early; at += 5u) { instrument_turn(&in, K4, 60); wait(5); }
        instrument_button(&in, HOLDS[h], 0);
        if (HOLDS[h] == PATCH) { EXPECT("a turn that slips under a tap of PATCH leaves it a tap", in.now.sound != sound); sound = in.now.sound; was = is(sound, J_FILTER); }
        for (uint32_t at = 0; at < 600u; at += 5u) { instrument_turn(&in, K4, 60); wait(5); }
        EXPECT("the knob is the sound's own again while it goes on turning", in.station ? is(sound, INSIDE[3]) != 0 : is(sound, J_FILTER) >= was + 60 * 80);
    }
    fresh();
    wait(500);
    int32_t was = is(in.now.sound, J_FILTER);
    for (uint32_t at = 0; at < 300u; at += 5u) { instrument_turn(&in, K4, 20); wait(5); }
    instrument_button(&in, FX, 1);
    for (uint32_t at = 0; at < 600u; at += 5u) { instrument_turn(&in, K4, 20); wait(5); }
    instrument_button(&in, FX, 0);
    EXPECT("a sweep goes on over a throw of the other hand", is(in.now.sound, J_FILTER) >= was + 20 * 170);
}

static void a_flat_hold_leaves_the_other_moves(void)
{
    fresh();
    loop_of(0, 20, 4);
    wait(400);
    for (uint32_t at = 0; at < 700u; at += 5u) { instrument_turn(&in, K4, -60); wait(5); }
    press(FADER_BANK); wait(60);
    instrument_pad(&in, 0, 100); wait(100);
    press(KNOB_BANK); wait(20);
    for (uint32_t at = 0; at < 600u; at += 5u) { instrument_turn(&in, K2, 200); wait(5); }
    instrument_button(&in, KNOB_BANK, 0);
    instrument_pad(&in, 0, 0);
    let(FADER_BANK);
    wait(3000);
    int32_t low = VALUE_TOP, high = 0;
    for (uint32_t n = 0; n < 3000u; n++) { turn(); int32_t v = is(in.now.sound, J_FILTER); if (v < low) low = v; if (v > high) high = v; }
    EXPECT("the filter goes on moving", high - low > 2000);
    if (high - low <= 2000) for (uint32_t n = 0; n < LINE_COUNT; n++) { const line_t *e = &in.lines.line[n]; if (e->state) printf("line %u key %u state %u nodes %u touched %u pad %u live %d out %d\n", n, e->key, e->state, e->nodes, e->touched, e->pad, e->live, e->out); }
}

static void a_latched_beat_leaves_the_throws(void)
{
    fresh();
    in.now.repeats = 1;
    in.now.value[0][J_REPEAT_LATCH] = VALUE_TOP;
    repeat_set(&in);
    instrument_key(&in, LOW_C, 100); wait(200); instrument_key(&in, LOW_C, 0);
    wait(1000);
    EXPECT("latched", in.repeat.latched == 1u);
    press(FX);
    instrument_key(&in, LOW_C, 100); wait(100); instrument_key(&in, LOW_C, 0);
    let(FX);
    EXPECT("FX and a low key throw, the latched beat stays", in.repeat.latched == 1u);
}

static uint32_t furthest_off(line_t *e, uint32_t blocks)
{
    uint32_t most = 0;
    for (uint32_t n = 0; n < blocks; n++) {
        turn();
        uint32_t at = loop_position(&in.loops.loop[e->pad], instrument_tick(&in)) % e->span, away = (uint32_t)abs(value_at(&in, e->key) - line_value(&in.lines, e, at));
        if (at > 80u && away > most) most = away;
    }
    return most;
}

static void sleeping_moves_wake_in_time(void)
{
    fresh();
    loop_of(0, 20, 4);
    tempo_set(&in, 60000);
    line_t *e = lines_begin(&in.lines, own_key(0, OWN_SHAPES + 2), 0, 1000, 0, in.loops.step);
    e->loop_born = in.loops.loop[0].born;
    EXPECT("a slow move", line_moves(&in.lines, e, 3840, 0, 1000) && line_adds(&in.lines, e, 1900, 1600));
    wait(1500);
    for (uint32_t n = 0; n < 12u; n++) {
        tempo_set(&in, n & 1u ? 60000 : 240000);
        uint32_t most = furthest_off(e, 200);
        EXPECT("a sleeping move follows a new tempo", most <= 40u);
        if (most > 40u) printf("%u away after tempo %u\n", most, n);
    }
    in.loops.loop[0].origin = in.loops.loop[0].before = instrument_tick(&in) + 2u * 3840u;
    in.loops.cursor[0].ready = 0;
    uint32_t seen = 0;
    for (uint32_t n = 0; n < 60000u && (int32_t)(in.loops.loop[0].origin - instrument_tick(&in)) > 0; n++) turn();
    for (uint32_t n = 0; n < 8u; n++) { turn(); seen |= e->seen == (uint8_t)in.moves_turn; }
    EXPECT("a move begins with its loop, however long that waited", seen);
}

static void a_seam_comes_in_time(void)
{
    static const struct { uint32_t pads, shapes, latest; } SET[] = {{1, 1, 14}, {12, 1, 20}, {12, 8, 48}};
    for (uint32_t s = 0; s < 3u; s++) {
        fresh();
        for (uint32_t pad = 0; pad < SET[s].pads; pad++) loop_of(pad, 20 + pad, 4);
        for (uint32_t pad = 0; pad < SET[s].pads; pad++) for (uint32_t k = 0; k < SET[s].shapes; k++) {
            line_t *e = lines_begin(&in.lines, own_key(pad, OWN_SHAPES + k), pad, 9000, 0, in.loops.step);
            e->loop_born = in.loops.loop[pad].born;
            EXPECT("a move with a jump at the seam", line_moves(&in.lines, e, 3840, 0, 9000) && line_adds(&in.lines, e, 1900, 4000));
        }
        wait(300);
        uint32_t latest = 0, which = 0;
        for (uint32_t block = 0; block < 9000u; block++) {
            turn();
            for (uint32_t n = 0; n < LINE_COUNT; n++) {
                const line_t *e = &in.lines.line[n];
                if (e->state != LINE_ON) continue;
                uint32_t at = loop_position(&in.loops.loop[e->pad], instrument_tick(&in)) % 3840u;
                if (at < 1000u && at > latest && abs(value_at(&in, e->key) - line_value(&in.lines, e, at)) > 200) { latest = at; which = n; }
            }
        }
        printf("%u moves are where they belong %u ticks after the seam\n", SET[s].pads * SET[s].shapes, latest);
        EXPECT("the seam's jump comes in time", latest <= SET[s].latest);
        if (latest > SET[s].latest) { const line_t *e = &in.lines.line[which]; printf("line %u slide %u rests %u read at %u due %u seen %u turn %u\n", which, e->slide, e->rests, e->read_at, e->due, e->seen, (uint8_t)in.moves_turn); }
    }
}

static void a_seam_missed_is_made_up(void)
{
    static const int8_t SPEED[] = {-1, 0, 1};
    for (uint32_t s = 0; s < 3u; s++) {
        fresh();
        loop_of(0, 20, 4);
        line_t *e = lines_begin(&in.lines, own_key(0, OWN_SHAPES), 0, 9000, 0, in.loops.step);
        e->loop_born = in.loops.loop[0].born;
        EXPECT("a move with a jump at the seam", line_moves(&in.lines, e, 3840, 0, 9000) && line_adds(&in.lines, e, 1900, 4000));
        in.loops.loop[0].speed = SPEED[s];
        in.loops.cursor[0].ready = 0;
        wait(300);
        uint32_t at = 0, was = 0;
        for (uint32_t block = 0; block < 20000u; block++) { if (at > 3700u) in.hits = 200; turn(); was = at; at = loop_position(&in.loops.loop[0], instrument_tick(&in)) % 3840u; if (was > 3000u && at < 1000u) break; }
        for (uint32_t block = 0; block < 12u; block++) { in.hits = 200; turn(); }
        for (uint32_t block = 0; block < 2u; block++) turn();
        int32_t should = line_value(&in.lines, e, loop_position(&in.loops.loop[0], instrument_tick(&in)));
        EXPECT("after twelve full blocks it stands where it should at once", abs(value_at(&in, e->key) - should) <= 60);
        if (abs(value_at(&in, e->key) - should) > 60) printf("speed %d: %d for %d\n", SPEED[s], value_at(&in, e->key), should);
    }
}

static void moves_leave_room_for_notes(void)
{
    fresh();
    for (uint32_t pad = 0; pad < 12u; pad++) loop_of(pad, 20 + pad, 4);
    uint32_t moves = 0, furthest = 0, furthest_at = 0, missed = 0;
    for (uint32_t pad = 0; pad < 12u; pad++) for (uint32_t k = 0; k < SND_SHAPES; k++) {
        line_t *e = lines_begin(&in.lines, own_key(pad, OWN_SHAPES + k), pad, 9000, 0, in.loops.step);
        if (!e) continue;
        e->touched = 0;
        e->loop_born = in.loops.loop[pad].born;
        moves += line_moves(&in.lines, e, 3840, 0, 9000) && line_adds(&in.lines, e, 1900, 4000);
    }
    EXPECT("96 moves", moves == 96u);
    wait(300);
    uint8_t seen[LINE_COUNT];
    for (uint32_t n = 0; n < LINE_COUNT; n++) seen[n] = in.lines.line[n].seen;
    for (uint32_t block = 0; block < 3000u; block++) {
        uint32_t crowd = block % 11u == 0u, read = 0;
        if (crowd) in.hits = 50;
        turn();
        for (uint32_t n = 0; n < LINE_COUNT; n++) {
            const line_t *e = &in.lines.line[n];
            read += e->seen != seen[n];
            seen[n] = e->seen;
            uint32_t at = loop_position(&in.loops.loop[e->pad], instrument_tick(&in)) % 3840u, away = (uint32_t)abs(value_at(&in, e->key) - line_value(&in.lines, e, at));
            if (at > 80u && away > furthest) { furthest = away; furthest_at = at; }
        }
        EXPECT("a block full of notes reads no moves", !crowd || !read);
        EXPECT("and none more than its room", read * MOVE_COSTS <= HANDS_ROOM);
        for (uint32_t pad = 0; pad < 12u; pad++) missed += !(in.shapes_late >> pad & 1u) && !rig.shapes.open[pad];
    }
    EXPECT("each follows its hand within 18 ms", furthest <= 100u);
    if (furthest > 100u) printf("%u away at %u\n", furthest, furthest_at);
    for (uint32_t n = 0; n < LINE_COUNT; n++) { line_t *e = &in.lines.line[n]; line_flat(&in.lines, e); line_moves(&in.lines, e, 3840, 0, 7000); }
    wait(1000);
    uint32_t reads = 0;
    for (uint32_t block = 0; block < 1000u; block++) { turn(); for (uint32_t n = 0; n < LINE_COUNT; n++) { reads += in.lines.line[n].seen != seen[n]; seen[n] = in.lines.line[n].seen; } }
    EXPECT("moves that rest are not read", reads <= 96u * 3u);
    if (reads > 96u * 3u) for (uint32_t n = 0; n < LINE_COUNT; n += 40u) { const line_t *e = &in.lines.line[n]; printf("%u reads; line %u state %u slide %u span %u rests %u read at %u touched %u out %d now %d due %u turn %u\n", reads, n, e->state, e->slide, e->span, e->rests, e->read_at, e->touched, e->out, value_at(&in, e->key), e->due, (uint8_t)in.moves_turn); }
    in.loops.loop[3].own[OWN_SHAPES + 2] = 1;
    for (uint32_t block = 0; block < 72u; block++) turn();
    EXPECT("a value that another hand moved is read again", own(3, OWN_SHAPES + 2) == 7000);
    EXPECT("the volumes are open", !missed);
}

static void small_rules_of_moves(void)
{
    fresh();
    static const uint8_t REPEATS[CONTROL_COUNT] = {[K4] = 1, [K5] = 1, [K6] = 1, [K7] = 1, [K8] = 1, [F3] = 1, [F4] = 1};
    for (uint32_t c = 0; c < CONTROL_COUNT; c++) EXPECT("which dials of a drum repeat", key_repeats(KEY_DRUMS + CONTROL_COUNT + c) == REPEATS[c]);
    line_t *e = lines_begin(&in.lines, 5, 0, 100, 50, 1);
    EXPECT("a new move has no points", e && e->head == NO_NODE && e->tail == NO_NODE && e->base == NO_NODE && e->reads == NO_NODE);
    EXPECT("sixteen bars at most", e && line_moves(&in.lines, e, 2u * LONGEST, 0, 100) && e->span == LONGEST);
    fresh();
    loop_of(0, 20, 4);
    loop_of(3, 20, 4);
    wait(300);
    own_set(&in, NO_HOLD, K4, 9000);
    line_t *newest = lines_find(&in.lines, sound_key(SOUND_BASS, J_FILTER));
    EXPECT("a turn goes to the youngest loop of the sound", newest && newest->pad == 3u);
    fresh();
    loop_of(3, 20, 4);
    loop_of(0, 20, 4);
    wait(300);
    own_set(&in, NO_HOLD, K4, 9000);
    newest = lines_find(&in.lines, sound_key(SOUND_BASS, J_FILTER));
    EXPECT("also when it lies before the older", newest && newest->pad == 0u);
    fresh();
    instrument_button(&in, KNOB_BANK, 1); instrument_button(&in, FADER_BANK, 1);
    instrument_button(&in, FADER_BANK, 0); instrument_button(&in, KNOB_BANK, 0);
    EXPECT("both banks pressed and let go are no tap", !in.automation && in.notice != SAYS_DROP);
}

static void a_moment_under_other_hands(void)
{
    fresh();
    uint32_t free = 0;
    while (free < CONTROL_KNOBS && !brief_at(&in, SCALE, free)) free++;
    press(SCALE);
    what_t w = what_at(&in, SCALE, free);
    uint32_t key = key_of(&in, &w, free);
    int32_t rests = value_at(&in, key);
    own_set(&in, SCALE, free, rests > 8000 ? 1000 : 15000);
    wait(50);
    EXPECT("a moment is on", in.briefs && value_at(&in, key) != rests);
    set_t held = in.now;
    swap_keep(&in);
    EXPECT("what is kept for the way back is the resting value", in.was.value[key / JOB_ROOM][key % JOB_ROOM] == rests && held.value[key / JOB_ROOM][key % JOB_ROOM] != rests);
    own_set(&in, SCALE, free, rests > 8000 ? 1000 : 15000);
    wait(50);
    let(SCALE);
    EXPECT("it is on its way back", in.briefs);
    own_set(&in, NO_HOLD, free, 5000);
    EXPECT("a lasting turn takes the value at once", value_at(&in, key) == 5000 && !in.briefs);
    wait(1000);
    EXPECT("and it stays", value_at(&in, key) == 5000);
}

static void volumes_go_on_in_the_take(void)
{
    fresh();
    loop_of(0, 0, 4);
    tap(FADER_BANK);
    own_set(&in, NO_HOLD, K2, 12000);
    goes_to(0, 950);
    loop_of(1, 20, 4);
    turn();
    uint32_t later = (in.loops.loop[1].origin - in.loops.top) % SND_SHAPE_ROUND;
    EXPECT("the take begins beside the top", loop_full(&in.loops.loop[1]) && later && own(1, OWN_SHAPES + 1) == 12000);
    EXPECT("the volume effect stands where it stood", rig.shapes.began[1] == (rig.shapes.began[SND_SHAPED_LOOPS + in.now.sound] + later) % SND_SHAPE_ROUND);
}

static void a_moved_speed_holds_all_along(void)
{
    fresh();
    loop_of(0, 0, 4);
    in.picked = 0;
    goes_to(0, 0);
    press(SEQ);
    draw(K3, SEQ);
    let(SEQ);
    wait(700);
    uint32_t left = 0;
    for (uint32_t n = 0; n < 8000u; n++) { turn(); left += !(in.loops.paced & 1u); }
    EXPECT("a loop whose speed moves is read by its pace in every block", !left);
}

static void moved_notes_begin_right_at_play(void)
{
    fresh();
    loop_of(0, 20, 4);
    in.picked = 0;
    goes_to(0, 0);
    press(SEQ);
    draw(K7, SEQ);
    let(SEQ);
    wait(700);
    const line_t *e = lines_find(&in.lines, own_key(0, OWN_PITCH));
    EXPECT("a moved pitch", e && line_runs(e));
    for (uint32_t n = 0; e && n < 12u; n++) {
        goes_to(0, 700u + n * 130u);
        instrument_button(&in, PLAY, 1); instrument_button(&in, PLAY, 0);
        for (uint32_t k = 0; k < 20u + n; k++) turn();
        instrument_button(&in, PLAY, 1); instrument_button(&in, PLAY, 0);
        turn();
        EXPECT("the first note after PLAY has the pitch of the beginning", !in.loops.stopped && own(0, OWN_PITCH) == line_value(&in.lines, e, at_of(0)));
    }
}

static void whole_loop_flat(void)
{
    fresh();
    loop_of(0, 20, 4);
    draw(K4, NO_HOLD);
    wait(800);
    int32_t before = is(0, J_FILTER);
    (void)before;
    press(KNOB_BANK);
    press(FADER_BANK);
    EXPECT("both together are the panel at rest", controls_hold(&in.controls) == FADER_BANK && controls_pair(&in.controls));
    instrument_turn(&in, K4, 700);
    wait(20);
    instrument_turn(&in, K4, 700);
    let(FADER_BANK);
    let(KNOB_BANK);
    EXPECT("never a tap", !in.automation && in.swapped == SWAPPED_NOTHING);
    int32_t flat = is(0, J_FILTER), least = VALUE_TOP, most = 0;
    for (uint32_t n = 0; n < 8000; n++) { turn(); least = is(0, J_FILTER) < least ? is(0, J_FILTER) : least; most = is(0, J_FILTER) > most ? is(0, J_FILTER) : most; }
    EXPECT("one value for the whole loop", least == flat && most == flat && lines_on() == 1);
    tap(BACK);
    least = VALUE_TOP; most = 0;
    for (uint32_t n = 0; n < 8000; n++) { turn(); least = is(0, J_FILTER) < least ? is(0, J_FILTER) : least; most = is(0, J_FILTER) > most ? is(0, J_FILTER) : most; }
    EXPECT("one step back brings the move", least < 2500 && most > 11000);
    tap(BACK);
    wait(3000);
    EXPECT("another takes it away", !lines_on() && is(0, J_FILTER) == VALUE_MIDDLE);
}

static void automation(void)
{
    fresh();
    loop_of(0, 20, 4);
    loop_of(1, 0, 4);
    wait(500);
    press(FADER_BANK);
    instrument_pad(&in, 0, 100);
    instrument_pad(&in, 1, 100);
    for (uint32_t n = 0; n < 40; n++) { instrument_turn(&in, K2, 200); wait(12); }
    wait(1500);
    EXPECT("no mute, no erase", in.loops.loop[0].state == LOOP_PLAYING && in.loops.loop[1].state == LOOP_PLAYING);
    instrument_pad(&in, 0, 0);
    instrument_pad(&in, 1, 0);
    let(FADER_BANK);
    EXPECT("GATE of both loops moves", lines_on() == 2 && lines_find(&in.lines, own_key(0, OWN_SHAPES + 1)) && lines_find(&in.lines, own_key(1, OWN_SHAPES + 1)));
    EXPECT("and no tap", !in.automation);
    uint32_t change = 0;
    float was = rig.shapes.target[0][1];
    for (uint32_t n = 0; n < 6000; n++) { turn(); change += rig.shapes.target[0][1] != was; was = rig.shapes.target[0][1]; }
    EXPECT("the sound hears it", change > 50);
    tap(BACK);
    EXPECT("one step back for both", !lines_on() && !own(0, OWN_SHAPES + 1) && !own(1, OWN_SHAPES + 1));

    tap(FADER_BANK);
    EXPECT("a tap switches it on", in.automation);
    instrument_turn(&in, K2, 9000);
    wait(20);
    EXPECT("on the sound in hand", rig.shapes.target[SND_SHAPED_LOOPS][1] > 0.5f && rig.shapes.target[SND_SHAPED_LOOPS + 1][1] == 0.0f && is(0, J_DELAY) == 0);
    loop_of(2, 22, 4);
    wait(100);
    EXPECT("a take keeps it as its own", own(2, OWN_SHAPES + 1) == 9000 && rig.shapes.target[2][1] > 0.5f && rig.shapes.target[0][1] == 0.0f);
    tap(FADER_BANK);
    wait(50);
    EXPECT("a tap ends it, the loop keeps its own", !in.automation && rig.shapes.target[SND_SHAPED_LOOPS][1] == 0.0f && own(2, OWN_SHAPES + 1) == 9000);
}

static void clear_is_one_press(void)
{
    fresh();
    loop_of(0, 20, 4);
    loop_of(1, 0, 4);
    draw(K4, NO_HOLD);
    press(KNOB_BANK);
    press(FADER_BANK);
    instrument_turn(&in, K6, 3000);
    let(FADER_BANK);
    let(KNOB_BANK);
    own_set(&in, SEQ, K6, 5000);
    in.picked_loop = 1;
    hand_turns(&in, own_key(1, OWN_LEVEL), 6000);
    own_set(&in, NO_HOLD, K1, 5000);
    tap(FADER_BANK);
    instrument_turn(&in, K1, 8000);
    wait(700);
    uint32_t lines = lines_on(), swing = in.loops.loop[1].swing;
    EXPECT("something of everything", lines == 4 && swing && in.shape[0]);
    press(GLOBE);
    wait(400);
    instrument_key(&in, RESET_KEY, 100);
    turn();
    EXPECT("cleared at the press", !loop_full(&in.loops.loop[0]) && !loop_full(&in.loops.loop[1]) && !lines_on());
    EXPECT("AUTOMATION off, its dials at rest", !in.automation && !in.shape[0]);
    EXPECT("values as before the loops' moves", is(0, J_FILTER) == VALUE_MIDDLE && is(0, J_DRIVE) == 0);
    EXPECT("sends stay", is(0, J_REVERB) == 5000);
    instrument_key(&in, RESET_KEY, 0);
    uint32_t step = in.loops.step;
    key(RESET_KEY, 40);
    let(GLOBE);
    EXPECT("nothing left: no step", in.loops.step == step);
    wait(300);
    loop_of(0, 20, 4);
    wait(300);
    EXPECT("the next loop starts clean", in.loops.loop[0].own[OWN_LEVEL] == OWN_NO_GAIN && !in.loops.loop[0].swing && !lines_on() && !in.loops.loop[1].own[OWN_SHAPES]);
    tap(BACK);
    tap(BACK);
    wait(50);
    EXPECT("one step brings everything back", loop_full(&in.loops.loop[0]) && loop_full(&in.loops.loop[1]) && lines_on() == lines && in.loops.loop[1].swing && in.automation && in.shape[0] == 8000);
    wait(3000);
    EXPECT("and it moves", is(0, J_DRIVE) == 3000);

    fresh();
    tap_pad(3);
    key(20, 60);
    wait(1500);
    press(GLOBE);
    wait(400);
    key(RESET_KEY, 30);
    let(GLOBE);
    EXPECT("a running take is cleared too", !loop_full(&in.loops.loop[3]) && in.loops.take == NO_PAD);
    tap(BACK);
    EXPECT("and comes back as a loop of the nearest length", in.loops.loop[3].state == LOOP_PLAYING && loop_period(&in.loops.loop[3]) == 3840u);
    fresh();
    tap_pad(3);
    step = in.loops.step;
    choose(RESET_KEY);
    EXPECT("a take that waits leaves nothing", in.loops.loop[3].state == LOOP_EMPTY && in.loops.take == NO_PAD && in.loops.step == step);
}

static void a_drum_by_holding(void)
{
    fresh();
    loop_of(0, LOW_D, 4);
    instrument_key(&in, LOW_D, 100);
    wait(200);
    EXPECT("not yet", drum_in_hand(&in) == NOBODY);
    wait(200);
    EXPECT("held 0.35 s it is in hand", drum_in_hand(&in) == LOW_D);
    instrument_turn(&in, K7, 3000);
    wait(20);
    instrument_key(&in, LOW_D, 0);
    EXPECT("its pitch alone, as a move", in.now.drum[LOW_D][K7] == VALUE_MIDDLE + 3000 && in.now.drum[LOW_C][K7] == VALUE_MIDDLE && lines_find(&in.lines, KEY_DRUMS + LOW_D * CONTROL_COUNT + K7));
    EXPECT("the sound in hand untouched", place_value(J_PITCH, 12) == is(0, J_PITCH));
    choose(LOW_DS);
    EXPECT("GLOBE and low D# takes the drums off the low keys", !in.route.drums_low);
    choose(LOW_DS);
    EXPECT("and puts them back", in.route.drums_low);
}

static void moves_stay_with_the_loop(void)
{
    fresh();
    loop_of(0, 20, 4);
    goes_to(0, 100);
    for (uint32_t n = 0; n < 3000; n++) { if (at_of(0) < 960u || n < 20u) own_set(&in, NO_HOLD, K4, 1000); else if (at_of(0) < 1920u) own_set(&in, NO_HOLD, K4, 5000); else break; turn(); }
    own_set(&in, NO_HOLD, K4, 9000);
    wait(700);
    for (uint32_t act = 0; act < 5; act++) {
        if (act == 1) { tap(PLAY); wait(1333); tap(PLAY); }
        if (act == 2) { choose(LOW_C); wait(700); }
        if (act == 3) { press(GLOBE); wait(400); instrument_key(&in, LOW_F, 100); let(GLOBE); }
        if (act == 4) { instrument_key(&in, LOW_F, 0); own_set(&in, SEQ, K1, place_value(J_COPY, 1)); wait(4500); EXPECT("twice as long", loop_period(&in.loops.loop[0]) == 7680u); }
        for (uint32_t round = 0; round < 3; round++) for (uint32_t part = 0; part < 3; part++) {
            static const int32_t WANT[3] = {1000, 5000, 9000};
            goes_to(0, 400 + part * 960);
            EXPECT("the same value at the same place", abs(is(0, J_FILTER) - WANT[part]) < 8);
        }
    }
}

static void longer_than_the_loop(void)
{
    fresh();
    loop_of(0, 20, 2);
    uint32_t period = loop_period(&in.loops.loop[0]);
    goes_to(0, 0);
    uint32_t start = instrument_tick(&in);
    static int32_t at_place[8000];
    static uint32_t when[8000];
    for (uint32_t since; (since = instrument_tick(&in) - start) < period * 5u / 2u;) { int32_t value = 500 + (int32_t)(since * 14000u / (period * 3u)); own_set(&in, NO_HOLD, K4, value); at_place[at_of(0)] = value; when[at_of(0)] = since; turn(); }
    wait(700);
    uint32_t wrong = 0;
    for (uint32_t n = 0; n < 8000; n++) { turn(); uint32_t at = at_of(0); int32_t was = at_place[at]; if (!was || when[at] < period * 3u / 2u + 60u || (at > period / 2u - 60u && at < period / 2u + 300u) || at < 40u || at > period - 40u) continue; if (abs(is(0, J_FILTER) - was) > 160 && wrong++ < 5u) printf("at %u: %d for %d\n", at, is(0, J_FILTER), was); }
    EXPECT("the last pass is what repeats", !wrong);
    if (wrong) printf("%u away\n", wrong);
}

static uint32_t lines_owned(const line_t *e, uint8_t *owners)
{
    uint32_t count = 0, passed = 0, last = e->head;
    for (uint32_t n = e->head; n != NO_NODE && count <= LINE_NODES; n = in.lines.node[n].next, count++) {
        EXPECT("each bend has one owner", n < LINE_NODES && !owners[n]);
        owners[n] = 1;
        EXPECT("inside its loop", in.lines.node[n].at < e->span);
        uint32_t since = line_since(e, in.lines.node[n].at, e->from);
        EXPECT("in their order", n == e->head || since > passed || last == e->head || (e->state == LINE_ASLEEP && since >= passed));
        passed = since;
        last = n;
    }
    EXPECT("counted, and the last is the last", count == e->nodes && (!count || last == e->tail));
    return count;
}

static void undo_and_random_hands(void)
{
    uint32_t seed = 7;
    fresh();
    for (uint32_t n = 0; n < 60000; n++) {
        seed = seed * 1664525u + 1013904223u;
        uint32_t what = seed >> 24, more = seed >> 8 & 0xFFFFu;
        if (what < 90) own_set(&in, what % 3u ? NO_HOLD : what % 2u ? SEQ : PARA, more % CONTROL_COUNT, (int32_t)(more % (VALUE_TOP + 1u)));
        else if (what < 110) tap_pad(more % 6u);
        else if (what < 140) key(more % KEY_COUNT, 20);
        else if (what < 146) tap(BACK);
        else if (what < 149) choose(more % LOW_KEYS);
        else if (what < 152) tap(FADER_BANK);
        else if (what < 156) tap(PLAY);
        else if (what < 158) { press(BACK); own_set(&in, BACK, K4, 0); let(BACK); }
        else if (what < 161) { press(BACK); tap_pad(more % 6u); let(BACK); }
        else if (what < 166) { press(FADER_BANK); instrument_pad(&in, more % 6u, 100); instrument_turn(&in, more % 8u, 2000); instrument_pad(&in, more % 6u, 0); let(FADER_BANK); }
        turn();
        static uint8_t owners[LINE_NODES];
        uint32_t used = 0;
        memset(owners, 0, sizeof owners);
        for (uint32_t e = 0; e < LINE_COUNT; e++) {
            const line_t *x = &in.lines.line[e];
            if (x->state == LINE_FREE) continue;
            if (x->state == LINE_ON) {
                EXPECT("a move belongs to a loop that is there", in.loops.loop[x->pad].state != LOOP_EMPTY || in.loops.fresh);
                EXPECT("one move a control", lines_find(&in.lines, x->key) == x);
                EXPECT("within the loop", !line_runs(x) || x->at < x->span);
            }
            used += lines_owned(x, owners);
        }
        for (uint32_t n = in.lines.free; n != NO_NODE; n = in.lines.node[n].next) { EXPECT("free once", !owners[n % LINE_NODES]); owners[n % LINE_NODES] = 1; used++; if (used > LINE_NODES) break; }
        EXPECT("no bend is lost", used == LINE_NODES);
        for (uint32_t p = 0; p < LOOP_COUNT; p++) for (uint32_t o = 0; o < OWN_COUNT; o++) EXPECT("own values in range", own(p, o) >= 0 && own(p, o) <= VALUE_TOP);
    }
}

static void a_full_store_is_said(void)
{
    fresh();
    loop_of(0, 20, 4);
    wait(200);
    for (uint32_t n = 0; n < LINE_COUNT; n++) if (in.lines.line[n].state == LINE_FREE) in.lines.line[n] = (line_t){.state = LINE_ON, .key = (uint16_t)(own_key(0, OWN_COUNT + n % 4u)), .pad = 9, .head = NO_NODE};
    in.notice = SAYS_NOTHING;
    own_set(&in, NO_HOLD, K4, 3000);
    EXPECT("no move left: the value holds and it is said", is(0, J_FILTER) == 3000 && in.notice == SAYS_FLAT);
    wait(3000);
    EXPECT("and stays", is(0, J_FILTER) == 3000);
    tap(BACK);
    EXPECT("one step back", is(0, J_FILTER) == VALUE_MIDDLE);
}

static void a_held_pad_has_the_knobs(void)
{
    fresh();
    loop_of(0, 20, 4);
    loop_of(1, 0, 4);
    wait(900);
    int32_t filter = is(in.now.sound, J_FILTER);
    uint32_t step = in.loops.step;
    instrument_pad(&in, 0, 100);
    wait(30);
    EXPECT("the press mutes", in.loops.loop[0].state == LOOP_MUTED);
    instrument_turn(&in, K1, -1500);
    turn();
    EXPECT("the first turn takes that back", in.loops.loop[0].state == LOOP_PLAYING && own(0, OWN_LEVEL) == OWN_NO_GAIN - 1500);
    for (uint32_t n = 0; n < 10; n++) { instrument_turn(&in, K1, -300); wait(20); }
    EXPECT("one hand, one step", in.loops.step == (uint16_t)(step + 1u));
    wait(2500);
    EXPECT("and no erasing under a turn", loop_full(&in.loops.loop[0]));
    instrument_turn(&in, K4, 900);
    turn();
    EXPECT("its own REVERB, not the sound's", own(0, OWN_REVERB) == 900 && rig.own[0].of[SND_OWN_REVERB] > 0.0f && rig.own[1].of[SND_OWN_REVERB] == 0.0f && is(in.now.sound, J_FILTER) == filter);
    static const uint8_t KNOB[] = {K2, K3, K6, K7}, WHICH[] = {SND_OWN_FILTER, SND_OWN_DELAY, SND_OWN_DECAY, SND_OWN_DRIVE};
    for (uint32_t n = 0; n < 4; n++) { EXPECT("at rest", rig.own[0].of[WHICH[n]] == 0.0f); instrument_turn(&in, KNOB[n], 700); turn(); EXPECT("each knob its own", rig.own[0].of[WHICH[n]] > 0.0f); }
    for (uint32_t n = 0; n < 12; n++) { instrument_turn(&in, K5, 32); wait(10); }
    EXPECT("higher by steps", in.loops.loop[0].transpose > 0 && in.loops.loop[1].transpose == 0);
    for (uint32_t n = 0; n < 12; n++) { instrument_turn(&in, K8, 32); wait(10); }
    EXPECT("begins later by sixteenths", in.loops.loop[0].start && in.loops.loop[0].start % TICKS_A_STEP == 0 && !in.loops.loop[1].start);
    instrument_pad(&in, 0, 0);
    wait(500);
    EXPECT("it repeats", lines_find(&in.lines, own_key(0, OWN_LEVEL)) && line_runs(lines_find(&in.lines, own_key(0, OWN_LEVEL))));
    instrument_turn(&in, K4, 700);
    wait(20);
    EXPECT("let go, the knobs are the sound's again", is(in.now.sound, J_FILTER) == filter + 700);
    instrument_pad(&in, 1, 100);
    instrument_turn(&in, K4, 700);
    wait(20);
    EXPECT("a hand that turns keeps what it turns, the press stays a mute", is(in.now.sound, J_FILTER) == filter + 1400 && in.loops.loop[1].state == LOOP_MUTED);
    wait(450);
    int32_t level = own(1, OWN_LEVEL);
    instrument_turn(&in, K1, -800);
    EXPECT("rested, it takes the pad's", own(1, OWN_LEVEL) == level - 800 && in.loops.loop[1].state == LOOP_PLAYING);
    for (uint32_t n = 0; n < 12; n++) { instrument_turn(&in, K5, 32); wait(10); }
    EXPECT("drums keep their pitch", in.loops.loop[1].transpose == 0 && own(1, OWN_PITCH) == OWN_MIDDLE);
    instrument_pad(&in, 1, 0);
    wait(500);
    instrument_pad(&in, 0, 100);
    instrument_pad(&in, 1, 100);
    int32_t was = own(0, OWN_LEVEL);
    instrument_turn(&in, K1, 500);
    EXPECT("two pads, both the same", own(0, OWN_LEVEL) == own(1, OWN_LEVEL) && own(0, OWN_LEVEL) != was);
    instrument_pad(&in, 0, 0);
    instrument_pad(&in, 1, 0);
    wait(500);
    press(FADER_BANK);
    instrument_pad(&in, 0, 100);
    wait(30);
    instrument_pad(&in, 0, 0);
    int32_t before = own(0, OWN_LEVEL);
    instrument_turn(&in, K1, -400);
    EXPECT("touched under FADER BANK: the same knobs without a mute", own(0, OWN_LEVEL) == before - 400 && in.loops.loop[0].state == LOOP_PLAYING);
    press(KNOB_BANK);
    instrument_turn(&in, K1, -400);
    wait(20);
    line_t *flat = lines_find(&in.lines, own_key(0, OWN_LEVEL));
    EXPECT("and both banks set it flat", !flat || !line_runs(flat));
    let(KNOB_BANK);
    let(FADER_BANK);
    wait(500);
    instrument_pad(&in, 0, 100);
    wait(1900);
    EXPECT("not before two seconds", loop_full(&in.loops.loop[0]));
    wait(200);
    instrument_pad(&in, 0, 0);
    EXPECT("held without a turn it erases", !loop_full(&in.loops.loop[0]));
}

static void setup_key(uint32_t k) { press(PATCH); wait(400); key(k, 60); let(PATCH); wait(700); }
static int runs_now(uint32_t pad, uint32_t job) { line_t *e = lines_find(&in.lines, sound_key(SOUND_BASS, job)); return e && line_runs(e) && e->pad == pad; }
static int swings(uint32_t job) { int32_t low = VALUE_TOP, high = 0; for (uint32_t n = 0; n < 260; n++) { wait(10); int32_t v = is(SOUND_BASS, job); low = v < low ? v : low; high = v > high ? v : high; } return high - low > 2000; }
static void a_setup_brings_its_moves(void)
{
    fresh();
    loop_of(0, 20, 4);
    wait(900);
    draw(K4, NO_HOLD);
    wait(2500);
    EXPECT("the move runs", runs_now(0, J_FILTER) && swings(J_FILTER));
    int32_t shape = is(SOUND_BASS, J_SHAPE);
    setup_key(6);
    EXPECT("stored", in.moment[6].used);
    draw(K8, NO_HOLD);
    wait(2500);
    tap_pad(0);
    wait(900);
    setup_key(6);
    EXPECT("called: its loop plays, its move runs", loop_sounds(&in.loops.loop[0]) && runs_now(0, J_FILTER) && swings(J_FILTER));
    EXPECT("the one made later does not", !lines_find(&in.lines, sound_key(SOUND_BASS, J_SHAPE)) && is(SOUND_BASS, J_SHAPE) == shape);
    setup_key(7);
    press(BACK); press(SEQ); let(SEQ); let(BACK);
    wait(700);
    EXPECT("all moves are off", !lines_on());
    setup_key(0);
    EXPECT("A1 knows none", !lines_on());
    setup_key(6);
    EXPECT("after another setup it comes back too", runs_now(0, J_FILTER) && swings(J_FILTER));
    tap(BACK);
    wait(700);
    EXPECT("one step back: it rests again", !lines_on());
    setup_key(6);
    EXPECT("and can be called again", runs_now(0, J_FILTER));
    press(PATCH); wait(400); key(6, 1300); let(PATCH); wait(700);
    EXPECT("emptied", !in.moment[6].used);
    for (uint32_t n = 0; n < LINE_COUNT; n++) EXPECT("nothing is kept for an empty key", !(in.lines.line[n].kept >> 6 & 1u));
    fresh();
    loop_of(0, 20, 4);
    wait(900);
    draw(K4, NO_HOLD);
    wait(2500);
    setup_key(6);
    tap(BACK);
    wait(200);
    EXPECT("the move is taken back", !lines_on());
    setup_key(6);
    EXPECT("the setup still has it", runs_now(0, J_FILTER));
    setup_key(0);
    instrument_pad(&in, 0, 100); wait(2300); instrument_pad(&in, 0, 0);
    wait(500);
    EXPECT("erased", !loop_full(&in.loops.loop[0]));
    loop_of(0, 20, 4);
    wait(900);
    setup_key(6);
    EXPECT("another loop on the pad does not get the old move", !lines_on());
}

static uint32_t briefs_on(void) { uint32_t on = 0; for (uint32_t n = 0; n < BRIEF_COUNT; n++) on += in.brief[n].key != NO_KEY; return on; }

static void moments_come_back(void)
{
    static const uint8_t HELD[] = {ARP, NOTE_REPEAT, SCALE, CHORD, PATCH, FX, SEQ, KNOB_BANK, GLOBE};
    for (uint32_t h = 0; h < sizeof HELD; h++) for (uint32_t c = 0; c < CONTROL_COUNT; c++) {
        uint32_t hold = HELD[h];
        if (!brief_at(&in, hold, c)) continue;
        fresh();
        loop_of(0, 20, 4);
        wait(900);
        instrument_fader(&in, 0, 800); instrument_fader(&in, 1, 800); instrument_fader(&in, 2, 800); instrument_fader(&in, 3, 800);
        wait(20);
        uint32_t step = in.loops.step;
        set_t before = in.now;
        press(hold);
        wait(300);
        EXPECT("holding changes nothing", !memcmp(&before, &in.now, sizeof before));
        if (c < CONTROL_KNOBS) for (uint32_t n = 0; n < 12; n++) { instrument_turn(&in, c, before.value[slot_of(what_at(&in, hold, c).job, what_at(&in, hold, c).sound)][what_at(&in, hold, c).job] > VALUE_MIDDLE ? -64 : 64); wait(10); }
        else { instrument_fader(&in, c - CONTROL_KNOBS, 300); wait(20); }
        int32_t rests;
        what_t w = what_at(&in, hold, c);
        EXPECT("it acts", memcmp(&before, &in.now, sizeof before));
        EXPECT("and shows where it rests", returns_now(&in, hold, c, &rests) && rests == before.value[slot_of(w.job, w.sound)][w.job]);
        EXPECT("on every sound under GLOBE", hold != GLOBE || c >= CONTROL_KNOBS || (in.now.value[SOUND_LEAD][w.job] != before.value[SOUND_LEAD][w.job] && in.now.value[SOUND_DRUMS][w.job] == before.value[SOUND_DRUMS][w.job]));
        EXPECT("on the drums under NOTE REPEAT", hold != NOTE_REPEAT || c >= CONTROL_KNOBS || w.sound == SOUND_DRUMS);
        wait(1000);
        EXPECT("as long as it is held", memcmp(&before, &in.now, sizeof before));
        let(hold);
        wait(60);
        EXPECT("a place comes back in one step, the rest glides", !JOB[w.job].places == (in.now.value[slot_of(w.job, w.sound)][w.job] != before.value[slot_of(w.job, w.sound)][w.job]));
        wait(100);
        before.sound = in.now.sound;
        EXPECT("back within a sixteenth", !memcmp(&before, &in.now, sizeof before) && !briefs_on() && !in.briefs);
        EXPECT("no move, no step, no tap", in.loops.step == (uint16_t)step && !lines_on() && !in.now.arps && !in.now.repeats && !in.now.scales && !in.now.chords);
    }
}

static void a_move_rests_under_a_moment(void)
{
    fresh();
    loop_of(0, 20, 4);
    wait(900);
    goes_to(0, 700);
    for (uint32_t n = 0; n < 30; n++) { own_set(&in, NO_HOLD, K4, 3000 + (int32_t)n * 200); wait(20); }
    wait(2500);
    static int32_t heard[4000];
    memset(heard, 0xFF, sizeof heard);
    for (uint32_t n = 0; n < 3000u; n++) { turn(); heard[at_of(0)] = is(SOUND_BASS, J_FILTER); }
    press(SCALE);
    instrument_turn(&in, K4, 5000);
    int32_t held = is(SOUND_BASS, J_FILTER);
    wait(1500);
    EXPECT("the move rests", is(SOUND_BASS, J_FILTER) == held);
    let(SCALE);
    wait(200);
    uint32_t wrong = 0;
    for (uint32_t n = 0; n < 6000u; n++) { turn(); uint32_t at = at_of(0); int32_t least = VALUE_TOP, most = -1; for (uint32_t near = at > 30 ? at - 30 : 0; near < at + 30 && near < 4000u; near++) if (heard[near] >= 0) { least = heard[near] < least ? heard[near] : least; most = heard[near] > most ? heard[near] : most; } wrong += most >= 0 && (is(SOUND_BASS, J_FILTER) < least - 60 || is(SOUND_BASS, J_FILTER) > most + 60); }
    EXPECT("and goes on in its place", !wrong);
    press(SCALE);
    instrument_turn(&in, K1, 5000);
    tap(PLAY);
    press(GLOBE); instrument_key(&in, RESET_KEY, 100); turn(); instrument_key(&in, RESET_KEY, 0); let(GLOBE);
    let(SCALE);
    wait(200);
    EXPECT("clearing all in a moment leaves nothing", !briefs_on() && is(SOUND_BASS, J_REVERB) == set_base(&in.now, SOUND_BASS, J_REVERB));
    press(PATCH);
    instrument_turn(&in, K4, 3000);
    wait(400);
    key(LOW_GS, 60);
    let(PATCH);
    wait(200);
    EXPECT("a stored moment has nothing of it", in.moment[LOW_GS].used && in.moment[LOW_GS].value[SOUND_BASS][J_FILTER] == set_base(&in.now, SOUND_BASS, J_FILTER));
    press(SCALE);
    instrument_turn(&in, K4, 3000);
    let(SCALE);
    wait(20);
    own_set(&in, NO_HOLD, K4, 9999);
    wait(300);
    EXPECT("a hand in the way back wins", is(SOUND_BASS, J_FILTER) == 9999);
}

static void clears_and_takes_back(void)
{
    press(GLOBE); wait(20); instrument_key(&in, RESET_KEY, 100); wait(20); instrument_key(&in, RESET_KEY, 0); let(GLOBE);
    wait(100);
    tap(BACK);
    wait(100);
}

static void what_waited_comes_back(void)
{
    fresh();
    loop_of(0, 20, 4);
    draw(K4, NO_HOLD);
    wait(2500);
    tap(PLAY);
    wait(100);
    int32_t stood = is(SOUND_BASS, J_FILTER);
    EXPECT("STOP leaves a move where it stood", in.loops.stopped && stood != set_base(&in.now, SOUND_BASS, J_FILTER));
    clears_and_takes_back();
    EXPECT("and there it stands after CLEAR ALL and <", in.loops.stopped && lines_on() == 1 && is(SOUND_BASS, J_FILTER) == stood);
    fresh();
    loop_of(0, 20, 4);
    goes_to(0, 500);
    loop_mute_at(&in.loops, 0, instrument_tick(&in) + 5000u);
    clears_and_takes_back();
    EXPECT("a loop that was to stop has stopped", in.loops.loop[0].state == LOOP_MUTED && !in.loops.waits);
    loop_mute_at(&in.loops, 0, instrument_tick(&in) + 5000u);
    clears_and_takes_back();
    EXPECT("one that was to play plays", in.loops.loop[0].state == LOOP_PLAYING && !in.loops.waits);
    goes_to(0, 500);
    uint32_t period = loop_period(&in.loops.loop[0]), origin = in.loops.loop[0].origin;
    EXPECT("the loop in hand is in hand again", in.picked == 0);
    own_set(&in, SEQ, K1, place_value(J_COPY, 1));
    EXPECT("a new length waits for the seam", in.loops.changes == 1u && loop_period(&in.loops.loop[0]) == period);
    clears_and_takes_back();
    EXPECT("a length that waited is there", !in.loops.changes && loop_period(&in.loops.loop[0]) == 2u * period && (in.loops.loop[0].origin - origin) % period == 0);
}

int main(void)
{
    what_waited_comes_back();
    a_setup_brings_its_moves();
    moments_come_back();
    a_move_rests_under_a_moment();
    a_held_pad_has_the_knobs();
    every_move_repeats();
    a_jump_stays_a_jump();
    the_seam_has_no_step();
    only_its_own_dial();
    small_rules_of_moves();
    a_hand_goes_on_past_the_end_of_a_take();
    a_seam_comes_in_time();
    a_seam_missed_is_made_up();
    moves_leave_room_for_notes();
    sleeping_moves_wake_in_time();
    a_knob_passes_over_when_its_button_is_let_go();
    a_flat_hold_leaves_the_other_moves();
    a_latched_beat_leaves_the_throws();
    a_moment_under_other_hands();
    volumes_go_on_in_the_take();
    a_moved_speed_holds_all_along();
    moved_notes_begin_right_at_play();
    whole_loop_flat();
    automation();
    clear_is_one_press();
    a_drum_by_holding();
    moves_stay_with_the_loop();
    longer_than_the_loop();
    a_full_store_is_said();
    undo_and_random_hands();
    sounding();
    printf("moves: %u of %u checks failed; %u bytes, a move %u\n", bad, checks, (unsigned)sizeof in.lines, (unsigned)sizeof(line_t));
    return bad != 0;
}

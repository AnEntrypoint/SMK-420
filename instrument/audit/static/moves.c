#ifndef M_SAFE
#include <string.h>
#include <stddef.h>
static void *heard_set(void *, int, size_t); static void *heard_copy(void *, const void *, size_t);
#define memset heard_set
#define memcpy heard_copy
#define memmove heard_copy
#endif
TESTHEAD
#include "lights.h"
#include "../screen/player.h"
#include "../screen/far.h"
#undef memset
#undef memcpy
#undef memmove
#include <signal.h>
#include <unistd.h>
#define QUIET __attribute__((no_sanitize("thread", "undefined")))
static screen_live_t live; static screen_far_t far_shown; static screen_view_t view; static screen_t glass; static uint16_t piece[SCR_PIXELS];
static uint32_t draw = 1;
QUIET static uint32_t pick(uint32_t n) { draw = draw * 1664525u + 1013904223u; return (draw >> 9) % n; }
static void beat(void) { instrument_run(&in, ms_whole, SND_BLOCK); frames += SND_BLOCK; ms_whole = (uint32_t)((uint64_t)frames * 17u / 750u); }
static void passes(uint32_t blocks) { while (blocks--) { beat(); main_loop(); } }
static uint32_t full_loops(void) { uint32_t n = 0; for (uint32_t p = 0; p < LOOP_COUNT; p++) n += (uint32_t)loop_full(&in.loops.loop[p]); return n; }
static uint32_t on_lines(void) { uint32_t n = 0; for (uint32_t p = 0; p < LINE_COUNT; p++) n += in.lines.line[p].state == LINE_ON; return n; }
static uint32_t moved_lines(void) { uint32_t n = 0; for (uint32_t p = 0; p < LINE_COUNT; p++) n += in.lines.line[p].state == LINE_ON && M_RUNS(&in.lines.line[p]); return n; }
static void sixteen(void)
{
    memset(chip, 0xFF, sizeof chip);
    memset(&in, 0, sizeof in);
    memset(&rig, 0, sizeof rig);
    snd_rig_start(&rig, tape, sizeof tape, room);
    instrument_begin(&in, &rig, sent, 0);
    ms_whole = frames = 0;
    places_find(&in.places, &FLASH);
    passes(500);
    for (uint32_t p = 0; p < LOOP_COUNT; p++) {
        instrument_pad(&in, p, 100); passes(40); instrument_pad(&in, p, 0);
        for (uint32_t n = 0; n < 6; n++) { uint32_t k = p & 1u ? 14u + (p + n * 5u) % 20u : (p + n) % 12u; instrument_key(&in, k, 100); passes(100); instrument_key(&in, k, 0); passes(130); }
        instrument_pad(&in, p, 100); passes(40); instrument_pad(&in, p, 0); passes(300);
    }
    passes(3000);
}
static uint16_t moving[LINE_COUNT]; static uint32_t movings;
static void hands_on(uint32_t blocks, uint32_t every)
{
    movings = 0;
    for (uint32_t own = 0; own < OWN_ROOM; own++) for (uint32_t p = 0; p < LOOP_COUNT && movings < LINE_COUNT; p++) { uint32_t key = own_key(p, own); if (own != OWN_SPEED && key_repeats(key) && driver_of(&in, key) != NO_PAD && !(movings & 7u)) moving[movings++] = (uint16_t)key; else if (movings & 7u) { uint32_t k = pick(KEY_LOOPS); if (key_repeats(k) && driver_of(&in, k) != NO_PAD) moving[movings++] = (uint16_t)k; } }
    for (uint32_t p = 0; p < LOOP_COUNT * OWN_COUNT && movings < LINE_COUNT; p++) { uint32_t key = own_key(p % LOOP_COUNT, p / LOOP_COUNT); if (key_repeats(key) && driver_of(&in, key) != NO_PAD) moving[movings++] = (uint16_t)key; }
    for (uint32_t n = 0; n < blocks; n++) {
        for (uint32_t m = 0; m < movings; m++) if ((n + m * 3u) % every == 0) hand_turns(&in, moving[m], (int32_t)pick(VALUE_TOP + 1u));
        beat();
    }
}
static uint32_t pads_down, buttons_down; static uint64_t keys_down;
enum { BY_NOBODY, BY_PAD, BY_KEY, BY_BUTTON, BY_KNOB, BY_FADER, BY_WHEEL, BY_PEDAL, BY_MOVE, BY_UNDO, BY_PAD_UNDO, BY_CLEAR, BY_MOMENT, BY_LOAD, BY_STEP_BACK, BY_KINDS };
static const char *const BY_NAME[BY_KINDS] = {"nobody", "a pad", "a key", "a button", "a knob", "a fader", "a wheel", "the pedal", "a move", "undo", "undo on a pad", "clear all", "a moment called", "a load asked", "a step back"};
static void lets_go(void) { for (uint32_t p = 0; p < PAD_COUNT; p++) if (pads_down >> p & 1u) instrument_pad(&in, p, 0); for (uint32_t k = 0; k < KEY_COUNT; k++) if (keys_down >> k & 1u) instrument_key(&in, k, 0); for (uint32_t b = 0; b < BUTTON_COUNT; b++) if (buttons_down >> b & 1u) instrument_button(&in, b, 0); pads_down = buttons_down = 0; keys_down = 0; }
static uint32_t hand(void)
{
    uint32_t n;
    switch (pick(28)) {
    case 0: case 1: n = pick(PAD_COUNT); pads_down ^= 1u << n; instrument_pad(&in, n, pads_down >> n & 1u ? 1u + pick(127) : 0u); return BY_PAD;
    case 2: case 3: case 4: case 5: n = pick(KEY_COUNT); keys_down ^= 1ull << n; instrument_key(&in, n, keys_down >> n & 1u ? 1u + pick(127) : 0u); return BY_KEY;
    case 6: case 7: case 8: n = buttons_down && pick(3) ? (uint32_t)__builtin_ctz(buttons_down) : pick(BUTTON_COUNT); buttons_down ^= 1u << n; instrument_button(&in, n, (int)(buttons_down >> n & 1u)); return BY_BUTTON;
    case 9: case 10: case 11: case 12: case 13: case 14: instrument_turn(&in, pick(CONTROL_KNOBS), (int32_t)pick(4000) - 2000); return BY_KNOB;
    case 15: case 16: case 17: instrument_fader(&in, pick(CONTROL_FADERS), pick(1024)); return BY_FADER;
    case 18: instrument_wheel(&in, (int32_t)pick(VALUE_TOP + 1u)); return BY_WHEEL;
    case 19: instrument_bend(&in, (int32_t)pick(16384) - 8192); return BY_WHEEL;
    case 20: instrument_pedal(&in, (int)pick(2)); return BY_PEDAL;
    case 21: case 22: case 23: n = pick(KEY_LIVE); if (key_repeats(n)) hand_turns(&in, n, (int32_t)pick(VALUE_TOP + 1u)); return BY_MOVE;
    case 24: undo(&in); return BY_UNDO;
    case 25: (void)pad_undo(&in, pick(LOOP_COUNT)); return BY_PAD_UNDO;
    case 26: if (pick(12)) return BY_NOBODY; clear_all(&in); return BY_CLEAR;
    default: n = pick(MOMENTS); if (in.moment[n].used) moment_call(&in, M_MOMENT(n)); return BY_MOMENT;
    }
}
static uint32_t broken; static const char *broken_what;
static void must(int ok, const char *what) { if (!ok) { broken++; broken_what = what; } }
#ifdef M_NODES
static uint8_t node_of[LINE_NODES];
static lines_t lines_were; static uint32_t wrong_line = LINE_COUNT;
static void line_told(const lines_t *l, const line_t *e)
{
    printf("key %u state %u touched %u taking %u steps %u full %u slide %u span %u from %u at %u nodes %u live %d base %u tail %u:", e->key, e->state, e->touched, e->taking, e->steps, e->full, e->slide, e->span, e->from, e->at, e->nodes, e->live, e->base, e->tail);
    for (uint32_t n = e->nodes ? e->head : (uint32_t)NO_NODE, left = 60; n < LINE_NODES && left; n = l->node[n].next, left--) printf(" %u=%d", l->node[n].at, l->node[n].value);
    printf("\n");
}
static void whole(void)
{
    const lines_t *l = &in.lines;
    uint32_t used = 0, free = 0;
    memset(node_of, 0, sizeof node_of);
    for (const line_t *e = l->line; e < l->line + LINE_COUNT; e++) {
        if (e->state == LINE_FREE) continue;
        must(e->pad < LOOP_COUNT || e->pad == NO_PAD, "the loop of a line");
        must(e->state != LINE_ON || e->pad < LOOP_COUNT, "the loop of a line which is on");
        if (!line_runs(e)) continue;
        must(e->span && e->span <= LONGEST, "the length of a line");
        uint32_t n = e->head, count = 0, last = NO_NODE, since = 0;
        while (n < LINE_NODES && count <= LINE_NODES) {
            must(!node_of[n], "a point in two lines");
            node_of[n] = 1;
            if (e->state != LINE_COMING && !e->taking) must(l->node[n].at < e->span, "a point behind the end");
            uint32_t at = line_since(e, l->node[n].at, e->from);
            if (e->state != LINE_COMING) { if (count && at <= since && wrong_line == LINE_COUNT) wrong_line = (uint32_t)(e - l->line); must(!count || at > since, "points out of order"); }
            since = count ? at : 0; last = n; count++;
            n = l->node[n].next;
        }
        must(n == NO_NODE && last == e->tail && count == e->nodes, "the chain of a line");
        used += count;
    }
    for (uint32_t n = l->free; n < LINE_NODES && free <= LINE_NODES; n = l->node[n].next) { must(!node_of[n], "a free point in a line"); node_of[n] = 1; free++; }
    must(used == l->used && used + free == LINE_NODES, "points lost");
}
#else
static uint8_t chunk_of[LINE_CHUNKS];
static void whole(void)
{
    const lines_t *l = &in.lines;
    uint32_t used = 0, taken = 0;
    memset(chunk_of, 0, sizeof chunk_of);
    for (const line_t *e = l->line; e < l->line + LINE_COUNT; e++) {
        if (e->state == LINE_FREE) continue;
        must(e->state != LINE_ON || e->pad < LOOP_COUNT, "the loop of a line which is on");
        must(e->points <= LINE_POINTS && (!e->points || (e->span && e->span <= LONGEST && e->from < e->points && e->at < e->points)), "the length of a line");
        for (uint32_t b = 0; b < LINE_PIECES; b++) if (e->chunk[b] != NO_CHUNK) { if (e->chunk[b] >= LINE_CHUNKS) { must(0, "a piece which is none"); continue; } must(!chunk_of[e->chunk[b]]++, "a piece in two lines"); must(l->taken[e->chunk[b]], "a free piece in a line"); must(b * CHUNK_POINTS < e->points, "a piece behind the end"); used++; }
    }
    for (uint32_t c = 0; c < LINE_CHUNKS; c++) taken += l->taken[c];
    must(used == l->used && used == taken, "pieces lost");
}
#endif
static uint32_t seen_on, last_by;
static void look(void)
{
    screen_player(&live, &in, ms_whole, &view);
    screen_far(&far_shown, &in.far, view.held ? controls_hold(&in.controls) : NO_HOLD, ms_whole, &view);
    uint8_t lit[BUTTON_COUNT]; colour_t pad[PAD_COUNT];
    lights_buttons(&in, &view, lit);
    lights_pads(&in, &view, pad);
}
static void lane(void)
{
    const screen_extra_t *x = &live.extra;
    if (x->lanes == LANE_NONE) return;
    seen_on++;
    for (uint32_t n = 0; n < SCREEN_LANE; n++) must(x->lane[n] >= 0 && x->lane[n] < 1024, "a value of the lane");
    must(x->lane_at <= 238u && x->lane_from < SCREEN_LANE && x->lane_written <= SCREEN_LANE, "a place of the lane");
}
#ifdef M_SAFE
static void draws(void) { screen_rect_t r; for (uint32_t turns = 0; turns < 2000 && (screen_next(&glass, &view, &r, piece) || screen_busy(&glass)); turns++) {} }
#ifdef M_NODES
static int order(void)
{
    lines_start(&in.lines);
    line_t *e = lines_begin(&in.lines, 140, 3, 2270, 0, 1);
    (void)line_moves(&in.lines, e, LONGEST, 41, 2270);
    e->taking = 1;
    for (uint32_t t = 42; t <= 321; t++) (void)line_goes_on(&in.lines, e, t);
    line_fits(&in.lines, e, 240, 240, 0);
    printf("take cut to 240 at tick 321, the hand still on it: ");
    line_told(&in.lines, e);
    e->live = 1397;
    (void)line_goes_on(&in.lines, e, 323);
    printf("two ticks later, the hand at 1397: ");
    line_told(&in.lines, e);
    whole();
    printf("lines alone: %s\n", broken ? broken_what : "in order");
    uint32_t bad = broken, told = 0, tried = 0;
    for (uint32_t knob = 0; knob < 8; knob++) for (uint32_t first = 100; first <= 500; first += 200) for (uint32_t ends = 600; ends <= 4000; ends += 50) {
        memset(chip, 0xFF, sizeof chip); memset(&in, 0, sizeof in); memset(&rig, 0, sizeof rig);
        snd_rig_start(&rig, tape, sizeof tape, room);
        instrument_begin(&in, &rig, sent, 0);
        ms_whole = frames = 0; broken = 0; wrong_line = LINE_COUNT;
        places_find(&in.places, &FLASH);
        passes(500);
        uint32_t since = ms_whole, down = 0, played = 0, up = 0, closed = 0, runs = 0;
        for (uint32_t n = 0; ms_whole - since < ends + 1500u && !broken; n++) {
            uint32_t now = ms_whole - since;
            if (!down) { instrument_pad(&in, 3, 100); down = 1; }
            if (!up && now >= 40) { instrument_pad(&in, 3, 0); up = 1; }
            if (!played && now >= 60) { instrument_key(&in, 0, 100); played = 1; }
            if (played == 1 && now >= 120) { instrument_key(&in, 0, 0); played = 2; }
            if (!closed && now >= ends) { instrument_pad(&in, 3, 100); closed = 1; }
            if (closed == 1 && now >= ends + 40u) { instrument_pad(&in, 3, 0); closed = 2; }
            if (now >= first && n % 14u == 0) instrument_turn(&in, knob, now / 400u & 1u ? -300 : 300);
            passes(1);
            whole();
            runs += moved_lines();
        }
        tried += runs != 0;
        if (broken && told++ < 12) { const line_t *w = &in.lines.line[wrong_line % LINE_COUNT]; printf("empty pad struck, drum L1 at 60 ms, knob %u turned from %u ms on without a pause, pad struck again at %u ms: %s %u ms after the first strike, the loop has %u ticks\n  ", knob + 1u, first, ends, broken_what, ms_whole - since, loop_period(&in.loops.loop[3])); line_told(&in.lines, w); }
        bad += broken;
    }
    printf("%u takes with a move, %u of them out of order\n", tried, told);
    return bad != 0;
}
#else
static int order(void) { return 0; }
#endif
int main(int count, char **words)
{
    if (count > 1 && !strcmp(words[1], "order")) return order();
    uint32_t rounds = count > 1 ? (uint32_t)atoi(words[1]) : 40, most_lines = 0, most_moved = 0, steps = 0, loads = 0;
    screen_start(&glass);
    for (uint32_t r = count > 2 ? (uint32_t)atoi(words[2]) : 0u; r < rounds; r++) {
        draw = r + 1u;
        pads_down = buttons_down = 0; keys_down = 0;
        sixteen();
        uint32_t there = full_loops();
        if (r & 1u) hands_on(4000, 40u + r * 13u % 400u);
        if (!r) printf("%u loops\n", there);
        uint32_t lines = on_lines(), runs = moved_lines();
        if (lines > most_lines) most_lines = lines;
        if (runs > most_moved) most_moved = runs;
        in.store.what = 0; in.store.place = 1; in.store.state = STORE_WRITES; main_loop(); must(in.store.state == STORE_DONE, "the store");
        for (uint32_t n = 0; n < 60000; n++) {
            last_by = BY_NOBODY;
            if (pick(6) == 0) { last_by = hand(); steps++; }
            if (n % 9000u == 8999u) { lets_go(); if (in.store.state == STORE_CLOSED && in.bring.state == BRING_NONE) { bring_asks(&in, 1); loads++; } }
#ifdef M_NODES
            lines_were = in.lines;
#endif
            uint32_t by = last_by;
            passes(1);
            whole();
#ifdef M_NODES
            if (broken && wrong_line < LINE_COUNT) { const line_t *e = &in.lines.line[wrong_line]; const loop_t *o = &in.loops.loop[e->pad % LOOP_COUNT]; printf("after %s, loop %u state %u period %u speed %d held %d now-origin %d\nbefore ", BY_NAME[by], e->pad, o->state, loop_period(o), o->speed, o->held, (int)(instrument_tick(&in) - o->origin)); line_told(&lines_were, &lines_were.line[wrong_line]); printf("after "); line_told(&in.lines, e); }
#endif
            if (n % 97u == 0) { screen_touch(&live, pick(CONTROL_COUNT), ms_whole); look(); lane(); }
            if (n % 1999u == 0) draws();
            if (broken) { printf("BROKEN round %u block %u: %s, %u times\n", r, n, broken_what, broken); return 1; }
        }
    }
    printf("%u rounds, %u hands, %u loads, up to %u lines on, %u with a move, the lane was shown %u times: nothing broken\n", rounds, steps, loads, most_lines, most_moved, seen_on);
    return seen_on && most_moved > 60u ? 0 : 2;
}
#else
static volatile int outside_; static volatile unsigned long words_; static unsigned long heard, next_at, every_at, limit, strays, writes_in; static const void *stray_at; static uint32_t fires; static void (*fire)(void);
static uint8_t main_wrote[sizeof in], other_read[sizeof in], other_wrote[sizeof in]; static int maps;
extern char __executable_start, _end;
static char *stack_top;
static void ends(int which) { (void)which; static const char T[] = "SIGNAL: the read went outside or never ended\n"; (void)!write(1, T, sizeof T - 1u); _exit(3); }
QUIET static void touch(const void *p, size_t n, int writes)
{
    words_ += (n + 3u) / 4u;
    uintptr_t a = (uintptr_t)p;
    if (maps && a - (uintptr_t)&in < sizeof in) { uint8_t *to = outside_ == 1 ? writes ? main_wrote : 0 : outside_ == 2 ? writes ? other_wrote : other_read : 0; for (size_t b = 0; to && b < n; b++) to[a - (uintptr_t)&in + b] = 1; }
    if (outside_ != 1) return;
    if (writes && a - (uintptr_t)&in < sizeof in) writes_in++;
    if (!((a >= (uintptr_t)&__executable_start && a < (uintptr_t)&_end) || (a < (uintptr_t)stack_top && a > (uintptr_t)stack_top - (4u << 20)))) { strays++; stray_at = p; }
    heard++;
    if (limit && heard > limit) ends(0);
    if (heard < next_at || !fire) return;
    next_at = heard + every_at;
    outside_ = 2;
    fire();
    outside_ = 1;
    fires++;
}
QUIET static void *heard_set(void *a, int v, size_t n) { touch(a, n, 1); return memset(a, v, n); }
QUIET static void *heard_copy(void *a, const void *b, size_t n) { touch(b, n, 0); touch(a, n, 1); return memmove(a, b, n); }
#define HOOK(n) QUIET void __tsan_read##n(void *p) { touch(p, n, 0); } QUIET void __tsan_write##n(void *p) { touch(p, n, 1); } QUIET void __tsan_unaligned_read##n(void *p) { touch(p, n, 0); } QUIET void __tsan_unaligned_write##n(void *p) { touch(p, n, 1); } QUIET void __tsan_volatile_read##n(void *p) { touch(p, n, 0); } QUIET void __tsan_volatile_write##n(void *p) { touch(p, n, 1); }
HOOK(1) HOOK(2) HOOK(4) HOOK(8) HOOK(16)
QUIET void __tsan_read_range(void *p, unsigned long n) { touch(p, n, 0); }
QUIET void __tsan_write_range(void *p, unsigned long n) { touch(p, n, 1); }
QUIET void __tsan_init(void) {}
static struct { instrument_t in; snd_rig_t rig; screen_live_t live; screen_far_t far_shown; screen_view_t view; uint32_t ms, frames; } kept_;
QUIET static void keeps(void) { memcpy(&kept_.in, &in, sizeof in); memcpy(&kept_.rig, &rig, sizeof rig); memcpy(&kept_.live, &live, sizeof live); memcpy(&kept_.far_shown, &far_shown, sizeof far_shown); memcpy(&kept_.view, &view, sizeof view); kept_.ms = ms_whole; kept_.frames = frames; }
QUIET static void again_there(void) { memcpy(&in, &kept_.in, sizeof in); memcpy(&rig, &kept_.rig, sizeof rig); memcpy(&live, &kept_.live, sizeof live); memcpy(&far_shown, &kept_.far_shown, sizeof far_shown); memcpy(&view, &kept_.view, sizeof view); ms_whole = kept_.ms; frames = kept_.frames; }
static uint32_t shown_control, shown_key, happening, happened;
enum { HAP_NOTHING, HAP_UNDO, HAP_PAD_BACK, HAP_CLEARS, HAP_MOMENT, HAP_ONE_MOVE, HAP_ONE_FLAT, HAP_DROPPED, HAP_ERASED_PAD, HAP_TAKES, HAP_OTHER_SOUND, HAP_FASTER, HAP_MANY, HAP_HAPPENS };
static const char *const HAP_NAME[HAP_HAPPENS] = {"only time", "undo", "undo on the pad", "clear all", "a moment", "the same move goes on", "it goes flat", "all lines are dropped", "the loop is erased", "a take begins", "another sound", "loops go faster", "twenty hands"};
static void happens(void)
{
    if (!happened++) switch (happening) {
    case HAP_UNDO: undo(&in); break;
    case HAP_PAD_BACK: for (uint32_t p = 0; p < LOOP_COUNT; p++) (void)pad_undo(&in, p); break;
    case HAP_CLEARS: clear_all(&in); break;
    case HAP_MOMENT: moment_call(&in, M_MOMENT(0)); break;
    case HAP_ONE_MOVE: hand_turns(&in, shown_key, (int32_t)pick(VALUE_TOP + 1u)); break;
    case HAP_ONE_FLAT: hand_moves(&in, shown_key, 5000, 1, 0); break;
    case HAP_DROPPED: for (uint32_t n = 0; n < LINE_COUNT; n++) line_drop(&in.lines, &in.lines.line[n]); break;
    case HAP_ERASED_PAD: for (uint32_t p = 0; p < LOOP_COUNT; p++) loop_change(&in.loops, p, LOOP_NEW); break;
    case HAP_TAKES: instrument_button(&in, REC, 1); instrument_button(&in, REC, 0); instrument_key(&in, 3, 100); break;
    case HAP_OTHER_SOUND: value_put(&in, 0, J_SOUND, (int32_t)pick(VALUE_TOP + 1u)); break;
    case HAP_FASTER: speed_all(&in, 1); break;
    case HAP_MANY: for (uint32_t n = 0; n < 20; n++) (void)hand(); break;
    default: break;
    }
    beat();
}
static int shows(void)
{
    for (uint32_t c = 0; c < CONTROL_COUNT; c++) { line_view_t to; if (line_shown(&in, NO_HOLD, c, &to) == SEEN_MOVE) { what_t w = what_at(&in, NO_HOLD, c); shown_control = c; shown_key = key_of(&in, &w, c); return 1; } }
    return 0;
}
static void looks(uint32_t each)
{
    in.moment[0] = in.now; in.moment[0].used = 1;
    for (uint32_t s = 0; s < 4 && !shows(); s++) { for (uint32_t c = K4; c <= K8; c++) { what_t w = what_at(&in, NO_HOLD, c); uint32_t key = key_of(&in, &w, c); if (key != NO_KEY && key_repeats(key) && driver_of(&in, key) != NO_PAD) for (uint32_t n = 0; n < 900; n++) { if (n % 60 == 0) hand_turns(&in, key, (int32_t)pick(VALUE_TOP + 1u)); beat(); } } if (!shows()) { value_put(&in, 0, J_SOUND, (int32_t)(s * 4000u)); passes(200); } }
    printf("%u loops, %u lines, %u with a move, the screen shows one: %s\n", full_loops(), on_lines(), moved_lines(), shows() ? "yes" : "NO");
    if (!shows()) { broken++; return; }
    for (uint32_t rounds = 0; rounds < 2; rounds++) {
        passes(400 * rounds);
        memset(&live, 0, sizeof live); live.starts = 2;
        screen_touch(&live, shown_control, ms_whole);
        if (rounds) look();
        keeps();
        heard = strays = writes_in = 0; fire = 0; limit = 0; outside_ = 1; look(); outside_ = 0;
        unsigned long whole_look = heard;
        limit = whole_look * 40u + 4000000u;
        printf("one look reads or writes %lu times, %lu writes into the instrument\n", whole_look, writes_in);
        for (happening = 0; happening < HAP_HAPPENS; happening++) {
            uint32_t wrong = 0, ran = 0; unsigned long out = 0, slowest = 0;
            for (uint32_t n = 0; n < each; n++) {
                again_there();
                happened = 0; pads_down = buttons_down = 0; keys_down = 0; draw = n + 1u;
                next_at = 1u + (unsigned long)n * whole_look / each; every_at = n & 1u ? 1500u : ~0ul >> 1; heard = strays = 0; fire = happens; broken = 0; seen_on = 0;
                outside_ = 1; look(); outside_ = 0;
                lane();
                ran += happened != 0; wrong += broken != 0; out += strays; if (heard > slowest) slowest = heard;
            }
            printf("%-24s %u looks cut in, %u with a value outside its range, %lu reads outside, the longest %lu\n", HAP_NAME[happening], ran, wrong, out, slowest);
            fflush(stdout);
            if (wrong || out) bad++;
            broken = 0;
        }
    }
}
#define M_PART(m) {#m, offsetof(instrument_t, m), sizeof in.m}
static const struct { const char *name; size_t at, size; } M_PARTS[] = {M_PART(now), M_PART(was), M_PART(coming), M_PART(moment), M_PART(aside), M_PART(store), M_PART(bring), M_PART(places), M_PART(loops), M_PART(lines), M_PART(beat), M_PART(controls), M_PART(far), M_PART(phrase), M_PART(phrase_aside), M_PART(phrases), M_PART(change), M_PART(shape)};
static void random_hands(void) { if (in.bring.state == BRING_ASKED || in.bring.state == BRING_NONE) { for (uint32_t n = pick(4); n--;) (void)hand(); } beat(); }
static void loads_in(void)
{
    in.moment[0] = in.now; in.moment[0].used = 1; in.moment[3] = in.now; in.moment[3].used = 1;
    in.store.what = 0; in.store.place = 1; in.store.state = STORE_WRITES; main_loop();
    if (in.store.state != STORE_DONE) { printf("not stored\n"); bad++; return; }
    passes(4000);
    keeps();
    uint32_t loaded = 0; maps = 1; limit = 0;
    for (uint32_t n = 0; n < 400; n++) {
        again_there(); draw = n + 1u; pads_down = buttons_down = 0; keys_down = 0;
        bring_asks(&in, 1);
        if (in.bring.state != BRING_ASKED) { printf("not asked\n"); bad++; return; }
        heard = 0; next_at = 1u + pick(400); every_at = 200u + pick(3000); fire = random_hands; outside_ = 1;
        main_loop();
        outside_ = 0;
        maps = 0; for (uint32_t b = 0; b < 3000 && in.bring.state != BRING_NONE; b++) beat(); maps = 1;
        loaded += in.bring.state == BRING_NONE && full_loops() > 8u;
    }
    maps = 0;
    printf("%u loads with hands in between, %u interrupts, %u came whole\n", 400u, fires, loaded);
    for (size_t p = 0; p < sizeof M_PARTS / sizeof *M_PARTS; p++) {
        uint32_t w = 0, r = 0, both = 0;
        for (size_t b = M_PARTS[p].at; b < M_PARTS[p].at + M_PARTS[p].size; b++) { w += main_wrote[b]; r += main_wrote[b] && other_read[b]; both += main_wrote[b] && other_wrote[b]; }
        if (w) printf("%-14s the main loop writes %u bytes, the interrupt reads %u and writes %u of them\n", M_PARTS[p].name, w, r, both);
        if ((r || both) && strcmp(M_PARTS[p].name, "bring")) bad++;
        for (size_t b = M_PARTS[p].at; !strcmp(M_PARTS[p].name, "bring") && b < M_PARTS[p].at + M_PARTS[p].size; b++) if (main_wrote[b] && (other_read[b] || other_wrote[b])) { uint32_t is = b - M_PARTS[p].at != offsetof(bring_t, state); printf("  byte %zu of bring%s\n", b - M_PARTS[p].at, is ? "" : " (the state)"); bad += is; }
    }
}
extern volatile unsigned long blocks_; void trace_begin(void); void trace_keep(int); void trace_print(int);
static struct { unsigned long most, seconds; uint32_t hold, lines, count; } cost[BY_KINDS];
static unsigned long worst_;
static unsigned long now_cost(void) { return M_STEPS ? blocks_ : words_; }
static void bursts(uint32_t rounds)
{
    unsigned long most = 0, later = 0, over[5] = {0}, tries = 0;
    uint32_t hands_most = 0, lines_most = 0, plays_most = 0;
    in.moment[1] = in.now; in.moment[1].used = 1;
    for (uint32_t r = 0; r < 6; r++) {
        if (r) passes(700u * r);
        keeps();
        for (uint32_t n = 0; n < rounds; n++) {
            again_there();
            draw = n * 7u + r + 1u; pads_down = buttons_down = 0; keys_down = 0;
            uint32_t hands = 1u + pick(8);
            trace_begin();
            unsigned long since = now_cost();
            for (uint32_t h = 0; h < hands; h++) (void)hand();
            beat();
            since = now_cost() - since;
            tries++;
            for (uint32_t k = 0; k < 5; k++) over[k] += since > (10000ul << k);
            if (since > most) { most = since; hands_most = hands; lines_most = on_lines(); plays_most = full_loops(); trace_keep(0); }
            for (uint32_t b = 0; b < 30; b++) {
                trace_begin();
                since = now_cost(); beat(); since = now_cost() - since;
                if (since > later) { later = since; trace_keep(1); }
            }
        }
    }
    printf("up to 8 hands in one block on 16 loops with moves, %lu tries: %lu at most (%u hands, %u lines and %u loops after it), over 10000 %lu, over 20000 %lu, over 40000 %lu, over 80000 %lu, over 160000 %lu; in the 30 blocks after it %lu at most\n", tries, most, hands_most, lines_most, plays_most, over[0], over[1], over[2], over[3], over[4], later);
    trace_print(0); trace_print(1);
}
#ifdef M_KEEPS
static uint32_t lines_in(uint32_t state) { uint32_t n = 0; for (uint32_t p = 0; p < LINE_COUNT; p++) n += in.lines.line[p].state == state; return n; }
static void calls(uint32_t key) { in.choice_ms[key] = in.ms; choice(&in, PATCH, key, 1); choice(&in, PATCH, key, 0); }
static void called(void)
{
    unsigned long most[3] = {0, 0, 0};
    uint32_t slept = 0, woke = 0;
    sixteen();
    calls(LOW_A);
    movings = 0;
    for (uint32_t p = 0; p < LOOP_COUNT; p++) { uint32_t key = own_key(p, OWN_LEVEL); if (key_repeats(key) && driver_of(&in, key) != NO_PAD) moving[movings++] = (uint16_t)key; }
    for (uint32_t key = KEY_LOOPS; key-- && movings < LINE_COUNT;) if (key_repeats(key) && driver_of(&in, key) != NO_PAD) moving[movings++] = (uint16_t)key;
    for (uint32_t n = 0; n < 6000; n++) { for (uint32_t m = 0; m < movings; m++) if ((n + m * 3u) % 300u == 0) hand_turns(&in, moving[m], (int32_t)pick(VALUE_TOP + 1u)); beat(); }
    passes(2000);
    calls(LOW_GS);
    uint32_t kept = 0;
    for (uint32_t p = 0; p < LINE_COUNT; p++) kept += in.lines.line[p].state == LINE_ON && in.lines.line[p].kept >> LOW_GS & 1u;
    for (uint32_t n = 0; n < 200; n++) {
        unsigned long since = now_cost(); calls(LOW_A); beat(); since = now_cost() - since;
        if (since > most[0]) most[0] = since;
        passes(5 + n);
        slept = lines_in(LINE_ASLEEP);
        trace_begin();
        since = now_cost(); calls(LOW_GS); beat(); since = now_cost() - since;
        if (since > most[1]) { most[1] = since; trace_keep(0); }
        woke = lines_in(LINE_ON);
        for (uint32_t b = 0; b < 30; b++) { since = now_cost(); beat(); since = now_cost() - since; if (since > most[2]) most[2] = since; }
        passes(300);
    }
    printf("%u moves kept by one key, %u asleep before it is called, %u run after it: the block that puts them to sleep %lu at most, the block that wakes them %lu at most, the 30 blocks after it %lu at most\n", kept, slept, woke, most[0], most[1], most[2]);
    if (kept < LINE_COUNT || slept < LINE_COUNT || woke < LINE_COUNT) { printf("NOT all %u moves\n", (uint32_t)LINE_COUNT); exit(3); }
}
#else
static void called(void) {}
#endif
static void costs(uint32_t rounds)
{
    unsigned long since, plain = 0, sum = 0, still = 0, still_sum = 0, touched_most = 0, sounds = 0;
    sixteen();
    for (uint32_t n = 0; n < 8000; n++) { since = now_cost(); beat(); since = now_cost() - since; sum += since; if (since > plain) plain = since; }
    printf("16 loops, no move: a block takes %lu on average, %lu at most\n", sum / 8000u, plain);
    hands_on(6000, 300);
    for (uint32_t n = 0; n < 8000; n++) { since = now_cost(); beat(); since = now_cost() - since; still_sum += since; if (since > still) still = since; }
    printf("%u lines, %u with a move, nobody touches: %lu on average, %lu at most\n", on_lines(), moved_lines(), still_sum / 8000u, still);
    for (uint32_t n = 0; n < 4000; n++) { for (uint32_t m = 0; m < movings; m++) if (n % 100u == 0) hand_turns(&in, moving[m], (int32_t)pick(VALUE_TOP + 1u)); since = now_cost(); beat(); since = now_cost() - since; if (since > touched_most) touched_most = since; }
    printf("all lines written at once: %lu at most in the block, hands not counted\n", touched_most);
    for (uint32_t n = 0; n < 2000; n++) { beat(); since = now_cost(); snd_rig_block(&rig, left, right, SND_BLOCK); since = now_cost() - since; sounds += since; }
    printf("the sound of one block for scale: %lu on average\n", sounds / 2000u);
    bursts(rounds * 60u);
    for (uint32_t r = 0; r < rounds; r++) {
        draw = r + 77u; pads_down = buttons_down = 0; keys_down = 0;
        sixteen();
        hands_on(5000, 100u + r % 5u * 90u);
        in.store.what = 0; in.store.place = 1; in.store.state = STORE_WRITES; main_loop();
        in.moment[1] = in.now; in.moment[1].used = 1;
        for (uint32_t n = 0; n < 12000; n++) {
            uint32_t kind = BY_NOBODY, lines = on_lines(), hold = controls_hold(&in.controls);
            if (n % 4000u == 3999u && in.bring.state == BRING_NONE) { lets_go(); bring_asks(&in, 1); main_loop(); kind = BY_LOAD; }
            trace_begin();
            since = now_cost();
            if (pick(5) == 0 && kind == BY_NOBODY) kind = hand();
            if (n % 3000u == 2999u) { hands_on(0, 1); since = now_cost(); steps_back(&in, in.loops.step, ~0u); kind = BY_STEP_BACK; }
            beat();
            since = now_cost() - since;
            if (since > worst_) { worst_ = since; trace_keep(2); }
            main_loop();
            cost[kind].count++;
            if (since > cost[kind].most) { cost[kind].most = since; cost[kind].hold = hold; cost[kind].lines = lines; }
        }
    }
    trace_print(2);
    for (uint32_t k = 0; k < BY_KINDS; k++) if (cost[k].count) printf("%-18s %8u blocks, the most in one block %lu, %.1f times a block without moves, button held %d, %u lines on\n", BY_NAME[k], cost[k].count, cost[k].most, (double)cost[k].most * 8000.0 / (double)sum, cost[k].hold == NO_HOLD ? -1 : (int)cost[k].hold, cost[k].lines);
}
int main(int count, char **words)
{
    char here; stack_top = &here + 4096;
    signal(SIGSEGV, ends); signal(SIGBUS, ends);
    if (count > 1 && !strcmp(words[1], "called")) { called(); trace_print(0); return 0; }
    if (count > 1 && !strcmp(words[1], "costs")) { costs(count > 2 ? (uint32_t)atoi(words[2]) : 10u); return 0; }
    sixteen();
    hands_on(6000, 300);
    if (count > 1 && !strcmp(words[1], "loads")) loads_in(); else looks(count > 2 ? (uint32_t)atoi(words[2]) : 1500u);
    printf("%s\n", bad || broken ? "BROKEN" : "nothing broken");
    return bad || broken ? 1 : 0;
}
#endif

/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#ifndef GREEN_ONLY
#define GREEN_ONLY 0
#endif
#include <unistd.h>
#include <sys/wait.h>
#define main setups_main
#include "setups.c"
#undef main
enum { MANY_MOVES = 96, OWN_KINDS = 6, BLOCKS_KEPT = 6000, PHASES = 16, PHASE_BLOCKS = 17, BEGINS_AT = 300, STRIKES_TAKE = 4, NEAR_ENOUGH = 2 * LINE_FINE };
typedef struct { const char *name; void (*does)(uint32_t block, uint32_t phase); uint32_t paced, phases, open; } scene_t;
static int16_t read_always[BLOCKS_KEPT][MANY_MOVES], read_when_due[BLOCKS_KEPT][MANY_MOVES], exactly[BLOCKS_KEPT][MANY_MOVES];
static uint8_t went[BLOCKS_KEPT][MANY_MOVES];
static uint32_t move_key[MANY_MOVES], moves_there, slept, changed, worst_told;

static void a_shaped_move(uint32_t m, uint32_t pad, uint32_t key)
{
    uint32_t turn_at = 200u + m * 137u % 3000u;
    if (m % 3u == 0) { form_line(pad, 0, 0, key, 100, 2000, 5); form_round(SPAN, 0, turn_at + 402u, 0); form_node(0, 2000); form_node(turn_at, 0); form_node(1, 9000); form_node(400, 0); form_node(1, -9000); }
    if (m % 3u == 1u) { form_line(pad, 0, 0, key, 100, 1000, 3); form_round(SPAN, 0, 3700, 0); form_node(0, 1000); form_node(1900, 14000); form_node(1800, -14000); }
    if (m % 3u == 2u) { form_line(pad, 0, 0, key, 100, 9200, 4); form_round(SPAN, 0, turn_at + 201u, 0); form_node(0, 3000); form_node(turn_at, 200); form_node(1, 9000); form_node(200, -3000); }
}
static uint32_t extra;
static void a_set_of_moves(uint32_t many, uint32_t paced)
{
    const uint32_t owns[OWN_KINDS] = {OWN_LEVEL, OWN_FILTER, OWN_DECAY, OWN_PITCH, OWN_DRIVE, paced ? OWN_SPEED : OWN_SHAPES};
    moves_there = many;
    head_of_a_set(LOOP_COUNT);
    for (uint32_t m = 0; m < many; m++) {
        uint32_t pad = m % LOOP_COUNT, own = owns[many == MANY_MOVES ? m / LOOP_COUNT : m % OWN_KINDS];
        move_key[m] = own_key(pad, own);
        a_shaped_move(m, pad, move_key[m]);
    }
    brings();
    tempo_set(&in, 120000);
    if (in.loops.stopped) play_pressed(&in);
    for (uint32_t n = 0; n < extra; n++) turn();
    wait(700);
    in_first = in; rig_first = rig; frames_first = frames;
}
static void goes_on(uint32_t block, uint32_t phase) { (void)block; (void)phase; }
static void tempo_jumps(uint32_t block, uint32_t phase)
{
    if (!block) tempo_set(&in, BPM_LOWEST);
    if (block == BEGINS_AT + phase || block == BEGINS_AT + 2400u + phase) tempo_set(&in, BPM_HIGHEST);
    if (block == BEGINS_AT + 1200u + phase) tempo_set(&in, BPM_LOWEST);
}
static void speed_is_held(uint32_t block, uint32_t phase)
{
    if (block == BEGINS_AT + phase) speed_all(&in, 1);
    if (block == BEGINS_AT + 2400u + phase) speed_all(&in, -1);
    if (block == BEGINS_AT + 1200u + phase || block == BEGINS_AT + 3600u + phase) speed_all(&in, 0);
}
static void stops_and_plays(uint32_t block, uint32_t phase) { if (block == BEGINS_AT || block == BEGINS_AT + 10u + phase) play_pressed(&in); }
static void to_the_top(uint32_t block, uint32_t phase)
{
    if (block != BEGINS_AT + phase && block != BEGINS_AT + 2000u + phase) return;
    in.top_at = next_grid(&in, TICKS_A_BEAT);
    in.tops = 1;
}
static void to_the_top_after_a_clock(uint32_t block, uint32_t phase)
{
    if (!block) beat_heard(&in.beat, 120000, (beat_now(&in.beat) - in.beat.bar) % BAR_TICKS * 16u / 15u, 1);
    to_the_top(block, phase);
}
static void begins_two_bars_later(uint32_t block, uint32_t phase)
{
    if (!block) tempo_set(&in, BPM_HIGHEST);
    if (block != BEGINS_AT + phase) return;
    uint32_t begins = next_grid(&in, BAR_TICKS) + 2u * BAR_TICKS;
    for (uint32_t pad = 0; pad < LOOP_COUNT; pad++) { in.loops.loop[pad].origin = in.loops.loop[pad].before = begins; in.loops.cursor[pad].ready = 0; }
    in.loops.step++;
}
static void an_edit_moves_them_half_a_bar(uint32_t block, uint32_t phase)
{
    if (block != BEGINS_AT + phase) return;
    for (uint32_t pad = 0; pad < LOOP_COUNT; pad++) { in.loops.loop[pad].origin -= BAR_TICKS / 2u; in.loops.loop[pad].before -= BAR_TICKS / 2u; in.loops.cursor[pad].ready = 0; }
    in.loops.step++;
}
static const scene_t SCENE[] = {
    {"nothing else happens", goes_on, 0, 1, 0},
    {"SPEED moves too", goes_on, 1, 1, 0},
    {"STOP, and PLAY 10 to 265 blocks later", stops_and_plays, 0, PHASES, 0},
    {"all loops to the top", to_the_top, 0, PHASES, 0},
    {"the tempo jumps between 40 and 240", tempo_jumps, 0, PHASES, 0},
    {"double and half speed held", speed_is_held, 0, PHASES, 0},
    {"all loops to the top under a clock from outside", to_the_top_after_a_clock, 0, PHASES, 0},
    {"loops that begin two bars later", begins_two_bars_later, 0, PHASES, 0},
    {"an edit moves the loops half a bar on", an_edit_moves_them_half_a_bar, 0, PHASES, 0},
};

static void reads_exactly(uint32_t block)
{
    for (uint32_t m = 0; m < moves_there; m++) {
        const line_t *e = lines_find(&in.lines, move_key[m]);
        const loop_t *p = &in.loops.loop[m % LOOP_COUNT];
        uint32_t now = instrument_tick(&in);
        went[block][m] = e && e->state == LINE_ON && !in.loops.stopped && loop_full(p) && (int32_t)(p->origin - now) <= 0;
        exactly[block][m] = went[block][m] ? (int16_t)line_value(&in.lines, e, line_place(&in, e, now)) : read_always[block][m];
    }
}
static void plays_scene(const scene_t *s, uint32_t phase, int always, int16_t to[BLOCKS_KEPT][MANY_MOVES])
{
    in = in_first; rig = rig_first; frames = frames_first;
    for (uint32_t block = 0; block < BLOCKS_KEPT; block++) {
        s->does(block, phase);
        if (always) for (line_t *e = in.lines.line; e < in.lines.line + LINE_COUNT; e++) if (e->state == LINE_ON) { e->due = (uint16_t)in.moves_turn; e->rests = 0; }
        turn();
        for (uint32_t m = 0; m < moves_there; m++) to[block][m] = (int16_t)value_at(&in, move_key[m]);
        if (always) reads_exactly(block);
        if (!always) for (const line_t *e = in.lines.line; e < in.lines.line + LINE_COUNT; e++) slept += e->state == LINE_ON && (uint16_t)(e->due - in.moves_turn - 1u) < MOVES_REST;
    }
}
static void widens(uint32_t block, uint32_t m, int32_t *low, int32_t *high)
{
    int32_t some[] = {read_always[block][m], exactly[block][m]};
    for (uint32_t n = 0; n < 2u; n++) { if (some[n] < *low) *low = some[n]; if (some[n] > *high) *high = some[n]; }
}
static int one_round_apart(uint32_t block, uint32_t m, uint32_t round)
{
    int32_t value = read_when_due[block][m], low = VALUE_TOP, high = 0;
    for (uint32_t n = block, gone = 0; gone <= round; n--) { widens(n, m, &low, &high); gone += went[n][m]; if (!n) break; }
    for (uint32_t n = block; n <= block + round; n++) widens(n, m, &low, &high);
    return value >= low - NEAR_ENOUGH && value <= high + NEAR_ENOUGH;
}
static uint32_t longest_apart(uint32_t round, uint32_t *move, uint32_t *at)
{
    uint32_t longest = 0;
    for (uint32_t m = 0; m < moves_there; m++) for (uint32_t block = round, apart = 0; block + round < BLOCKS_KEPT; block++) {
        changed += read_always[block][m] != read_always[block - 1u][m];
        apart = one_round_apart(block, m, round) ? 0u : apart + 1u;
        if (apart > longest) { longest = apart; *move = m; *at = block; }
    }
    return longest;
}
static void a_scene(const scene_t *s)
{
    uint32_t worst = 0, all_there = 1;
    slept = changed = 0;
    for (uint32_t some = 0; some < 2u; some++) {
        uint32_t many = some ? (uint32_t)LOOP_COUNT : (uint32_t)MANY_MOVES, turns = (many + 3u) / 4u, at_worst = (HANDS_ROOM - 2u * WALK_COSTS) / MOVE_COSTS, a_block = turns < at_worst ? turns : at_worst, round = (many + a_block - 1u) / a_block + STRIKES_TAKE + LINE_COUNT / (LINE_COUNT / 2u);
        a_set_of_moves(many, s->paced);
        all_there &= in_state(LINE_ON) == many && !in.loops.stopped;
        if (!all_there) printf("%u moves were brought and %u run, stopped %u\n", many, in_state(LINE_ON), in.loops.stopped);
        for (uint32_t phase = 0; phase < s->phases; phase++) {
            uint32_t move = 0, at = 0;
            plays_scene(s, phase * PHASE_BLOCKS, 1, read_always);
            plays_scene(s, phase * PHASE_BLOCKS, 0, read_when_due);
            uint32_t longest = longest_apart(round, &move, &at), late = longest ? longest + round : 0u;
            if (late > worst) { worst = late; if (!worst_told++) for (uint32_t n = at > 40u ? at - 40u : 0u; n < at + 40u && n < BLOCKS_KEPT; n++) printf("%s%u:%d/%d", (n - (at > 40u ? at - 40u : 0u)) % 10u ? " " : "\n  block:due/always ", n, read_when_due[n][move], read_always[n][move]); if (worst_told == 1u) printf("\n"); printf("%s, %u moves, phase %u: move %u of pad %u is up to %u blocks late (%u us), till block %u: %d and not %d\n", s->name, many, phase * PHASE_BLOCKS, (move_key[move] - KEY_LOOPS) % OWN_ROOM, (move_key[move] - KEY_LOOPS) / OWN_ROOM + 1u, late, late * SND_BLOCK * 68u / 3u, at, read_when_due[at][move], read_always[at][move]); }
        }
    }
    char what[200];
    printf("%s: %u changes of a value, %u times a move slept through a block\n", s->name, changed, slept);
    snprintf(what, sizeof what, "%s: moves that sleep until they are due are where moves read in every turn are, one round apart at most", s->name);
    told(what, all_there && slept && changed && !worst);
}
int main(void)
{
    if (!freopen("/dev/null", "w", stdout)) return 2;
    uint32_t part = 0;
    if (fork()) { if (fork()) part = 0; else part = 1; } else { part = 2; if (!fork()) part = 3; }
    for (extra = 16u + part; extra < 64u; extra += 4u) { uint32_t was = wrong; worst_told = 9; a_scene(&SCENE[7]); fprintf(stderr, "LAB extra %u: %s\n", extra, wrong != was ? "RED" : "green"); }
    while (wait3(0, 0, 0) > 0) ;
    return 1;
    return wrong != 0;
}

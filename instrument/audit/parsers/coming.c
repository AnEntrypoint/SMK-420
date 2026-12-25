/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#define main setups_main
#include "setups.c"
#undef main
enum { BENDS = 400 };
static uint32_t FIRST, SECOND;
static void a_long_line(uint32_t pad, uint32_t key) { form_line(pad, 0, 0, key, 100, 200, BENDS); form_round(SPAN, 0, 100, 0); for (uint32_t n = 0; n < BENDS; n++) form_node(n ? 7u : 0u, n & 1u ? -400 : 400); }
static void a_set_of_two(void)
{
    head_of_a_set(LOOP_COUNT);
    a_long_line(0, FIRST);
    a_long_line(1, SECOND);
    say_byte(0); say_byte(PART_END);
    seal(1, HOLDS_SET);
}
static void begins_to_load(void) { power_on(); places_find(&in.places, &STUB_FLASH); bring_asks(&in, 1); }
int main(void)
{
    uint32_t odd = 0, touched = 0, blocks = 0;
    FIRST = own_key(0, OWN_LEVEL); SECOND = own_key(1, OWN_LEVEL);
    a_set_of_two();
    begins_to_load();
    for (; blocks < 4000u && in.bring.state != BRING_NONE; blocks++) turn();
    const line_t *e = lines_find(&in.lines, FIRST);
    uint32_t second = 0;
    int whole = e && e->nodes == BENDS && lines_find(&in.lines, SECOND);
    if (whole) second = shape_of(lines_find(&in.lines, SECOND));
    told("two moves of 400 bends come back", whole);
    for (uint32_t how = 0; whole && how < 3u; how++) for (uint32_t after = 0; after < blocks; after++) {
        begins_to_load();
        for (uint32_t n = 0; n < after; n++) turn();
        if (in.bring.state != BRING_LINES || in.bring.line >= LINE_COUNT || in.lines.line[in.bring.line].state != LINE_COMING || in.lines.line[in.bring.line].key != FIRST) continue;
        touched++;
        if (how == 0) hand_moves(&in, FIRST, 9000, 1, 0);
        if (how == 1) hand_turns(&in, FIRST, 9000);
        if (how == 2) line_drop(&in.lines, &in.lines.line[in.bring.line]);
        const line_t *mine = lines_find(&in.lines, FIRST);
        uint32_t most = mine ? mine->nodes + 4u : 0u;
        for (uint32_t n = 0; n < 4000u && in.bring.state != BRING_NONE; n++) turn();
        wait(30);
        const char *w = lines_are_sound(&in.lines, 1);
        mine = lines_find(&in.lines, FIRST);
        e = lines_find(&in.lines, SECOND);
        int strange = mine && (how == 2 || (how == 0 && mine->nodes > most)), gone = !e || shape_of(e) != second;
        if ((w || strange || gone) && odd++ < 5u) printf("way %u, %u blocks into the load: %s, %u bends in the hand's move, the next move %s\n", how, after, w ? w : "sound", mine ? mine->nodes : 0u, gone ? "is not whole" : "whole");
    }
    printf("%u blocks, %u touches while the move came in\n", blocks, touched);
    told("a move taken by a hand while it comes in gets no bend of the stored one, and the next comes whole", whole && touched && !odd);
    return wrong != 0;
}

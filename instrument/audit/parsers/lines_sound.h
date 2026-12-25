/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#pragma once
static uint8_t node_seen[LINE_NODES];
static const char *line_is_sound(const lines_t *l, const line_t *e, uint32_t *used)
{
    uint32_t n = e->head, base = e->base == NO_NODE, reads = e->reads == NO_NODE, last = NO_NODE;
    if (e->state > LINE_COMING) return "a state of a move";
    if (e->key >= KEY_LIVE || !key_known(e->key) || (e->nodes && !key_repeats(e->key)) || e->pad >= LOOP_COUNT) return "a move belongs to a control that repeats and to a pad";
    if (e->kept & ~(KEPT_ASIDE | (e->state == LINE_COMING ? KEPT_ASLEEP : 0u) | ((1u << MOMENTS) - 1u))) return "a move is kept only by setups there are";
    if (e->nodes && (!e->span || e->span > LONGEST || e->from >= e->span || e->at >= e->span)) return "the place of a move lies inside it";
    for (uint32_t left = e->nodes; left; left--) {
        if (n >= LINE_NODES) return "a move has as many bends as it says";
        if (node_seen[n]) return "a bend in one move only";
        node_seen[n] = 1;
        if (l->node[n].at >= e->span) return "a bend lies inside its move";
        if (l->node[n].value < 0 || l->node[n].value > VALUE_TOP) return "a value of a bend that can be";
        base |= e->base == n;
        reads |= e->reads == n;
        last = n;
        n = l->node[n].next;
    }
    *used += e->nodes;
    if (n != NO_NODE || e->tail != last) return "a move ends at its last bend";
    if (!base || !reads) return "what a move points at is its own";
    return 0;
}
static const char *lines_are_sound(const lines_t *l, int free_too)
{
    static uint8_t on[KEY_LIVE];
    uint32_t used = 0, spare = 0;
    memset(on, 0, sizeof on);
    memset(node_seen, 0, sizeof node_seen);
    for (const line_t *e = l->line; e < l->line + LINE_COUNT; e++) {
        const char *wrong = e->state == LINE_FREE ? 0 : line_is_sound(l, e, &used);
        if (wrong) return wrong;
        if (e->state != LINE_ON) continue;
        if (on[e->key]) return "one move for each control";
        on[e->key] = 1;
    }
    if (used != l->used) return "as many bends used as moves hold";
    if (!free_too) return 0;
    for (uint32_t n = l->free; n != NO_NODE; n = l->node[n].next) if (n >= LINE_NODES || node_seen[n] || ++spare > LINE_NODES) return "a free bend belongs to no move"; else node_seen[n] = 1;
    return spare + used == LINE_NODES ? 0 : "no bend is lost";
}
static int line_can_be_read(const lines_t *l, const line_t *e)
{
    uint32_t whole = 0;
    if (!e->nodes) return 1;
    if (e->span < SHORTEST) return 0;
    for (uint32_t n = e->head, next; (next = l->node[n].next) != NO_NODE; n = next) { uint32_t by = line_since(e, l->node[next].at, l->node[n].at); whole += by; }
    return whole <= e->span + line_since(e, e->from, l->node[e->head].at);
}
static int line_same(const lines_t *la, const line_t *a, const lines_t *lb, const line_t *b)
{
    if (a->nodes != b->nodes || a->live != b->live) return 0;
    if (a->nodes && (a->span != b->span || a->from != b->from || a->full != b->full)) return 0;
    for (uint32_t left = a->nodes, m = a->head, n = b->head; left; left--, m = la->node[m].next, n = lb->node[n].next) if (la->node[m].at != lb->node[n].at || la->node[m].value != lb->node[n].value) return 0;
    return 1;
}
static void line_talks(const lines_t *l, const line_t *e)
{
    fprintf(stderr, "key %u pad %u state %u: %u bends, span %u from %u at %u full %u steps %u:", e->key, e->pad, e->state, e->nodes, e->span, e->from, e->at, e->full, e->steps);
    for (uint32_t left = e->nodes < 40u ? e->nodes : 40u, n = e->head; left && n < LINE_NODES; left--, n = l->node[n].next) fprintf(stderr, " %u=%d", l->node[n].at, l->node[n].value);
    fputc('\n', stderr);
}

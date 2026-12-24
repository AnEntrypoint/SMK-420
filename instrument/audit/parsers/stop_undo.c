/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#include "hands.h"
enum { ERASED, TRANSPOSED, OVERDUBBED, REPLACED_BY_A_LOAD, ACTS };
static const char *const ACT[ACTS] = {"loop erased", "loop made longer", "overdub", "another set loaded"};
static int32_t place(void) { int32_t off = (int32_t)(in.loops.loop[0].origin - in.loops.top) % (int32_t)BAR_TICKS; return off < 0 ? off + (int32_t)BAR_TICKS : off; }
static void goes(uint32_t act, uint32_t rests)
{
    one_loop();
    if (act == REPLACED_BY_A_LOAD) stores();
    int32_t was = place();
    if (act == ERASED) loops_erase(&in.loops, 0, instrument_tick(&in));
    if (act == TRANSPOSED) { loop_set(&in, K1, J_COPY, VALUE_TOP / 4); wait(4000); }
    if (act == OVERDUBBED) { (void)loops_overdub(&in.loops, 0); instrument_key(&in, 25, 100); wait(100); instrument_key(&in, 25, 0); loops_overdub_end(&in.loops, instrument_tick(&in)); }
    if (act == REPLACED_BY_A_LOAD) loads();
    wait(300);
    if (rests) { press(PLAY); wait(20); let(PLAY); wait(rests); press(PLAY); wait(20); let(PLAY); wait(300); }
    undo(&in);
    wait(100);
    int32_t off = place() - was;
    if (off < 0) off = -off;
    if (off > (int32_t)BAR_TICKS / 2) off = (int32_t)BAR_TICKS - off;
    char what[160];
    snprintf(what, sizeof what, "%s, %s %u ms, one step back: %d ticks beside its place in the bar", ACT[act], rests ? "stop and play after" : "played on", rests, off);
    told(what, loop_full(&in.loops.loop[0]) && off <= 2);
}
int main(void)
{
    for (uint32_t act = 0; act < ACTS; act++) { goes(act, 0); goes(act, 333); goes(act, 1000); }
    return wrong != 0;
}

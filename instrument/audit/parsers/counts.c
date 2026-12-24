/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#include "hands.h"
static uint32_t struck, longest;
static void counts_strikes(void *self, uint32_t ports, uint32_t tick, uint8_t byte) { (void)self; (void)ports; (void)tick; struck += byte == 0x90u; }
static void starts_at(uint32_t at) { memset(stub_chip, 0xFF, sizeof stub_chip); power_on(); in.recents = at; in.agains = at; }
static void eight_strikes(uint32_t part, uint32_t from) { for (uint32_t n = from; n < 8u; n++) { played(&in, instrument_tick(&in), part, 40u + n, 100); wait(60); played(&in, instrument_tick(&in), part, 40u + n, 0); wait(60); } }
static uint32_t repeated(uint32_t at)
{
    starts_at(at);
    press(FX); wait(20);
    for (uint32_t n = 0; n < 4u; n++) {
        played(&in, instrument_tick(&in), KO_PART, 40u + n, 100); wait(40); played(&in, instrument_tick(&in), KO_PART, 40u + n, 0); wait(60);
        if (!n) { instrument_key(&in, LOW_CS, 100); wait(10); }
    }
    if (!in.again_on) return 9999;
    in.out.send = counts_strikes;
    struck = 0;
    wait(4000);
    instrument_key(&in, LOW_CS, 0);
    return struck;
}
static uint32_t kept(uint32_t at)
{
    starts_at(at);
    for (uint32_t n = 0; n < 8u; n++) { instrument_key(&in, 3u + n, 100); wait(60); instrument_key(&in, 3u + n, 0); wait(60); }
    just_played(&in, 3);
    uint32_t c = in.loops.loop[3].chain, mine = 0;
    for (uint32_t n = c == NO_CHAIN ? (uint32_t)NO_NOTE : in.loops.chain[c].head; n != NO_NOTE; n = in.loops.note[n].next) mine += in.loops.note[n].velocity != 0;
    return mine;
}
static uint32_t phrase(uint32_t at)
{
    starts_at(at);
    phrase_opens(&in);
    uint32_t taken = in.takes_phrase;
    eight_strikes(taken - 1u, 0);
    in.takes_phrase = (uint8_t)taken;
    phrase_closes(&in);
    longest = 0;
    for (uint32_t n = 0; n < in.phrase.count; n++) if (in.phrase.note[n].length > longest) longest = in.phrase.note[n].length;
    return in.phrase.count;
}
int main(void)
{
    static const uint32_t AT[] = {65500, 65528, 65532, 65533, 65534, 65535, 131070};
    uint32_t again = repeated(100), keeps = kept(100), notes = phrase(100), lasts = longest;
    printf("counter at 100: %u strikes repeated, %u notes kept, a phrase of %u notes, the longest %u ticks\n", again, keeps, notes, lasts);
    told("the four strikes are repeated, kept and taken", again > 8u && again < 9999u && keeps == 8u && notes == 8u && lasts < 200u);
    for (uint32_t n = 0; n < sizeof AT / sizeof *AT; n++) {
        uint32_t a = repeated(AT[n]), k = kept(AT[n]), p = phrase(AT[n]);
        char what[128];
        snprintf(what, sizeof what, "counter at %u: %u repeated, %u kept, %u in a phrase, the longest %u ticks", AT[n], a, k, p, longest);
        told(what, a == again && k == keeps && p == notes && longest == lasts);
    }
    return wrong != 0;
}

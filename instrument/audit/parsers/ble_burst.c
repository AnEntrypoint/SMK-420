/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#define LLVMFuzzerTestOneInput fuzzed_inputs
#include "fuzz_inputs.c"

static void radio(uint32_t link, uint32_t status, uint32_t a, uint32_t b)
{
    struct mb_link *l = &mb.ln[link];
    MUST("the link ring takes it", l->rw - l->rr < MBQ);
    l->rx[l->rw % MBQ] = status >> 4 | status << 8 | a << 16 | b << 24;
    l->time[l->rw % MBQ] = 0;
    l->rw++;
}

int main(void)
{
    start_all();
    for (uint32_t turn = 0; turn < 3u; turn++) {
        for (uint32_t n = 0; n < 4u; n++) radio(0, 0x91, 40u + n, 100);
        for (uint32_t n = 4u; n < MBQ; n++) radio(0, 0xB0, 74, n & 127u);
        for (uint32_t n = 0; n < MBQ / 2u - 12u; n++) { radio(1, 0x90, 30u + n, 100); radio(1, 0x80, 30u + n, 0); }
        for (uint32_t n = 0; n < 8u; n++) radio(1, 0x92, 60u + n, 100);
        for (uint32_t n = 0; n < 16u; n++) MUST("the cable ring takes it", midi_enqueue(9u | 0x93u << 8 | (50u + n % 4u) << 16 | 100u << 24, FROM_USB));
        mel_ble_drain();
        instrument_events();
        int waiting = mb.ln[0].rr != mb.ln[0].rw || mb.ln[1].rr != mb.ln[1].rw || mi_r != mi_w;
        printf("turn %u: %u %u left on the links, %u left in the ring, keys down %u %u %u %u\n", turn, mb.ln[0].rw - mb.ln[0].rr, mb.ln[1].rw - mb.ln[1].rr, mi_w - mi_r, rig.part[0].held, rig.part[1].held, rig.part[2].held, rig.part[3].held);
        if (waiting) { printf("OPEN   a burst waits a block: what came in one turn is not all played in it\n"); return 1; }
        if (rig.part[0].held || rig.part[1].held != 4u || rig.part[2].held != 8u || rig.part[3].held != 4u) { printf("OPEN   a burst loses notes or ends ones that are held\n"); return 1; }
        for (uint32_t n = 0; n < 4u; n++) radio(0, 0x81, 40u + n, 0);
        for (uint32_t n = 0; n < 8u; n++) radio(1, 0x82, 60u + n, 0);
        for (uint32_t n = 0; n < 4u; n++) MUST("the cable ring takes it", midi_enqueue(8u | 0x83u << 8 | (50u + n) << 16, FROM_USB));
        mel_ble_drain();
        instrument_events();
        if (heard_any(&heard) || rig.part[1].held || rig.part[2].held || rig.part[3].held) { printf("OPEN   the notes ends do not end them\n"); return 1; }
    }
    midi_enqueue(9u | 0x93u << 8 | 70u << 16 | 100u << 24, FROM_USB);
    for (uint32_t n = 0; n < MBQ; n++) { radio(0, 0x91, 40u + n % 4u, 100); radio(1, 0x92, 60u + n % 4u, 100); }
    mel_ble_drain();
    instrument_events();
    if (mb.ln[0].rr != mb.ln[0].rw || mb.ln[1].rr != mb.ln[1].rw || mi_r != mi_w) { printf("OPEN   more than the ring holds waits a block\n"); return 1; }
    printf("past the ring: keys down %u %u %u %u\n", rig.part[0].held, rig.part[1].held, rig.part[2].held, rig.part[3].held);
    if (rig.part[1].held || rig.part[2].held || rig.part[3].held != 1u) { printf("OPEN   past the ring the radio's notes are to end and the cable's to stay\n"); return 1; }
    printf("closed a burst from both radio links and the cable is played in the block it came in\n");
    return 0;
}

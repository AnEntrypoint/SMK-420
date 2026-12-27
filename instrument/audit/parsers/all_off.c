/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#include "chip_stub.h"

static void sends(uint32_t status, uint32_t a, uint32_t b)
{
    stub_send(status, a, b);
    (void)stub_play(8);
}

int main(void)
{
    static const uint8_t OFFS[5] = {120, 123, 124, 126, 127};
    uint32_t open = 0;
    instrument_start();
    (void)stub_play(8);
    for (uint32_t n = 0; n < sizeof OFFS; n++) {
        sends(0x90, 60, 100);
        sends(0x90, 64, 100);
        sends(0x91, 62, 100);
        midi_in_source[mi_w % MIQ] = FROM_RADIO;
        midi_in_q[mi_w % MIQ] = 9u | 0x90u << 8 | 67u << 16 | 100u << 24;
        mi_w++;
        (void)stub_play(8);
        uint32_t before = rig.part[0].held;
        sends(0xB0, OFFS[n], 0);
        int good = before == 3u && rig.part[0].held == 1u && rig.part[0].keys[0] == 67u && rig.part[1].held == 1u;
        printf("%s CC %u lets go what this host holds on this part, and nothing else\n", good ? "closed" : "OPEN  ", OFFS[n]);
        open += !good;
        sends(0x81, 62, 0);
        midi_in_source[mi_w % MIQ] = FROM_RADIO;
        midi_in_q[mi_w % MIQ] = 8u | 0x80u << 8 | 67u << 16;
        mi_w++;
        (void)stub_play(8);
        if (rig.part[0].held || rig.part[1].held || heard_any(&heard)) { printf("OPEN   the notes ends do not end them\n"); return 2; }
    }
    return open != 0;
}

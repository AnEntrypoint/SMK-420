/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#include "chip_stub.h"

int main(void)
{
    instrument_start();
    stub_play(400);
    for (uint32_t part = 0; part < 4; part++) stub_send(0x90 | part, 48 + 7 * part, 100);
    float played = stub_play(1400);
    midi_in_overflow = 1;
    stub_play(60 * 1378);
    float after = stub_play(1378);
    printf("overflow: %.5f while held, %.5f a minute after\n", played, after);
    return !(played > 0.01f && after < 0.0005f);
}

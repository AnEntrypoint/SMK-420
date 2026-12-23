/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#include "chip_stub.h"

int main(void)
{
    uint32_t seed = 1;
    instrument_start();
    stub_two_cores();
    for (uint32_t round = 0; round < 6000; round++) {
        seed = seed * 1664525u + 1013904223u;
        uint32_t part = (seed >> 8) % 5u, note = part == 4u ? 36u + (seed >> 12) % 12u : 24u + (seed >> 12) % 72u;
        static const uint8_t CONTROL[5] = {91, 93, 74, 71, 75};
        if (seed >> 30 == 3u) stub_send(0xB0u | part, CONTROL[(seed >> 20) % 5u], (seed >> 4) & 127u);
        else stub_send((seed >> 29 & 1u ? 0x90u : 0x80u) | part, note, 1u + (seed >> 5) % 127u);
        stub_play(1);
    }
    printf("two cores: %u jobs, %u refused\n", audio_worker.jobs, audio_worker.rejected);
    return audio_worker.jobs != 6000u || audio_worker.rejected || !audio_worker_online;
}

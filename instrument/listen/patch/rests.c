/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#include "../../controls/instrument.h"
#include <stdio.h>

int main(void)
{
    static const uint8_t KNOB[] = {J_REVERB, J_DELAY, J_FILTER, J_RESONANCE, J_DRIVE, J_SHAPE, J_LENGTH, J_WIDTH, J_MOTION, J_ENVELOPE, J_BITE, J_SUB_NOISE};
    for (uint32_t i = 0; i < SND_SOUNDS; i++) {
        printf("%u", (unsigned)SND_SOUND[i].number);
        for (uint32_t k = 0; k < sizeof KNOB; k++) printf(" %d", (int)sound_base(&SND_SOUND[i].patch, KNOB[k]));
        putchar('\n');
    }
    return 0;
}

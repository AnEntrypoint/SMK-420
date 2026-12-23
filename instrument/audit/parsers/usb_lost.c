/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#define main upstream_main
#include "gen_usb.c"
#undef main
static uint32_t ota_now_ms(void) { return 0; }
static void ota_idle(void) {}

enum { POLLS_A_FRAME_LOOK = 20, LOOKS = 12 };
static uint32_t at_frame;
static void polls(int host_there)
{
    for (uint32_t i = 0; i < POLLS_A_FRAME_LOOK * LOOKS; i++) { if (host_there) frame(++at_frame & 0x7FFu); usb_poll(); }
}

static void cable_out(void) { polls(0); }
static void bus_idle(void) { common[S_INTRUSB] = 1; usb_poll(); }
static void bus_reset(void) { common[S_INTRUSB] = 4; usb_poll(); }
static void host_lets_go(void) { setup(0, 9, 0, 0, 0); }

int main(void)
{
    static const struct { const char *what; void (*happens)(void); } WAYS[] = {
        {"the cable is pulled, the frames stand still", cable_out}, {"the bus goes idle", bus_idle}, {"the host resets the bus", bus_reset}, {"the host takes the configuration back", host_lets_go},
    };
    uint32_t open = 0;
    for (uint32_t w = 0; w < sizeof WAYS / sizeof *WAYS; w++) {
        memset(&usb, 0, sizeof usb);
        memset(common, 0, sizeof common);
        usb.up = 1;
        setup(0, 9, 1, 0, 0);
        midi_usb_lost = midi_in_overflow = 0;
        mi_r = mi_w;
        polls(1);
        uint8_t strike[4] = {9, 0x93, 60, 100};
        (void)ep1_take(strike, sizeof strike);
        polls(1);
        if (usb.config != 1u || usb.suspended || mi_w - mi_r != 1u || midi_usb_lost) { printf("OPEN   A23: the test itself, a healthy link is not one (%s)\n", WAYS[w].what); return 2; }
        WAYS[w].happens();
        printf("%s A23: a note held over USB is let go when %s\n", midi_usb_lost ? "closed" : "OPEN  ", WAYS[w].what);
        open += !midi_usb_lost;
    }
    return open != 0;
}

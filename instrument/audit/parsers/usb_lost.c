/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#define main upstream_main
#include "gen_usb.c"
#undef main
#include "../../controls/heard.h"
enum { FROM_USB = 1, FROM_RADIO = 3 };
static volatile uint8_t midi_ble_lost;
static heard_t heard;
static uint32_t ended;
static void heard_ends(void *self, uint32_t part, uint32_t note) { (void)self; ended += part == 3u && note == 60u; }
#include "gen_links.h"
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
        midi_in_overflow = 0;
        mi_r = mi_w;
        polls(1);
        links_lost();
        memset(&heard, 0, sizeof heard);
        ended = 0;
        uint8_t strike[4] = {9, 0x93, 60, 100};
        (void)ep1_take(strike, sizeof strike);
        uint32_t from = midi_in_source[(mi_w - 1u) % MIQ];
        heard_note(&heard, from, 3, 60, 100);
        polls(1);
        links_lost();
        if (usb.config != 1u || usb.suspended || mi_w - mi_r != 1u || from != FROM_USB || ended) { printf("OPEN   A23: the test itself, a healthy link is not one (%s)\n", WAYS[w].what); return 2; }
        WAYS[w].happens();
        links_lost();
        printf("%s A23: a note held over USB is let go when %s\n", ended ? "closed" : "OPEN  ", WAYS[w].what);
        open += !ended;
    }
    memset(&usb, 0, sizeof usb);
    memset(common, 0, sizeof common);
    usb.up = 1;
    setup(0, 9, 1, 0, 0);
    midi_in_overflow = 0;
    mi_r = mi_w;
    polls(1);
    links_lost();
    cable_out();
    links_lost();
    memset(&heard, 0, sizeof heard);
    ended = 0;
    uint8_t late[4] = {9, 0x93, 60, 100};
    (void)ep1_take(late, sizeof late);
    heard_note(&heard, FROM_USB, 3, 60, 100);
    links_lost();
    printf("%s A23: a note taken after the frames stood still is let go too\n", ended ? "closed" : "OPEN  ");
    open += !ended;
    return open != 0;
}

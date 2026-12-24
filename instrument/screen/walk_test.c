/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "live.h"
#include "stage.h"

static const char *const BUTTON[18] = {"KNOB BANK", "FADER BANK", "<", ">", "OCTAVE -", "OCTAVE +", "ARP", "NOTE REPEAT", "SCALE", "CHORD", "GLOBE", "BT", "PATCH", "PARA", "FX", "SEQ", "PLAY", "REC"};
static screen_view_t view;
static screen_extra_t extra;
static uint16_t glass[2][240 * 240], piece[SCR_PIXELS];

static void draws(uint32_t to)
{
    static screen_t s;
    screen_rect_t r;
    screen_start(&s);
    memset(glass[to], 0, sizeof glass[to]);
    for (uint32_t n = 0; n < 400u && (screen_next(&s, &view, &r, piece) ? 1 : (r.w = 0, screen_busy(&s))); n++)
        for (uint32_t y = 0; r.w && y < r.h; y++) memcpy(glass[to] + (r.y + y) * 240u + r.x, piece + y * r.w, r.w * sizeof *piece);
}

static uint32_t differs(void)
{
    uint32_t other = 0;
    draws(1);
    for (uint32_t i = 0; i < 240u * 240u; i++) other += glass[0][i] != glass[1][i];
    return other;
}

static void rests(uint32_t side, uint32_t page)
{
    memset(&view, 0, sizeof view);
    memset(&extra, 0, sizeof extra);
    view.extra = &extra;
    extra.own_works = 255;
    extra.loop = view.take = view.touched = view.erases = view.picked = SCR_NOBODY;
    view.next_free = 2;
    view.sound = view.family = view.flags = view.state = "";
    view.tempo = 1240;
    view.runs = 1;
    view.link = SCR_LINK_THERE;
    view.side = (uint8_t)side;
    view.page = (uint8_t)page;
    view.held = page != PAGE_FIXED;
    for (uint32_t m = 0; m < SCR_MODES; m++) view.modes[m] = SCR_MODE_RESTS[m];
    for (uint32_t i = 0; i < 2u; i++) view.loop[i] = (scr_loop_t){.state = SCR_PLAYS, .coming = SCR_PLAYS, .length = 512, .sign = 'B'};
    for (uint32_t c = 0; c < CONTROL_COUNT; c++) view.value[c] = VALUE_MIDDLE - 1500;
}

static int answers(uint32_t side, uint32_t page)
{
    rests(side, PAGE_FIXED);
    draws(0);
    rests(side, page);
    if (page == PAGE_LOOPS) extra.automation = AUTOMATION_HELD;
    return differs() > 5000u;
}

static int shows_control(uint32_t c)
{
    draws(0);
    int32_t was = view.value[c];
    view.value[c] = VALUE_MIDDLE + 5000;
    uint32_t other = differs();
    view.value[c] = was;
    return other > 15u;
}

static int shows_key(uint32_t key)
{
    view.lower = 1;
    draws(0);
    view.choices = (uint16_t)(1u << key);
    uint32_t other = differs();
    view.choices = 0;
    view.lower = 0;
    return other > 50u;
}

static int shows_pads(void)
{
    draws(0);
    view.loop[1].state = view.loop[1].coming = SCR_MUTED;
    uint32_t other = differs();
    view.loop[1].state = view.loop[1].coming = SCR_PLAYS;
    return other > 50u;
}

static int grows(uint32_t c)
{
    draws(0);
    view.touched = (uint8_t)c;
    uint32_t other = differs();
    view.touched = SCR_NOBODY;
    return other > 10000u;
}

static uint32_t controls_in(const char *way)
{
    uint32_t in = 0, last = 0;
    for (const char *w = way; *w; w++) {
        if ((w != way && w[-1] != ' ' && w[-1] != '-') || (*w != 'K' && *w != 'F') || w[1] < '1' || w[1] > '8' || (w[2] && !strchr(" -,;", w[2]))) continue;
        uint32_t c = (uint32_t)(w[1] - '1') + (*w == 'F' ? (uint32_t)F1 : 0u);
        if (w != way && w[-1] == '-') while (last < c) in |= 1u << last++;
        in |= 1u << c;
        last = c;
    }
    return in;
}

int main(int count, char **words)
{
    char line[2048];
    uint32_t rows = 0, missed = 0, steps = 0;
    FILE *f = fopen(count > 1 ? words[1] : "instrument/cases/map.tsv", "r");
    if (!f || !fgets(line, sizeof line, f)) { printf("no table\n"); return 1; }
    while (fgets(line, sizeof line, f)) {
        char *cell[11] = {line}, why[2048] = "";
        uint32_t cells = 1;
        for (char *at = line; *at && cells < 11u; at++) if (*at == '\t') { *at = 0; cell[cells++] = at + 1; }
        if (cells < 11u) continue;
        char *way = cell[10];
        way[strcspn(way, "\r\n")] = 0;
        uint32_t side = !strcmp(cell[2], "M"), page = PAGE_FIXED, held = 0;
        rows++;
        for (uint32_t b = 0; b < 18u; b++) {
            const char *at = strstr(way, BUTTON[b]);
            if (!at || (b == KNOB_BANK && strstr(way, "FADER BANK") == at)) continue;
            if (at != way + 5 || strncmp(way, "hold ", 5)) continue;
            page = PAGE_OF[b];
            held = 1;
            steps++;
            if (page != PAGE_FIXED && !answers(side, page)) { strcat(why, " holding shows nothing: "); strcat(why, BUTTON[b]); }
        }
        uint32_t controls = controls_in(way);
        const char *pad = strstr(way, "pad");
        int under_volumes = held && page == PAGE_LOOPS && strstr(way, "hold a pad"), own = !strncmp(way, "hold the pad", 12);
        rests(side, page);
        if (under_volumes || (held && page == PAGE_LOOPS && pad)) { extra.automation = AUTOMATION_HELD; steps++; if (!shows_pads()) strcat(why, " no pads under FADER BANK"); }
        if (under_volumes || own) {
            extra.loop = 1;
            extra.pad_held = (uint8_t)own;
            for (uint32_t c = 0; c < CONTROL_KNOBS; c++) {
                int16_t *v = own ? extra.own : extra.volumes[1];
                draws(0);
                v[c] = 800;
                steps++;
                if (differs() < 15u) strcat(why, " a knob of the loop is not shown");
                v[c] = 0;
            }
        } else for (uint32_t c = 0; c < CONTROL_COUNT; c++) {
            if (!(controls >> c & 1u) || (view.held && !scr_job(&view, c))) continue;
            char name[24];
            snprintf(name, sizeof name, " %c%u", c < F1 ? 'K' : 'F', c < F1 ? c + 1u : c - F1 + 1u);
            steps++;
            if (held && scr_of_hold(&view, c) && !shows_control(c)) { strcat(why, name); strcat(why, " is not shown"); }
            if (!grows(c)) { strcat(why, name); strcat(why, " does not grow"); }
        }
        if (held && strstr(way, "low ") && !strstr(way, "upper and low") && !under_volumes) for (uint32_t k = 0; k < 12u; k++) { steps++; if (!shows_key(k)) { strcat(why, " a low key is not shown"); break; } }
        if (!held && !own && pad) { steps++; if (!shows_pads()) strcat(why, " no pads at rest"); }
        if (held && page == PAGE_SEQ && pad) { steps++; if (!shows_pads()) strcat(why, " no pads"); }
        if (!*why) continue;
        missed++;
        printf("%s | %s |%s\n", cell[0], way, why);
    }
    fclose(f);
    printf("the walk from rest: %u rows of the control table, %u steps, %u not reached\n", rows, steps, missed);
    return missed != 0;
}

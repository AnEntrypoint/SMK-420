/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#include <stdint.h>
#include <stdio.h>
#include <string.h>

enum { LIMIT = 48 };
static uint32_t sent, sent_bytes;
static uint8_t wire[1024];
static void lcd_sync(void) {}
static void fm1_padled_send(const void *p, uint32_t n) { memcpy(wire, p, n < sizeof wire ? n : sizeof wire); sent_bytes = n; sent++; }
static void fm1_lcd_wait(void) {}
static void fm1_padled_done(void) {}
#include "pads_of_lcd.h"

int main(void)
{
    uint32_t most = 0, sum = 0, wrong = 0;
    padled_flush();
    uint32_t dark = 0;
    for (uint32_t i = 0; i < PADLED_LATCH; i++) dark |= wire[i];
    for (uint32_t p = 0; p < PADLED_N; p++) padled_set(p, 255, 255, 255);
    padled_flush();
    for (uint32_t p = 0; p < PADLED_N * 3u; p++) {
        uint32_t v = 0;
        for (uint32_t i = 0; i < 8; i++) { uint8_t b = wire[PADLED_LATCH + p * 8u + i]; wrong |= b != 0xF0u && b != 0xC0u; v = v * 2u + (b == 0xF0u); }
        most = v > most ? v : most;
        sum += v;
    }
    printf("  %s all pads asked for 255: the brightest colour on the wire is %u of 255, all together %u of %u; limit %u\n", most <= LIMIT ? "ok  " : "FAIL", most, sum, PADLED_N * 3u * 255u, LIMIT);
    printf("  %s the reset before a frame is dark, %u frames of %u bytes, only known bit shapes\n", !dark && !wrong && sent == 2 ? "ok  " : "FAIL", sent, sent_bytes);
    return most > LIMIT || dark || wrong || sent != 2;
}

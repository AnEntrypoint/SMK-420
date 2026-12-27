/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#define main upstream_main
#include "gen_usb.c"
#undef main
#include <stdlib.h>
#define MUST(what, ok) do { if (!(ok)) { fprintf(stderr, "USB: %s, line %d\n", what, __LINE__); abort(); } } while (0)

static uint32_t clock_ms;
static uint32_t ota_now_ms(void) { return clock_ms; }
static void ota_idle(void) { clock_ms++; so_r = so_w; }

static int may_pass(uint32_t p)
{
    uint32_t cin = p & 15u, st = p >> 8 & 255u, a = p >> 16 & 255u, b = p >> 24;
    if (cin == 15u) return st == 0xF8u || st == 0xFAu || st == 0xFBu || st == 0xFCu;
    if (cin == 3u) return st == 0xF2u && a < 128u && b < 128u;
    return cin >= 8u && cin <= 14u && st >> 4 == cin && a < 128u && (b < 128u || cin == 12u || cin == 13u);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    if (size < 2) return 0;
    memset(&usb, 0, sizeof usb);
    usb.config = usb.up = 1;
    mi_w = mi_r = data[0] & 1 ? 0xFFFFFFF0u : 0u;
    so_w = so_r = data[0] & 2 ? 0xFFFFFFF0u : 0u;
    midi_in_overflow = 0;
    sx_pos = sx_frame_len = 0;
    sx_ready = sx_collect = sx_busy = 0;
    for (size_t i = 1; i < size;) {
        uint32_t kind = data[i++], n = 4u + (kind & 60u);
        if (kind & 64u) {
            uint8_t s[8] = {0};
            for (uint32_t k = 0; k < 8u && i < size; k++) s[k] = data[i++];
            memcpy(ep0buf, s, 8);
            regs[0][S_CSR0] = 1;
            regs[0][S_COUNT0] = (uint8_t)(kind & 128u ? kind & 63u : 8u);
            ep0_service();
            MUST("control answer inside its buffer", ep_cnt[0] <= 64u);
            regs[0][S_CSR0] = 0;
            for (uint32_t k = 0; k < 40u && usb.e0_tx; k++) ep0_service();
            continue;
        }
        if ((kind & 3u) == 3u) {
            uint8_t burst[4] = {4, 1, 2, 3};
            for (uint32_t k = 0; k < 4u * (kind >> 2 & 15u) * 4u; k++) (void)ep1_take(burst, 4u);
        }
        if (n > size - i) n = (uint32_t)(size - i);
        uint8_t *packet = malloc(n ? n : 1u);
        memcpy(packet, data + i, n);
        i += n;
        (void)ep1_take(packet, n);
        free(packet);
        MUST("ring holds what it can", mi_w - mi_r <= MIQ);
        MUST("frame fits", sx_pos <= sizeof sx_frame && sx_frame_len <= sizeof sx_frame);
        if (kind & 128u) while (mi_r != mi_w) { MUST("only whole messages pass", may_pass(midi_in_q[mi_r % MIQ])); mi_r++; }
        const uint8_t *frame;
        uint32_t length;
        if (kind & 1u && ota_frame_get(&frame, &length)) {
            for (uint32_t k = 0; k < length; k++) MUST("seven bits in a frame", frame[k] < 128u);
            ota_frame_done();
        }
        if (usb.uboot_req || usb.ota_req) MUST("asked by its own six bytes", usb.sx_len == 6u);
    }
    return 0;
}

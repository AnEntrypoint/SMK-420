/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#define main upstream_main
#include "ble_stack_test.c"
#undef main
#include <stdlib.h>
#define MUST(what, ok) do { if (!(ok)) { fprintf(stderr, "BLE: %s, line %d\n", what, __LINE__); abort(); } } while (0)

static void deliver(const uint8_t *p, uint32_t n)
{
    uint8_t *exact = calloc(1, n + 3u);
    exact[0] = p[0];
    exact[1] = (uint8_t)n;
    memcpy(exact + 2, p + 1, n);
    ble_ll_hw_rx(0, exact, (uint8_t)(n + 2u));
    free(exact);
}

static void event(void)
{
    uint8_t pdu[2 + 255];
    for (int sent = 0; C.alive && hw.conn_on && sent < 32; sent++) {
        uint8_t n = ble_ll_hw_tx(0, pdu);
        if (!n) break;
        MUST("sends no more than it may", n <= 2u + hw.max_tx + 4u);
        ble_ll_hw_tx_acked(0);
    }
    if (!hw.conn_on) return;
    now_us += (uint32_t)C.interval * 1250u;
    ble_ll_hw_event_end(0, C.evt++, (uint8_t)C.alive);
}

int LLVMFuzzerTestOneInput(const uint8_t *d, size_t size)
{
    static int up;
    uint8_t body[1 + 251];
    if (size < 4) return 0;
    if (!up) { uint8_t a[6], random = ble_hw_addr(a); ble_init(a, random); ble_enable(1); up = 1; }
    if (hw.conn_on) { static const uint8_t bye[] = {3, 2, 0x13}; deliver(bye, 2); C.alive = 1; event(); C.alive = 0; for (int i = 0; i < 4000 && hw.conn_on; i++) event(); }
    MUST("a link that is gone ends", !hw.conn_on);
    if (d[0] & 1u) {
        uint8_t ind[36];
        for (int i = 0; i < 36; i++) ind[i] = (size_t)i + 1 < size ? d[i + 1] : 0;
        ind[0] = 0xC5; ind[1] = 34;
        memcpy(ind + 8, ADDR, 6);
        c_reset();
        C.interval = (uint16_t)(ind[24] | ind[25] << 8);
        (void)ble_ll_hw_connect_ind(ind, 36);
        MUST("only a possible interval", !hw.conn_on || (C.interval >= 6u && C.interval <= 3200u));
    } else (void)connect(24, 72);
    for (size_t i = d[0] & 1u ? 37 : 1; i + 2 < size && hw.conn_on;) {
        uint32_t kind = d[i++], n = d[i++];
        if (n > 251u) n = 251u;
        if (n > size - i) n = (uint32_t)(size - i);
        switch (kind & 7u) {
        case 0: case 1: body[0] = 3; memcpy(body + 1, d + i, n); deliver(body, n); break;
        case 2: body[0] = (uint8_t)(kind >> 3 & 3u); memcpy(body + 1, d + i, n); deliver(body, n); break;
        case 3: case 4: case 5: case 6: {
            static const uint16_t CID[4] = {4, 4, 5, 6};
            uint32_t k = n > 247u ? 247u : n, cid = CID[(kind & 7u) - 3u];
            body[0] = 2; body[1] = (uint8_t)k; body[2] = 0; body[3] = (uint8_t)cid; body[4] = 0;
            memcpy(body + 5, d + i, k);
            deliver(body, k + 4u);
            break;
        }
        case 7: C.alive = !(kind & 128u); app_out(0x903C6409u, now_us / 1000u); break;
        }
        i += n;
        if (kind & 32u) event();
    }
    for (uint32_t k = in_n > 512 ? in_n - 512 : 0; k < (uint32_t)in_n; k++) MUST("a message begins with its status or is SysEx", (in_pkt[k % 512] & 15u) - 4u < 4u || (in_pkt[k % 512] >> 8 & 128u));
    in_n = 0;
    return 0;
}

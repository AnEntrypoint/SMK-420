/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wint-to-pointer-cast"
#include "../firmware/hal/fm1_usb.h"
#pragma GCC diagnostic pop
static uint8_t regs[4][24], common[16], index_reg, read_reg;
static uint32_t USB_CON0, ep_cnt[4];
static void *ep_tadr[4];
static void mock_enable(uint32_t eps) { USB_CON0 &= ~(eps << 19); }
static void mock_buf(uint32_t ep, void *p) { (void)ep; (void)p; }
static void mock_send(uint32_t ep, void *p, uint32_t n) { ep_tadr[ep] = p; ep_cnt[ep] = n; }
static void mock_ep0_send(void *p, uint32_t n) { mock_send(0, p, n); }
static void mock_ep0_buf(void *p) { (void)p; }
static void mock_nop(void) {}
static void fm1_delay_ms(uint32_t ms) { (void)ms; }
static void mock_attach(void *p) { (void)p; }
static uint32_t mock_one(void) { return 1; }
static uint32_t mock_zero(void) { return 0; }
static void mock_read(uint32_t r) { read_reg = (uint8_t)r; }
static uint32_t mock_data(void)
{
    uint32_t r = read_reg;
    uint8_t value = r < 16 ? common[r] : regs[index_reg][r];
    if (r == 2 || r == 4 || r == 6) common[r] = 0;
    return value;
}
static void mock_write(uint32_t r, uint32_t v)
{
    if (r == 14) index_reg = (uint8_t)v;
    else if (r < 16) common[r] = (uint8_t)v;
    else if (!index_reg && r == 17) {
        if (v & 0x40u) regs[0][17] &= ~1u;
        if (!(v & 4u)) regs[0][17] &= ~4u;
    } else if (r == 17 && (v & 8u))
        regs[index_reg][r] = 0;
    else
        regs[index_reg][r] = (uint8_t)v;
}
#define fm1_usb_ep_enable mock_enable
#define fm1_usb_ep_txbuf mock_buf
#define fm1_usb_ep_rxbuf mock_buf
#define fm1_usb_ep_send mock_send
#define fm1_usb_ep0_send mock_ep0_send
#define fm1_usb_ep0_buf mock_ep0_buf
#define fm1_usb_rx_sync mock_nop
#define fm1_usb_sie_on mock_one
#define fm1_usb_sie_done mock_one
#define fm1_usb_sie_wr_start mock_write
#define fm1_usb_sie_rd_start mock_read
#define fm1_usb_sie_data mock_data
#define fm1_usb_reset mock_nop
#define fm1_usb_off mock_nop
#define fm1_usb_attach mock_attach
#define fm1_usb_sof_take mock_zero
#define RING_PUBLISH() ((void)0)
#define MELODEE_USB_AUDIO 0
#define MELODEE_CDC 0
#define MELODEE_OTA 1
#include "../firmware/src/usb.c"

static uint32_t now_ms;
static uint32_t ota_now_ms(void) { return now_ms; }
static void ota_idle(void) { now_ms += 50; }

#define NOTE(n) (0x09u | 0x90u << 8 | (uint32_t)(n) << 16 | 100u << 24)

static void note(uint32_t n) { midi_out_q[mo_w % MQ] = NOTE(n & 127u); mo_w++; }
static void clock_tick(void) { midi_rt_q[rt_w % RTQ] = 0x0Fu | 0xF8u << 8; rt_w++; }
static void host_takes(void) { regs[1][S_TXCSR1] = 0; }
static int pending(void) { return regs[1][S_TXCSR1] & 1u; }

static void setup_behind_a_stall(void)
{
    static const uint8_t get_config[8] = {0x80, 8, 0, 0, 0, 0, 1, 0};
    index_reg = 0;
    memcpy(ep0buf, get_config, sizeof get_config);
    regs[0][S_CSR0] = 4 | 1;
    regs[0][S_COUNT0] = 8;
    ep_cnt[0] = 0;
    ep0_service();
    assert(ep_cnt[0] == 1 && ep0buf[0] == 1);
    assert(!(regs[0][S_CSR0] & 4u));
    puts("SETUP that came before SentStall was serviced: answered in the same pass");
}

static void host_not_reading(void)
{
    uint32_t k, sent;
    static const uint8_t answer[] = {0xF0, 0x22, 0x24, 0x35, 0x11, 0xF7};
    note(1);
    usb_poll();
    assert(pending() && ep_cnt[1] == 4u);
    for (k = 0; k < 100u; k++) { note(2 + k); if (mo_w - mo_r > 4u) mo_r = mo_w - 4u; usb_poll(); }
    assert(!midi_usb_deaf && pending() && mo_w != mo_r);
    sent = usb.tx_pkts;
    usb_poll();
    assert(midi_usb_deaf && mo_w == mo_r && pending() && usb.tx_pkts == sent);
    assert(usb_midi_out_ready());
    for (k = 0; k < 1000u; k++) { note(k); clock_tick(); usb_poll(); assert(mo_w == mo_r && rt_w == rt_r); }
    assert(ota_wire_send(answer, sizeof answer) == 0 && so_w - so_r == 2u);
    usb_poll();
    assert(so_w - so_r == 2u && usb.tx_pkts == sent && pending());
    host_takes();
    usb_poll();
    assert(!midi_usb_deaf && so_w == so_r && ep_cnt[1] == 8u && ((uint8_t *)ep_tadr[1])[1] == 0xF0);
    host_takes();
    note(60);
    usb_poll();
    assert(ep_cnt[1] == 4u && ((uint8_t *)ep_tadr[1])[2] == 60);
    host_takes();
    usb_poll();
    puts("a host that does not read: notes and clock dropped after 50 ms, SysEx kept, fresh once it reads");
}

static void quiet_while_deaf(void)
{
    uint32_t k;
    note(1);
    usb_poll();
    for (k = 0; k < 200u; k++) { note(2); usb_poll(); }
    assert(midi_usb_deaf && pending() && mo_w == mo_r);
    host_takes();
    usb_poll();
    assert(!midi_usb_deaf);
    note(3);
    usb_poll();
    assert(pending());
    for (k = 0; k < 200u; k++) { note(4); usb_poll(); }
    assert(midi_usb_deaf);
    common[S_INTRUSB] = 4;
    usb_poll();
    assert(!midi_usb_deaf && !usb.config);
    puts("nothing queued still ends the stall; a bus reset clears it");
}

int main(void)
{
    usb.up = usb.config = 1;
    setup_behind_a_stall();
    host_not_reading();
    quiet_while_deaf();
    puts("USB MIDI IN: OK");
    return 0;
}

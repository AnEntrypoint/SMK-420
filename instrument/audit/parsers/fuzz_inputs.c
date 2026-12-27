/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#include <math.h>
#include <sched.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define BOARD_SMK37 1
#define MELODEE_BLE 1
#define RES_OK() 1
#define MIDI_TICKS_PER_MS 24000u
static volatile uint32_t fm1_ms;
#define MIDI_TIME_NOW() (fm1_ms * MIDI_TICKS_PER_MS)
#include "fm1_ble.h"
static uint32_t fm1_icfg(void) { return 0; }
static void fm1_irq_off(void) {}
static void fm1_icfg_set(uint32_t was) { (void)was; }
struct ble_rf_trims;
static int mel_ble_flash_read(void *context, uint32_t from, uint8_t *to, uint32_t n) { (void)context; (void)from; memset(to, 0xFF, n); return 1; }
static void mel_ble_radio_start(const struct ble_rf_trims *trims) { (void)trims; }
static void fm1_ble_crumb_boot(void) {}
static void str_cpy(char *to, const char *from, uint32_t room) { snprintf(to, room, "%s", from); }
static uint32_t clock_ms_ota;
static uint32_t ota_now_ms(void) { return clock_ms_ota; }
static void ota_idle(void) { clock_ms_ota++; }
static void sysex_heard(uint32_t port, uint8_t byte);
#define SYSEX_HEARD(port, byte) sysex_heard((port), (byte))
#define FELUCCA_BLE_HW 1
static void ble_hw_wl82_attach(void) {}
#include "../../../firmware/src/midi_ble.h"
#define RING_PUBLISH() __asm__ volatile("" ::: "memory")
#define main upstream_main
#include "gen_usb.c"
#undef main
#include "../../../firmware/src/midi_ble.c"
static int fails;
#include "gen_ble_peer.h"

#define CTL 32u
#define FS 44100u
static struct { volatile uint64_t keys; volatile uint32_t buttons; uint8_t key_vel[37]; uint32_t adc_ok; uint16_t fad_raw[8], wheel[2]; uint8_t fader[8]; uint16_t pedal; } fm1_in;
static int32_t smk_turned[8];
static const int8_t SMK_PK_NONE[16] = {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1};
static const int8_t *volatile smk_pad_key;
static int32_t smk_pad_take(void) { return -1; }
static struct { uint8_t asks; } question;
static int uart_free = 1;
#define SMO_TX_DONE() uart_free
#define SMO_TX_PUT(b) ((void)(b))
#include "../../../firmware/src/smk_midi_out.h"
static struct { volatile uint32_t count; } fm1_core1_fault;
static void fm1_aw_fence(void) { __atomic_thread_fence(__ATOMIC_SEQ_CST); }
static void fm1_aw_relax(void) { sched_yield(); }
#define AW_WORD uint32_t
#define AW_LOAD(p) __atomic_load_n(p, __ATOMIC_ACQUIRE)
#define AW_STORE(p, v) __atomic_store_n(p, v, __ATOMIC_RELEASE)
#define AW_TICKS() 0u
#define AW_TIMEOUT_TICKS 1u
#define AW_RAM_LOOP static
#define AW_IDLE() ((void)0)
#include "../../../firmware/src/audio_worker.h"
#include "../../../firmware/src/instrument.c"

#define MUST(what, ok) do { if (!(ok)) { fprintf(stderr, "INPUTS: %s, line %d\n", what, __LINE__); abort(); } } while (0)

static const uint8_t *in;
static size_t left;
static uint8_t next(void) { if (!left) return 0; left--; return *in++; }
static uint16_t frame_no;
static int frames_run = 1;
static uint32_t notes_heard, radio_heard;
static int32_t sound_block[2 * CTL];

static int held_from(uint32_t from)
{
    uint32_t any = 0;
    for (uint32_t p = 0; p < HEARD_PARTS; p++) for (uint32_t n = 0; n < HEARD_WORDS; n++) any |= heard.held[from][p][n];
    return any != 0;
}

static void timer_turn(void)
{
    usb_serving(1);
    ua_service();
    usb_serving(0);
    mel_ble_drain();
    usb_serving(1);
    usb_poll();
    usb_serving(0);
    MUST("ring holds what it can", mi_w - mi_r <= MIQ);
    MUST("out ring holds what it can", mo_w - mo_r <= MQ && rt_w - rt_r <= RTQ);
    for (uint32_t i = 0; i < BLE_LINKS; i++) MUST("link rings hold what they can", mb.ln[i].rw - mb.ln[i].rr <= MBQ && mb.ln[i].tw - mb.ln[i].tr <= MBQ && mb.ln[i].rt_w - mb.ln[i].rt_r <= MBRT);
}

static void audio_turn(void)
{
    static uint32_t frames;
    fm1_ms += (frames += CTL * 1000u) / FS;
    frames %= FS;
    instrument_events();
    notes_heard += held_from(FROM_USB);
    radio_heard += held_from(FROM_RADIO);
    instrument_run(&instrument, fm1_ms, CTL);
    ways_pay();
    link_pays();
    memset(sound_block, 0, sizeof sound_block);
    if (usb.up && usb.config && !usb.suspended) ua_audio(sound_block, 0, CTL, 4096u);
    MUST("link queues hold", instrument.link.w - instrument.link.r <= LINK_QUEUE);
    for (uint32_t i = 0; i < SND_KINDS; i++) MUST("held keys fit", rig.part[i].held <= SND_KEYS);
}

static void usb_packet_with(const uint8_t *bytes, uint32_t n)
{
    if (!usb.up || !usb.config || usb.rx_pend) return;
    memcpy(ep1rx, bytes, n);
    regs[1][S_RXCSR1] = 1;
    regs[1][S_RXCOUNT1] = (uint8_t)n;
    regs[1][S_RXCOUNT2] = 0;
    common[S_INTRRX1] |= 2u;
    timer_turn();
    regs[1][S_RXCSR1] = 0;
}

static void usb_sysex(const uint8_t *msg, uint32_t n)
{
    uint8_t p[64];
    uint32_t used = 0;
    for (uint32_t i = 0; i < n;) {
        uint32_t k = n - i >= 3u ? 3u : n - i, cin = i + k < n ? 4u : 4u + k;
        p[used] = (uint8_t)cin;
        for (uint32_t b = 0; b < 3u; b++) p[used + 1u + b] = b < k ? msg[i + b] : 0u;
        used += 4u;
        i += k;
        if (used == 64u || i == n) { usb_packet_with(p, used); used = 0; }
    }
}

static uint32_t make_message(uint8_t *to)
{
    uint8_t kind = next();
    uint32_t n = 0;
    if (kind < 140u) {
        static const uint8_t ST[8] = {0x90, 0x80, 0x90, 0xB0, 0xE0, 0xC0, 0xA0, 0xD0};
        uint8_t st = ST[kind & 7u] | (next() & (kind & 8u ? 15u : 3u));
        to[n++] = st;
        to[n++] = next() & 127u;
        if ((st & 0xE0u) != 0xC0u) to[n++] = next() & 127u;
    } else if (kind < 190u) {
        static const uint8_t HEAD[5] = {0xF0, 0x7D, 0x4D, 0x34, 0x01};
        memcpy(to, HEAD, 5);
        n = 5;
        to[n++] = next() % FAR_TYPES;
        for (uint32_t k = next() % 34u; k; k--) to[n++] = next() & 127u;
        to[n++] = 0xF7;
    } else if (kind < 210u) {
        static const uint8_t KEY[2][6] = {{0xF0, 0x22, 0x24, 0x35, 0x7D, 0xF7}, {0xF0, 0x22, 0x24, 0x35, 0x7F, 0xF7}};
        memcpy(to, KEY[kind & 1u], 6);
        n = 6;
    } else if (kind < 230u) {
        static const uint8_t RT[5] = {0xF8, 0xFA, 0xFB, 0xFC, 0xF2};
        to[n++] = RT[kind % 5u];
        if (to[0] == 0xF2) { to[n++] = next() & 127u; to[n++] = next() & 127u; }
    } else {
        for (uint32_t k = next() % 24u; k; k--) to[n++] = next();
    }
    return n;
}

static void usb_messages(void)
{
    uint8_t p[64], msg[64];
    uint32_t used = 0;
    for (uint32_t count = 1u + next() % 24u; count && left; count--) {
        uint32_t n = make_message(msg);
        if (n && msg[0] == 0xF0u) { if (used) { usb_packet_with(p, used); used = 0; } usb_sysex(msg, n); continue; }
        if (!n) continue;
        uint32_t st = msg[0], cin = st >= 0xF8u ? 15u : st == 0xF2u ? 3u : st >= 0x80u ? st >> 4 : next() & 15u;
        p[used] = (uint8_t)cin;
        for (uint32_t b = 0; b < 3u; b++) p[used + 1u + b] = b < n ? msg[b] : 0u;
        used += 4u;
        if (used == 64u) { usb_packet_with(p, used); used = 0; }
    }
    if (used) usb_packet_with(p, used);
}

static void ble_end_events(int n)
{
    for (int i = 0; i < n && hw.conn_on; i++) c_event();
}

static void ble_write(uint16_t h, const uint8_t *v, uint32_t n)
{
    uint8_t f[3 + 200];
    if (!hw.conn_on || C.qn > 40) return;
    f[0] = 0x52; f[1] = (uint8_t)h; f[2] = (uint8_t)(h >> 8);
    memcpy(f + 3, v, n);
    c_l2cap(4, f, (int)n + 3);
}

static void ble_messages(void)
{
    uint8_t pdu[200], msg[64];
    uint32_t used = 1;
    pdu[0] = 0x80;
    for (uint32_t count = 1u + next() % 24u; count && left; count--) {
        uint32_t n = make_message(msg);
        if (used + 2u * n + 4u > 160u) break;
        for (uint32_t i = 0; i < n; i++) {
            if (msg[i] & 0x80u) pdu[used++] = 0x80;
            pdu[used++] = msg[i];
        }
    }
    if (next() & 1u) { ble_write(H_MIDI_IO, pdu, used); return; }
    for (uint32_t i = 1, cut = 4u + next() % 16u; i < used; i += cut) {
        uint8_t part[40] = {0x80};
        uint32_t k = used - i < cut ? used - i : cut;
        memcpy(part + 1, pdu + i, k);
        ble_write(H_MIDI_IO, part, k + 1u);
    }
}

static void ble_goes(void)
{
    if (!hw.conn_on) return;
    static const uint8_t bye[] = {0x02, 0x13};
    if (next() & 1u) { if (C.qn < 60) c_ctrl(bye, 2); ble_end_events(4); }
    else { C.alive = 0; ble_end_events(4000); C.alive = 1; }
}

static void ble_comes(void)
{
    if (hw.conn_on || !hw.adv_on) return;
    (void)connect((uint16_t)(6u + next() % 20u), 100);
    ble_end_events(2);
    uint8_t on[2] = {1, 0};
    if (next() & 3u) { ble_write(H_MIDI_CCC, on, 2); ble_end_events(2); }
}

static void control_request(void)
{
    uint8_t s[8];
    for (uint32_t k = 0; k < 8u; k++) s[k] = next();
    if (s[0] & 1u) {
        static const uint8_t KNOWN[10][2] = {{0x00, 0x05}, {0x80, 0x06}, {0x00, 0x09}, {0x01, 0x0B}, {0x02, 0x01}, {0x22, 0x01}, {0xA2, 0x81}, {0x21, 0x01}, {0xA1, 0x82}, {0x81, 0x0A}};
        const uint8_t *k = KNOWN[s[1] % 10u];
        s[0] = k[0]; s[1] = k[1];
        if (s[0] == 0x01u) { s[4] = (uint8_t)(s[4] % 6u); s[2] %= 4u; s[3] = s[5] = s[6] = s[7] = 0; }
        if (s[0] == 0x22u || s[0] == 0xA2u) { s[2] = 0; s[3] = 1; s[4] = s[4] & 1u ? 0x02 : 0x82; s[5] = 0; s[6] = 3; s[7] = 0; }
        if (s[0] == 0x21u || s[0] == 0xA1u) { s[2] &= 1u; s[2] = s[2] ? 0xFF : 0; s[3] = (uint8_t)(1u + (s[3] & 1u)); s[4] = UA_IF_CONTROL; s[5] = UA_FEATURE_PLAY; s[6] = s[3] == 1u ? 1 : 2; s[7] = 0; }
        if (s[0] == 0x00u && s[1] == 0x09u) { s[2] %= 3u; s[3] = 0; }
    }
    if (!usb.up) return;
    memcpy(ep0buf, s, 8);
    regs[0][S_CSR0] = 1;
    regs[0][S_COUNT0] = 8;
    ep0_service();
    MUST("control answer inside its buffer", ep_cnt[0] <= 64u);
    if (ua_rate_pending || ua_feature_pending) {
        for (uint32_t k = 0; k < 4u; k++) ep0buf[k] = next();
        regs[0][S_CSR0] = next() & 0x15u;
        regs[0][S_COUNT0] = next() % 5u;
        ep0_service();
    }
    regs[0][S_CSR0] = 0;
    for (uint32_t k = 0; k < 40u && usb.e0_tx; k++) ep0_service();
}

static void audio_packet(void)
{
    if (!usb.up || !ua.play_alt) return;
    uint32_t n = next() | (uint32_t)(next() & 1u) << 8;
    for (uint32_t i = 0; i < sizeof ua_rx; i++) ua_rx[i] = (uint8_t)(i * next());
    regs[2][S_RXCSR1] = (uint8_t)(1u | (next() & 0x0Cu));
    regs[2][S_RXCOUNT1] = (uint8_t)n;
    regs[2][S_RXCOUNT2] = (uint8_t)(n >> 8);
    timer_turn();
    regs[2][S_RXCSR1] = 0;
}

static void start_all(void)
{
    static int up;
    memset(&usb, 0, sizeof usb);
    memset(common, 0, sizeof common);
    memset(regs, 0, sizeof regs);
    ua_reset();
    mi_w = mi_r = mo_w = mo_r = rt_w = rt_r = so_w = so_r = 0;
    midi_in_overflow = midi_usb_lost = midi_ble_lost = 0;
    sx_ready = sx_collect = sx_busy = 0;
    memset(&heard, 0, sizeof heard);
    usb.up = 1;
    setup(0, 9, 1, 0, 0);
    if (!up) {
        uint8_t addr[6], random_addr = ble_hw_addr(addr);
        mb_saved.magic = MEL_BLE_MAGIC;
        mb_saved.flags = MB_VISIBLE | MB_RADIO;
        mb_saved.valid = 1;
        memcpy(mb_saved.addr, addr, 6);
        (void)random_addr;
        mel_ble_boot();
        (void)mel_ble_set(1);
        up = 1;
    }
    instrument_start();
    for (uint32_t i = 0; i < 4u; i++) audio_turn();
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    if (size < 4) return 0;
    in = data;
    left = size;
    start_all();
    for (uint32_t ops = 0; left && ops < 120u; ops++) {
        switch (next() % 14u) {
        case 0: case 1: usb_messages(); break;
        case 2: control_request(); break;
        case 3: common[S_INTRUSB] = next() & 7u; timer_turn(); break;
        case 4: frames_run = next() & 1u; break;
        case 5: ble_comes(); break;
        case 6: ble_goes(); break;
        case 7: case 8: ble_messages(); ble_end_events(1 + (next() & 3u)); break;
        case 9: audio_packet(); break;
        case 10: for (uint32_t k = 1u + next() % 8u; k; k--) { if (frames_run && !(k & 1u)) frame(++frame_no & 0x7FFu); timer_turn(); audio_turn(); } break;
        case 11: {
            mel_ble_poll();
            usb_retry(fm1_ms);
            const uint8_t *p;
            uint32_t n;
            if (ota_frame_get(&p, &n)) { for (uint32_t k = 0; k < n; k++) MUST("seven bits in a frame", p[k] < 128u); ota_frame_done(); }
            break;
        }
        case 12: midi_sync_emit(0xF8u + (next() & 4u)); (void)midi_track_emit(0x9u | 0x90u << 8 | (uint32_t)(next() & 127u) << 16 | 100u << 24); ble_end_events(1); break;
        case 13: {
            uint8_t pdu[2 + 40];
            uint32_t n = next() % 30u;
            static const uint16_t CID[3] = {4, 5, 6};
            if (!hw.conn_on || C.qn > 50) break;
            for (uint32_t k = 0; k < n; k++) pdu[k] = next();
            if (next() & 1u) c_pdu((uint8_t)(next() & 3u), pdu, (int)n);
            else c_l2cap(CID[next() % 3u], pdu, (int)n);
            ble_end_events(1);
            break;
        }
        }
        timer_turn();
        audio_turn();
    }
    for (uint32_t i = 0; i < 16u; i++) { timer_turn(); audio_turn(); }
    common[S_INTRUSB] = 4;
    timer_turn();
    if (hw.conn_on) { static const uint8_t bye[] = {0x02, 0x13}; C.alive = 1; C.qn = 0; c_ctrl(bye, 2); ble_end_events(8); C.alive = 0; ble_end_events(4000); C.alive = 1; }
    MUST("the radio link ends", !hw.conn_on);
    for (uint32_t i = 0; i < 16u; i++) { timer_turn(); audio_turn(); }
    MUST("nothing is held when every host is gone", !heard_any(&heard));
    for (uint32_t i = 0; i < SND_KINDS; i++) MUST("no key stays down when every host is gone", !rig.part[i].held);
    return 0;
}

__attribute__((destructor)) static void said(void) { fprintf(stderr, "blocks with notes held from USB %u, from the radio %u\n", notes_heard, radio_heard); }

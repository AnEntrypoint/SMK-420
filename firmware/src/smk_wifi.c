/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#include "fm1_wifi.h"
#include "fm1_wifi_wlc.h"
#include "link_net.h"

enum { WIFI_RX_MOST = 1024, WIFI_RX_PASS = 6, WIFI_WAIT_MS = 5000, WIFI_NO_BLE_MS = 8000, WIFI_STATUS_MS = 500,
       WIFI_PEERLESS_US = 10000000, WIFI_TX_MOST_BAD = 16, WIFI_RX_MOST_SLOW = 4, WIFI_RX_SLOW_US = 5000, WIFI_VIEW_MS = 20 };
enum { WIFI_ON, WIFI_OFF_HELD, WIFI_OFF_CRASHED, WIFI_OFF_TX, WIFI_OFF_RX };

static uint32_t wifi_txb[(FM1_WIFI_TX_HDR + LINK_NET_TX_ROOM + 3u) / 4u];
static uint32_t wifi_rxb[(WIFI_RX_MOST + 8u) / 4u + 1u];
static link_net_t wifi_net __attribute__((section(ZEROED_AT_START)));
static uint32_t wifi_ticks, wifi_rest, wifi_tx_bad, wifi_rx_slow, wifi_polled_ms, wifi_viewed_ms;
static int64_t wifi_us;
static uint8_t wifi_up, wifi_off;

static int64_t wifi_now(void)
{
    uint32_t t = fm1_ticks(), passed = t - wifi_ticks + wifi_rest;
    wifi_ticks = t;
    wifi_rest = passed % FM1_TICKS_PER_US;
    wifi_us += passed / FM1_TICKS_PER_US;
    return wifi_us;
}

static void wifi_radio_send(uint32_t len)
{
    fm1_wifi_tx_prepare(wifi_txb, len, 1u, 1u);
    if (!fm1_wifi_tx(wifi_txb)) wifi_tx_bad = 0;
    else if (++wifi_tx_bad >= WIFI_TX_MOST_BAD) wifi_off = WIFI_OFF_TX;
}

static void wifi_radio_tune(const uint8_t *own, const uint8_t *bssid, uint32_t channel)
{
    fm1_wifi_addr_wr(FM1_WIFI_ADDR_OWN, own, 0x00FF0000u);
    fm1_wifi_addr_wr(FM1_WIFI_ADDR_BSSID, bssid, 0u);
    fm1_wifi_addr_wr(FM1_WIFI_WCID_ADDR(1), bssid, 0u);
    fm1_wifi_mac_wr(FM1_WIFI_WCID_ATTR(1), 0u);
    fm1_wifi_set_channel(channel);
}

static void wifi_radio_listen(int everything)
{
    fm1_wifi_mac_wr(FM1_WIFI_RX_FILTER, everything ? FM1_WIFI_RX_FILTER_ALL : FM1_WIFI_RX_FILTER_STA);
}

static const link_net_radio_t WIFI_RADIO = {wifi_radio_send, wifi_radio_tune, wifi_radio_listen};

static void wifi_start(void)
{
    uint8_t mac[6];
    for (uint32_t i = 0; i < 6u; i++) mac[i] = mb_saved.addr[5u - i];
    mac[0] = (uint8_t)((mac[0] & 0xFCu) | 0x02u);
    wifi_armed = WIFI_ARMED;
    fm1_p33_write(0x74u, 0xC0u);
    fm1_wifi_up(fm1_wlc_hi, fm1_wlc_c, FM1_WLC_N);
    wifi_us = (int64_t)fm1_ms * 1000;
    wifi_ticks = fm1_ticks();
    uint32_t bpm = *(volatile uint32_t *)&instrument.beat.bpm;
    link_net_init(&wifi_net, &WIFI_RADIO, (uint8_t *)wifi_txb + FM1_WIFI_TX_HDR, mac, fm1_ble_rng32() ^ fm1_ticks(),
                  (uint32_t)long_divided(60000000000ull + bpm / 2u, bpm), wifi_now());
    wifi_up = 1;
}

static void wifi_service(void)
{
    if (wifi_off) return;
    if (!wifi_up) {
        if (fm1_ms < WIFI_WAIT_MS || !mb.started || !fm1_power_ready) return;
        if (bootguard.plain) wifi_off = WIFI_OFF_HELD;
        else if (bootguard.failed || wifi_armed == WIFI_ARMED) wifi_off = WIFI_OFF_CRASHED;
        else wifi_start();
        return;
    }
    for (uint32_t i = 0; i < WIFI_RX_PASS; i++) {
        uint32_t asked = fm1_ticks();
        int32_t n = fm1_wifi_rx(wifi_rxb, WIFI_RX_MOST);
        if (n < 0 && fm1_ticks() - asked >= WIFI_RX_SLOW_US * FM1_TICKS_PER_US) {
            if (++wifi_rx_slow >= WIFI_RX_MOST_SLOW) wifi_off = WIFI_OFF_RX;
            break;
        }
        if (n <= 0) break;
        wifi_rx_slow = 0;
        const uint8_t *frame = (const uint8_t *)wifi_rxb + 4u;
        uint32_t len = fm1_wifi_rx_mpdu_len(frame);
        if (len + FM1_WIFI_RXWI <= (uint32_t)n) link_net_frame(&wifi_net, wifi_now(), frame + FM1_WIFI_RXWI, len);
    }
    if (fm1_ms == wifi_polled_ms) return;
    wifi_polled_ms = fm1_ms;
    link_net_poll(&wifi_net, wifi_now());
}

static void wifi_session(void)
{
    wifi_service();
    if (!wifi_up || wifi_off) return;
    uint32_t wanted = link_in_tempo_request(&instrument.follow);
    if (wanted) link_net_tempo(&wifi_net, wifi_now(), wanted);
    if (fm1_ms - wifi_viewed_ms < WIFI_VIEW_MS) return;
    wifi_viewed_ms = fm1_ms;
    struct link_view view;
    int64_t now = wifi_now();
    view.valid = (uint8_t)link_net_view(&wifi_net, now, &view.peers, &view.micros_per_beat, &view.beat_ubeats);
    view.at_us = (uint64_t)now;
    link_in_view(&instrument.follow, &view, (uint64_t)now);
}

static char *wifi_word(char *to, const char *text)
{
    while (*text) *to++ = *text++;
    *to = 0;
    return to;
}

static char *wifi_number(char *to, int32_t value, int decimals)
{
    char digits[16];
    fmt_fix(digits, value, decimals);
    return wifi_word(to, digits);
}

static void wifi_line(char *to)
{
    static const char *const OFF[5] = {"", "WIFI OFF: < HELD", "WIFI OFF: CRASHED", "WIFI E10 NO SEND", "WIFI E11 NO RECEIVE"};
    static const char *const WHY[10] = {"", "", "E2 NO SIGNAL", "E3 NO ticker", "E4 NO AUTH", "E5 NO ASSOC", "E6 KICKED", "E7 NO DHCP", "", "E9 AP LOST"};
    static const char *const STAGE[4] = {"WIFI SCAN", "WIFI LEAVES", "WIFI AUTH", "WIFI ASSOC"};
    if (wifi_off) { wifi_word(to, OFF[wifi_off]); return; }
    if (!wifi_up) { wifi_word(to, !fm1_power_ready ? "WIFI E12 NO SUPPLY" : fm1_ms >= WIFI_NO_BLE_MS && !mb.started ? "WIFI E1 NO BLE" : "WIFI WAITS"); return; }
    if (wifi_net.state != LINK_NET_UP) {
        if (wifi_net.code) wifi_word(wifi_word(to, "WIFI "), WHY[wifi_net.code % 10u]);
        else wifi_word(to, STAGE[wifi_net.state % 4u]);
        return;
    }
    if (!wifi_net.ip.ip) { wifi_word(to, "WIFI DHCP"); return; }
    uint16_t peers;
    uint32_t micros;
    int64_t beat, now = wifi_now();
    (void)link_net_view(&wifi_net, now, &peers, &micros, &beat);
    if (!peers) {
        to = wifi_word(to, now - wifi_net.since >= WIFI_PEERLESS_US ? "E8 NO PEER ." : "IP .");
        wifi_number(to, (int32_t)(wifi_net.ip.ip & 255u), 0);
        return;
    }
    to = wifi_number(wifi_word(to, "LINK "), peers, 0);
    wifi_number(wifi_word(to, "  "), (int32_t)(600000000u / micros), 1);
}

static void wifi_status(void)
{
    static uint32_t looked_ms;
    static char drawn[40];
    char line[40];
    if (question.asks || question.notice) { drawn[0] = 0; return; }
    if (fm1_ms - looked_ms < WIFI_STATUS_MS) return;
    looked_ms = fm1_ms;
    wifi_line(line);
    if (str_eq(line, drawn)) return;
    str_cpy(drawn, line, sizeof drawn);
    say(line, WIFI_STATUS_ROW);
}

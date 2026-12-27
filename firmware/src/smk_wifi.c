/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#include "fm1_wifi.h"
#include "fm1_wifi_wlc.h"
#include "link_net.h"

enum { WIFI_RX_MOST = 1024, WIFI_RX_PASS = 6, WIFI_WAIT_MS = 3000, WIFI_MICROS_PER_BEAT = 500000 };

static uint32_t wifi_txb[(FM1_WIFI_TX_HDR + LINK_NET_TX_ROOM + 3u) / 4u];
static uint32_t wifi_rxb[(WIFI_RX_MOST + 8u) / 4u + 1u];
static link_net_t wifi_net __attribute__((section(ZEROED_AT_START)));
static uint32_t wifi_ticks, wifi_rest;
static int64_t wifi_us;
static uint8_t wifi_up;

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
    (void)fm1_wifi_tx(wifi_txb);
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

static void wifi_supply(void)
{
    uint32_t flags = fm1_icfg();
    fm1_irq_off();
    fm1_p33_write(0x74u, 0xC0u);
    fm1_icfg_set(flags);
}

static void wifi_start(void)
{
    uint8_t mac[6];
    for (uint32_t i = 0; i < 6u; i++) mac[i] = mb_saved.addr[5u - i];
    mac[0] = (uint8_t)((mac[0] & 0xFCu) | 0x02u);
    fm1_wifi_up(fm1_wlc_hi, fm1_wlc_c, FM1_WLC_N);
    wifi_us = (int64_t)fm1_ms * 1000;
    wifi_ticks = fm1_ticks();
    link_net_init(&wifi_net, &WIFI_RADIO, (uint8_t *)wifi_txb + FM1_WIFI_TX_HDR, mac, fm1_ble_rng32(), WIFI_MICROS_PER_BEAT, wifi_now());
    wifi_up = 1;
}

static void wifi_service(void)
{
    if (!wifi_up) {
        if (!mb.started || !fm1_power_ready || fm1_ms < WIFI_WAIT_MS) return;
        wifi_start();
    }
    for (uint32_t i = 0; i < WIFI_RX_PASS; i++) {
        int32_t n = fm1_wifi_rx(wifi_rxb, WIFI_RX_MOST);
        if (n <= 0) break;
        const uint8_t *frame = (const uint8_t *)wifi_rxb + 4u;
        uint32_t len = fm1_wifi_rx_mpdu_len(frame);
        if (len + FM1_WIFI_RXWI <= (uint32_t)n) link_net_frame(&wifi_net, wifi_now(), frame + FM1_WIFI_RXWI, len);
    }
    link_net_poll(&wifi_net, wifi_now());
}

static void wifi_session(void)
{
    wifi_service();
    if (!wifi_up) return;
    struct link_view view;
    int64_t now = wifi_now();
    view.valid = (uint8_t)link_net_view(&wifi_net, now, &view.peers, &view.micros_per_beat, &view.beat_ubeats);
    view.at_us = (uint64_t)now;
    link_in_view(&instrument.follow, &view, (uint64_t)now);
    uint32_t wanted = link_in_tempo_request(&instrument.follow);
    if (wanted) link_net_tempo(&wifi_net, wifi_now(), wanted);
}

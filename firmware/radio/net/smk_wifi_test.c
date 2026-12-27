/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../wifi/wifi_ip.c"
#include "../wifi/wifi_sta_open.c"
#include "../link-c/link_c.c"
#include "link_net.c"
#include "fake_ap.h"
#include "link_in.h"
#include "fm1_wifi.h"

enum { MAC_QUEUE = 64, WIFI_ARMED = 0x57494649u, WIFI_STATUS_ROW = 216, FM1_TICKS_PER_US = 24 };
#define ZEROED_AT_START ".bss.late"

static uint32_t fm1_ms;
static int64_t stalled;
static uint32_t fm1_ticks(void) { return (uint32_t)((now + stalled) * FM1_TICKS_PER_US); }
static uint8_t fm1_power_ready = 1;
static struct { uint8_t started; } mb;
static struct { uint8_t addr[6]; } mb_saved = {{0x55, 0x44, 0x33, 0x22, 0x11, 0x00}};
static struct { uint32_t plain, failed; } bootguard;
static uint32_t wifi_armed;
static struct { struct { uint32_t bpm; } beat; follow_t follow; } instrument;
static struct { uint8_t asks, notice; } question;
static char line_shown[40];
static uint32_t lines_drawn, ups, sends, supplies, channel_set, pass_frames;
static int rx_hangs, rx_oversized, tx_fails, everything;

static void say(const char *text, uint32_t row) { CHECK(row == WIFI_STATUS_ROW && strlen(text) < 21); strcpy(line_shown, text); lines_drawn++; }
static int str_eq(const char *a, const char *b) { return !strcmp(a, b); }
static void str_cpy(char *d, const char *s, unsigned max) { snprintf(d, max, "%s", s); }
static void fmt_fix(char *b, int32_t v, int decimals) { if (decimals) sprintf(b, "%d.%d", v / 10, v % 10); else sprintf(b, "%d", v); }
static uint32_t fm1_ble_rng32(void) { return 0xC0FFEE11u; }
static void fm1_p33_write(uint32_t a, uint8_t d) { CHECK(a == 0x74u && d == 0xC0u); supplies++; }

static struct { uint32_t len; uint8_t b[800]; } air[MAC_QUEUE];
static uint32_t air_in, air_out;

static const char *where(void) { static char t[64]; snprintf(t, sizeof t, "line \"%s\"", line_shown); return t; }

static void to_air(const uint8_t *f, uint32_t len)
{
    if (air_in - air_out >= MAC_QUEUE || len > 760u) return;
    uint8_t *to = air[air_in % MAC_QUEUE].b;
    memset(to, 0, FM1_WIFI_RXWI);
    to[2] = (uint8_t)len;
    to[3] = (uint8_t)(len >> 8);
    memcpy(to + FM1_WIFI_RXWI, f, len);
    air[air_in++ % MAC_QUEUE].len = FM1_WIFI_RXWI + len;
}

void fm1_wifi_up(const uint16_t *hi, const uint8_t *code, uint32_t n) { CHECK(hi && code && n > 500u && supplies == 1u); ups++; }
void fm1_wifi_set_channel(uint32_t ch) { channel_set = ch; }
void fm1_wifi_addr_wr(uint32_t r, const uint8_t *a, uint32_t top) { (void)r; (void)a; (void)top; }
void fm1_wifi_mac_wr(uint32_t r, uint32_t v) { if (r == FM1_WIFI_RX_FILTER) everything = v == FM1_WIFI_RX_FILTER_ALL; }

void fm1_wifi_tx_prepare(uint32_t *buf, uint32_t mpdu_len, uint32_t wcid, uint32_t ack)
{
    CHECK(wcid == 1u && ack == 1u && mpdu_len <= LINK_NET_TX_ROOM);
    buf[0] = mpdu_len + 22u;
}

int fm1_wifi_tx(uint32_t *buf)
{
    sends++;
    if (tx_fails) { stalled += 10000; return -1; }
    ap_hears((const uint8_t *)buf + FM1_WIFI_TX_HDR, buf[0] - 22u);
    return 0;
}

int32_t fm1_wifi_rx(uint32_t *buf, uint32_t max)
{
    if (rx_hangs) { stalled += 10000; return -1; }
    if (rx_oversized) return -1;
    if (air_in == air_out) return 0;
    uint32_t n = air[air_out % MAC_QUEUE].len;
    CHECK(n <= max);
    memcpy((uint8_t *)buf + 4, air[air_out++ % MAC_QUEUE].b, n);
    pass_frames++;
    return (int32_t)n;
}

#include "../../src/smk_wifi.c"

static void run(int64_t until)
{
    while (now < until) {
        now += 1000;
        fm1_ms = (uint32_t)(now / 1000);
        beacons();
        for (int i = 0; i < QUEUE; i++)
            if (queue[i].used && queue[i].at <= now) {
                struct packet p = queue[i];
                queue[i].used = 0;
                if (!on_air) continue;
                if (p.to_peer) lc_receive(&peer, now, p.src, (uint16_t)p.src_port, p.b, p.len);
                else to_air(p.b, p.len);
            }
        lc_poll(&peer, now);
        pass_frames = 0;
        wifi_session();
        CHECK(pass_frames <= WIFI_RX_PASS);
        wifi_service();
        wifi_service();
        wifi_status();
        instrument.follow.frames += 44u;
        link_in_takes(&instrument.follow);
    }
}

static void power_on(void)
{
    wifi_up = wifi_off = 0;
    wifi_ticks = wifi_rest = wifi_tx_bad = wifi_rx_slow = wifi_polled_ms = wifi_viewed_ms = 0;
    wifi_us = 0;
    memset(&wifi_net, 0, sizeof wifi_net);
    memset(queue, 0, sizeof queue);
    memset(&instrument, 0, sizeof instrument);
    instrument.beat.bpm = 124000;
    bootguard.plain = bootguard.failed = wifi_armed = 0;
    mb.started = 1;
    air_in = air_out = 0;
    line_shown[0] = 0;
    ups = sends = supplies = 0;
    rx_hangs = rx_oversized = tx_fails = 0;
    asked_sta = sta_answered = 0;
    now = 0;
    stalled = 0;
    lc_init(&peer, PEER_IP, 30000, peer_send, 0, 99, 468750);
    lc_enable(&peer, 1, 0);
    question.asks = 1;
    wifi_status();
    question.asks = 0;
}

static void stays_off(const char *line)
{
    run(20000000);
    CHECK(!ups && !sends && !supplies && !strcmp(line_shown, line));
}

static void linked(uint32_t micros)
{
    CHECK(instrument.follow.view.valid && instrument.follow.view.peers == 1);
    CHECK(instrument.follow.view.micros_per_beat == micros && (uint32_t)lc_mpb(&peer) == micros);
    int64_t apart = instrument.follow.view.beat_ubeats - lc_beat_at(&peer, (int64_t)instrument.follow.view.at_us);
    CHECK(apart > -6000 && apart < 6000);
}

int main(void)
{
    power_on();
    bootguard.plain = 1;
    stays_off("WIFI OFF: < HELD");
    power_on();
    bootguard.failed = 1;
    stays_off("WIFI OFF: CRASHED");
    power_on();
    wifi_armed = WIFI_ARMED;
    stays_off("WIFI OFF: CRASHED");
    power_on();
    mb.started = 0;
    run(6000000);
    CHECK(!ups && !strcmp(line_shown, "WIFI WAITS"));
    run(9000000);
    CHECK(!ups && !strcmp(line_shown, "WIFI E1 NO BLE"));
    power_on();
    fm1_power_ready = 0;
    stays_off("WIFI E12 NO SUPPLY");
    fm1_power_ready = 1;

    power_on();
    run(4999000);
    CHECK(!ups && !sends && !supplies);
    run(5200000);
    CHECK(ups == 1 && supplies == 1 && wifi_armed == WIFI_ARMED && channel_set == 6);
    CHECK(lc_mpb(&wifi_net.node) == 483871);
    run(20000000);
    CHECK(wifi_net.state == LINK_NET_UP && !strncmp(line_shown, "LINK 1  128.0", 13));
    linked(468750);
    link_in_asks(&instrument.follow, 132000);
    run(now + 6000000);
    linked(454545);
    CHECK(!strncmp(line_shown, "LINK 1  132.0", 13));
    uint32_t drawn = lines_drawn;
    run(now + 5000000);
    CHECK(lines_drawn == drawn);

    on_air = 0;
    run(now + 9000000);
    CHECK(!strcmp(line_shown, "WIFI E9 AP LOST") || !strcmp(line_shown, "WIFI E2 NO SIGNAL"));
    CHECK(!instrument.follow.view.valid || !instrument.follow.view.peers);
    on_air = 1;
    run(now + 20000000);
    linked(454545);

    rx_oversized = 1;
    run(now + 2000000);
    rx_oversized = 0;
    CHECK(!wifi_off);
    rx_hangs = 1;
    run(now + 2000000);
    CHECK(wifi_off && !strcmp(line_shown, "WIFI E11 NO RECEIVE"));
    uint32_t sent = sends;
    run(now + 2000000);
    CHECK(sends == sent);

    power_on();
    run(20000000);
    tx_fails = 1;
    run(now + 60000000);
    CHECK(wifi_off && !strcmp(line_shown, "WIFI E10 NO SEND"));
    printf("off by < and after a crash, start at five seconds, join, the view and the tempo at the instrument, loss, hung radio: ok\n");
    return 0;
}

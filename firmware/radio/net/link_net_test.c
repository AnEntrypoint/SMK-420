/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../wifi/wifi_ip.c"
#include "../wifi/wifi_sta_open.c"
#include "../link-c/link_c.c"
#include "link_net.c"
#include "fake_ap.h"

static link_net_t net;
static uint8_t txb[LINK_NET_TX_ROOM];
static int everything = -1;
static uint8_t tuned[6];
static uint32_t tuned_channel;

static const char *where(void) { static char t[16]; snprintf(t, sizeof t, "state %u", net.state); return t; }
static void to_air(const uint8_t *f, uint32_t len) { link_net_frame(&net, now, f, len); }
static void radio_send(uint32_t len) { ap_hears(txb, len); }

static void radio_tune(const uint8_t *own, const uint8_t *bssid, uint32_t channel)
{
    CHECK(!memcmp(own, STA, 6));
    memcpy(tuned, bssid, 6);
    tuned_channel = channel;
}

static void radio_listen(int all) { everything = all; }

static const link_net_radio_t RADIO = {radio_send, radio_tune, radio_listen};

static void run(int64_t until)
{
    while (now < until) {
        now += 1000;
        beacons();
        for (int i = 0; i < QUEUE; i++)
            if (queue[i].used && queue[i].at <= now) {
                struct packet p = queue[i];
                queue[i].used = 0;
                if (!on_air) continue;
                if (p.to_peer) lc_receive(&peer, now, p.src, (uint16_t)p.src_port, p.b, p.len);
                else link_net_frame(&net, now, p.b, p.len);
            }
        lc_poll(&peer, now);
        link_net_poll(&net, now);
    }
}

static void together(uint32_t mpb)
{
    uint16_t peers;
    uint32_t ours;
    int64_t beat;
    CHECK(link_net_view(&net, now, &peers, &ours, &beat));
    CHECK(peers == 1 && lc_peers(&peer) == 1);
    CHECK(ours == mpb && (uint32_t)lc_mpb(&peer) == mpb);
    int64_t apart = beat - lc_beat_at(&peer, now);
    printf("peers %u, %u us a beat, %lld micro-beats apart\n", peers, ours, (long long)apart);
    CHECK(apart > -6000 && apart < 6000);
}

static void stage(int *flag, uint32_t code, int64_t for_us)
{
    *flag = 1;
    link_net_init(&net, &RADIO, txb, STA, 12345, 500000, now);
    run(now + for_us);
    CHECK(net.code == code && !(net.state == LINK_NET_UP && net.ip.ip));
    *flag = 0;
}

int main(void)
{
    lc_init(&peer, PEER_IP, 30000, peer_send, 0, 99, 468750);
    link_net_init(&net, &RADIO, txb, STA, 12345, 500000, now);
    run(3000000);
    CHECK(net.code == LINK_NET_FINE && net.state == LINK_NET_UP);
    on_air = 0;
    link_net_init(&net, &RADIO, txb, STA, 12345, 500000, now);
    run(now + 3000000);
    CHECK(net.code == LINK_NET_DEAF);
    on_air = 1;
    stage(&hidden, LINK_NET_NO_AP, 3000000);
    stage(&deaf_auth, LINK_NET_NO_AUTH, 6000000);
    stage(&deaf_assoc, LINK_NET_NO_ASSOC, 6000000);
    stage(&deaf_dhcp, LINK_NET_NO_DHCP, 32000000);
    associations = 0;
    igmp_seen = 0;
    sta_answered = asked_sta = 0;
    memset(queue, 0, sizeof queue);
    lc_enable(&peer, 1, now);
    link_net_init(&net, &RADIO, txb, STA, 12345, 500000, now);
    CHECK(everything == 1 && tuned_channel == 6);
    run(now + 3000000);
    CHECK(net.state == LINK_NET_UP);
    CHECK(!memcmp(tuned, AP, 6) && everything == 0);
    CHECK(net.ip.ip == STA_IP && net.ip.gw == AP_IP);
    CHECK(associations == 1 && !auth_bad && !assoc_bad && igmp_seen);
    CHECK(net.code == LINK_NET_FINE);
    run(now + 9000000);
    together(468750);
    CHECK(sta_answered && !to_wrong_mac);

    link_net_tempo(&net, now, 500000);
    run(now + 6000000);
    together(500000);

    on_air = 0;
    run(now + 10000000);
    uint16_t peers;
    uint32_t mpb;
    int64_t beat;
    CHECK(net.code == LINK_NET_LOST);
    CHECK(net.state != LINK_NET_UP && !link_net_view(&net, now, &peers, &mpb, &beat) && !peers);

    on_air = 1;
    run(now + 20000000);
    CHECK(net.state == LINK_NET_UP && associations >= 2);
    together(500000);

    uint8_t gone[26];
    memset(gone, 0, sizeof gone);
    gone[0] = 0xC0;
    memcpy(gone + 4, STA, 6);
    memcpy(gone + 10, AP, 6);
    gone[24] = 3;
    link_net_frame(&net, now, gone, sizeof gone);
    CHECK(net.state == LINK_NET_SCAN && net.code == LINK_NET_KICKED);
    run(now + 10000000);
    together(500000);

    uint32_t seed = 7;
    for (int i = 0; i < 200000; i++) {
        uint8_t junk[600];
        seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5;
        uint32_t n = seed % sizeof junk;
        for (uint32_t k = 0; k < n; k++) { seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5; junk[k] = (uint8_t)seed; }
        if (n >= 40) {
            if (i & 1) { from_ds(junk, STA, PEER_MAC, (i & 2) ? 0x0806 : 0x0800); if (!(i & 2)) { junk[32] = 0x45; junk[41] = 17; } }
            else if (i & 2) { junk[0] = 0x80; memcpy(junk + 16, AP, 6); }
        }
        uint8_t *exact = malloc(n ? n : 1);
        memcpy(exact, junk, n);
        link_net_frame(&net, now, exact, n);
        free(exact);
        if (!(i % 100)) { now += 1000; link_net_poll(&net, now); }
        for (int k = 0; k < QUEUE; k++) queue[k].used = 0;
    }
    printf("open join, DHCP, IGMP, Link session, tempo both ways, loss and rejoin, broken frames: ok\n");
    return 0;
}

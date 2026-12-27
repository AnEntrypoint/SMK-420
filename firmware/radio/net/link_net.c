/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#include <string.h>
#include "link_net.h"

static uint32_t link_net_random = 1u;

static void link_net_rand(uint8_t *out, uint8_t n)
{
    while (n--) {
        link_net_random ^= link_net_random << 13;
        link_net_random ^= link_net_random >> 17;
        link_net_random ^= link_net_random << 5;
        *out++ = (uint8_t)(link_net_random >> 24);
    }
}

static void link_net_send(link_net_t *n, uint32_t len)
{
    if (len && len <= LINK_NET_TX_ROOM) n->radio->send(len);
}

static void link_net_who_has(link_net_t *n, uint32_t ip)
{
    uint8_t *f = n->tx, *a = f + 32;
    memset(f, 0, 60);
    f[0] = 0x08;
    f[1] = 0x01;
    memcpy(f + 4, n->ip.bssid, 6);
    memcpy(f + 10, n->mac, 6);
    memset(f + 16, 0xFF, 6);
    f[22] = (uint8_t)(n->ip.tx_seq << 4);
    f[23] = (uint8_t)(n->ip.tx_seq >> 4);
    n->ip.tx_seq++;
    f[24] = f[25] = 0xAA;
    f[26] = 0x03;
    f[30] = 0x08;
    f[31] = 0x06;
    a[1] = 1;
    a[2] = 0x08;
    a[4] = 6;
    a[5] = 4;
    a[7] = 1;
    memcpy(a + 8, n->mac, 6);
    for (uint32_t i = 0; i < 4u; i++) {
        a[14 + i] = (uint8_t)(n->ip.ip >> (24u - 8u * i));
        a[24 + i] = (uint8_t)(ip >> (24u - 8u * i));
    }
    link_net_send(n, 60);
}

static int link_net_address_known(const link_net_t *n, uint32_t ip)
{
    if (ip >= 0xE0000000u || (ip & n->ip.netmask) != (n->ip.ip & n->ip.netmask)) return 1;
    for (uint32_t i = 0; i < WIFI_IP_ARP; i++)
        if (n->ip.arp_tbl[i].valid && n->ip.arp_tbl[i].ip == ip) return 1;
    return 0;
}

static int link_net_out(void *ctx, uint32_t ip, uint16_t port, const uint8_t *data, uint32_t len)
{
    link_net_t *n = ctx;
    if (n->state != LINK_NET_UP || len > LC_MSG_MAX) return -1;
    if (!link_net_address_known(n, ip)) {
        link_net_who_has(n, ip);
        return -1;
    }
    link_net_send(n, wifi_ip_send_udp(&n->ip, LINK_NET_PORT, ip, port, data, len, n->tx));
    return 0;
}

static void link_net_datagram(void *ctx, int64_t now, uint32_t src, uint16_t src_port, uint32_t dst, uint16_t dst_port,
                              const uint8_t *p, uint32_t len)
{
    link_net_t *n = ctx;
    (void)dst;
    (void)dst_port;
    if (src != n->ip.ip) lc_receive(&n->node, now, src, src_port, p, len);
}

static void link_net_addressed(void *ctx, uint32_t ip)
{
    link_net_t *n = ctx;
    n->code = LINK_NET_FINE;
    lc_set_address(&n->node, ip, LINK_NET_PORT);
    lc_enable(&n->node, 1, n->now);
}

static void link_net_to(link_net_t *n, uint32_t state)
{
    n->state = (uint8_t)state;
    n->since = n->now;
    n->tries = 0;
}

static void link_net_scan(link_net_t *n, int resting)
{
    link_net_to(n, LINK_NET_SCAN);
    n->resting = (uint8_t)resting;
    n->has_found = 0;
    n->radio->listen(1);
    n->radio->tune(n->mac, n->found, LINK_NET_CHANNEL);
}

static void link_net_drop(link_net_t *n, uint32_t code)
{
    n->code = (uint8_t)code;
    n->heard = 0;
    n->state = LINK_NET_SCAN;
    lc_set_address(&n->node, 0, LINK_NET_PORT);
    lc_enable(&n->node, 0, n->now);
    n->ip.ip = 0;
    link_net_scan(n, 1);
}

static void link_net_beacon(link_net_t *n, const uint8_t *f, uint32_t len)
{
    const uint8_t *bssid = f + 16;
    uint32_t named = 0;
    if (len < 36u || f[34] & 0x10u) return;
    for (uint32_t at = 36u; at + 2u <= len && at + 2u + f[at + 1] <= len; at += 2u + f[at + 1]) {
        if (f[at] == 0) named = f[at + 1] == sizeof LINK_NET_SSID - 1u && !memcmp(f + at + 2, LINK_NET_SSID, sizeof LINK_NET_SSID - 1u);
        if (f[at] == 3 && f[at + 1] == 1 && f[at + 2] != LINK_NET_CHANNEL) return;
    }
    if (!named || (n->has_found && memcmp(bssid, n->found, 6) >= 0)) return;
    memcpy(n->found, bssid, 6);
    n->has_found = 1;
}

static void link_net_auth(link_net_t *n)
{
    link_net_send(n, wifi_sta_build_auth(&n->sta, n->tx));
}

static void link_net_associate(link_net_t *n)
{
    link_net_send(n, wifi_sta_build_assoc_req(&n->sta, n->tx));
}

static void link_net_joined(link_net_t *n)
{
    link_net_to(n, LINK_NET_UP);
    n->heard_at = n->now;
    n->radio->listen(0);
    wifi_ip_init(&n->ip, n->mac, n->found, link_net_rand);
    n->ip.ctx = n;
    n->ip.udp_rx = link_net_datagram;
    n->ip.on_addr = link_net_addressed;
    wifi_ip_bind(&n->ip, LC_MCAST_PORT);
    wifi_ip_bind(&n->ip, LINK_NET_PORT);
    wifi_ip_join(&n->ip, LC_MCAST_IP);
    link_net_send(n, wifi_ip_dhcp_start(&n->ip, n->tx));
}

void link_net_init(link_net_t *n, const link_net_radio_t *radio, uint8_t *tx, const uint8_t mac[6], uint32_t seed, uint32_t micros_per_beat, int64_t now)
{
    memset(n, 0, sizeof *n);
    n->radio = radio;
    n->tx = tx;
    n->now = now;
    memcpy(n->mac, mac, 6);
    link_net_random = seed ? seed : 1u;
    lc_init(&n->node, 0, LINK_NET_PORT, link_net_out, n, seed, (int32_t)micros_per_beat);
    wifi_sta_init(&n->sta, mac);
    link_net_scan(n, 0);
}

void link_net_frame(link_net_t *n, int64_t now, const uint8_t *f, uint32_t len)
{
    n->now = now;
    if (len < 24u || len > LINK_NET_FRAME_MOST) return;
    if (n->heard < 0xFFFFFFFFu) n->heard++;
    if (n->state == LINK_NET_SCAN) {
        if (!n->resting && (f[0] == 0x80u || f[0] == 0x50u)) link_net_beacon(n, f, len);
        return;
    }
    if (memcmp(f + 10, n->found, 6)) return;
    n->heard_at = now;
    if ((f[0] == 0xC0u || f[0] == 0xA0u) && !memcmp(f + 4, n->mac, 6)) {
        if (n->state > LINK_NET_LEAVE) link_net_drop(n, LINK_NET_KICKED);
        return;
    }
    if (n->state == LINK_NET_AUTH && !wifi_sta_rx_frame(&n->sta, f, len)) {
        link_net_to(n, LINK_NET_ASSOC);
        link_net_associate(n);
        return;
    }
    if (n->state == LINK_NET_ASSOC && !wifi_sta_rx_frame(&n->sta, f, len)) {
        link_net_joined(n);
        return;
    }
    if (n->state != LINK_NET_UP || (f[0] & 0x0Cu) != 0x08u || (f[1] & 0x43u) != 0x02u) return;
    if (!wifi_ip_early_filter(&n->ip, f, len)) return;
    uint32_t out = 0;
    if (wifi_ip_rx_frame(&n->ip, f, len, now, n->tx, &out) == 1) link_net_send(n, out);
}

void link_net_poll(link_net_t *n, int64_t now)
{
    int64_t since = now - n->since;
    n->now = now;
    switch (n->state) {
    case LINK_NET_SCAN:
        if (n->resting) {
            if (since >= LINK_NET_REST_US) link_net_scan(n, 0);
        } else if (since >= LINK_NET_SCAN_US) {
            if (!n->has_found) {
                if (n->code <= LINK_NET_NO_AP) n->code = n->heard ? LINK_NET_NO_AP : LINK_NET_DEAF;
                n->resting = 1;
                n->since = now;
                break;
            }
            link_net_to(n, LINK_NET_LEAVE);
            n->heard_at = now;
            n->radio->tune(n->mac, n->found, LINK_NET_CHANNEL);
            wifi_sta_set_ap(&n->sta, n->found, (const uint8_t *)LINK_NET_SSID, sizeof LINK_NET_SSID - 1u);
            link_net_send(n, wifi_sta_build_deauth(&n->sta, n->tx));
        }
        break;
    case LINK_NET_LEAVE:
        if (since >= LINK_NET_LEAVE_US) { link_net_to(n, LINK_NET_AUTH); link_net_auth(n); }
        break;
    case LINK_NET_AUTH:
    case LINK_NET_ASSOC:
        if (since < LINK_NET_STEP_US) break;
        if (++n->tries >= LINK_NET_TRIES) {
            n->code = n->state == LINK_NET_AUTH ? LINK_NET_NO_AUTH : LINK_NET_NO_ASSOC;
            link_net_scan(n, 1);
            break;
        }
        n->since = now;
        if (n->state == LINK_NET_AUTH) link_net_auth(n);
        else link_net_associate(n);
        break;
    default:
        if (now - n->heard_at >= LINK_NET_LOST_US) { link_net_drop(n, LINK_NET_LOST); break; }
        if (!n->ip.ip && since >= LINK_NET_ADDRESS_US) { link_net_drop(n, LINK_NET_NO_DHCP); break; }
        link_net_send(n, wifi_ip_poll(&n->ip, now, n->tx));
        lc_poll(&n->node, now);
        break;
    }
}

int link_net_view(const link_net_t *n, int64_t now, uint16_t *peers, uint32_t *micros_per_beat, int64_t *beat)
{
    int valid = n->state == LINK_NET_UP && n->node.enabled;
    *peers = valid ? (uint16_t)lc_peers(&n->node) : 0;
    *micros_per_beat = (uint32_t)lc_mpb(&n->node);
    *beat = valid ? lc_beat_at(&n->node, now) : 0;
    return valid;
}

void link_net_tempo(link_net_t *n, int64_t now, uint32_t micros_per_beat)
{
    n->now = now;
    lc_set_tempo(&n->node, (int32_t)micros_per_beat, now);
}

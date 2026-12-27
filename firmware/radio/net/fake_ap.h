/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#pragma once
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char *where(void);
static void to_air(const uint8_t *f, uint32_t len);

#define CHECK(x) do { if (!(x)) { printf("%s:%d: %s (t=%lld us, %s)\n", __FILE__, __LINE__, #x, (long long)now, where()); exit(1); } } while (0)

enum { QUEUE = 256, DELAY_US = 2000, PEER_IP = 0xC0A8040Au, STA_IP = 0xC0A80414u, AP_IP = 0xC0A80401u };

static const uint8_t STA[6] = {0x02, 0x11, 0x22, 0x33, 0x44, 0x55};
static const uint8_t AP[6] = {0x02, 0xAA, 0, 0, 0, 1};
static const uint8_t HIGHER_AP[6] = {0x02, 0xEE, 0, 0, 0, 1};
static const uint8_t LOCKED_AP[6] = {0x02, 0x00, 0, 0, 0, 1};
static const uint8_t OTHER_AP[6] = {0x02, 0x01, 0, 0, 0, 1};
static const uint8_t PEER_MAC[6] = {0x02, 0xBB, 0, 0, 0, 7};

static int64_t now;
static struct lc_node peer;
static int on_air = 1, hidden, deaf_auth, deaf_assoc, deaf_dhcp, asked_sta, sta_answered, igmp_seen, auth_bad, assoc_bad, to_wrong_mac, associations;

struct packet { int used, to_peer; int64_t at; uint32_t len, src, src_port; uint8_t b[700]; };
static struct packet queue[QUEUE];

static struct packet *later(int to_peer)
{
    for (int i = 0; i < QUEUE; i++)
        if (!queue[i].used) { queue[i].used = 1; queue[i].to_peer = to_peer; queue[i].at = now + DELAY_US; return &queue[i]; }
    printf("queue full\n");
    exit(1);
}

static void to_station(const uint8_t *f, uint32_t len)
{
    struct packet *p = later(0);
    memcpy(p->b, f, len);
    p->len = len;
}

static void put16(uint8_t *p, uint32_t v) { p[0] = (uint8_t)(v >> 8); p[1] = (uint8_t)v; }
static void put32(uint8_t *p, uint32_t v) { put16(p, v >> 16); put16(p + 2, v); }
static uint32_t get16(const uint8_t *p) { return (uint32_t)p[0] << 8 | p[1]; }
static uint32_t get32(const uint8_t *p) { return get16(p) << 16 | get16(p + 2); }

static uint32_t from_ds(uint8_t *f, const uint8_t *da, const uint8_t *sa, uint32_t type)
{
    memset(f, 0, 32);
    f[0] = 0x08;
    f[1] = 0x02;
    memcpy(f + 4, da, 6);
    memcpy(f + 10, AP, 6);
    memcpy(f + 16, sa, 6);
    f[24] = f[25] = 0xAA;
    f[26] = 3;
    put16(f + 30, type);
    return 32;
}

static void udp_to_station(const uint8_t *da, const uint8_t *sa, uint32_t src, uint32_t src_port, uint32_t dst, uint32_t dst_port, const uint8_t *d, uint32_t n)
{
    uint8_t f[700];
    uint32_t o = from_ds(f, da, sa, 0x0800);
    uint8_t *ip = f + o, *udp = ip + 20;
    memset(ip, 0, 28);
    ip[0] = 0x45;
    put16(ip + 2, 28 + n);
    ip[8] = 64;
    ip[9] = 17;
    put32(ip + 12, src);
    put32(ip + 16, dst);
    put16(udp, src_port);
    put16(udp + 2, dst_port);
    put16(udp + 4, 8 + n);
    memcpy(udp + 8, d, n);
    to_station(f, o + 28 + n);
}

static void arp_to_station(uint32_t op, const uint8_t *da, const uint8_t *sha, uint32_t spa, const uint8_t *tha, uint32_t tpa)
{
    uint8_t f[64];
    uint32_t o = from_ds(f, da, sha, 0x0806);
    uint8_t *a = f + o;
    put16(a, 1);
    put16(a + 2, 0x0800);
    a[4] = 6;
    a[5] = 4;
    put16(a + 6, op);
    memcpy(a + 8, sha, 6);
    put32(a + 14, spa);
    memcpy(a + 18, tha, 6);
    put32(a + 24, tpa);
    to_station(f, o + 28);
}

static const uint8_t *multicast_mac(void) { static const uint8_t m[6] = {1, 0, 0x5E, 0x4C, 0x4E, 0x4B}; return m; }

static int peer_send(void *ctx, uint32_t ip, uint16_t port, const uint8_t *d, uint32_t n)
{
    (void)ctx;
    if (!on_air) return 0;
    if (ip == LC_MCAST_IP) udp_to_station(multicast_mac(), PEER_MAC, PEER_IP, 30000, LC_MCAST_IP, LC_MCAST_PORT, d, n);
    else if (ip == STA_IP) {
        if (!sta_answered) {
            if (!asked_sta) { static const uint8_t none[6], all[6] = {255, 255, 255, 255, 255, 255}; arp_to_station(1, all, PEER_MAC, PEER_IP, none, STA_IP); asked_sta = 1; }
            return -1;
        }
        udp_to_station(STA, PEER_MAC, PEER_IP, 30000, STA_IP, port, d, n);
    }
    return 0;
}

static void management(uint8_t type, const uint8_t *body, uint32_t n)
{
    uint8_t f[64];
    memset(f, 0, 24);
    f[0] = type;
    memcpy(f + 4, STA, 6);
    memcpy(f + 10, AP, 6);
    memcpy(f + 16, AP, 6);
    memcpy(f + 24, body, n);
    to_station(f, 24 + n);
}

static void dhcp_answer(const uint8_t *m, uint32_t type)
{
    uint8_t r[300];
    memset(r, 0, sizeof r);
    r[0] = 2;
    r[1] = 1;
    r[2] = 6;
    memcpy(r + 4, m + 4, 4);
    put32(r + 16, STA_IP);
    memcpy(r + 28, STA, 6);
    put32(r + 236, 0x63825363u);
    uint8_t *o = r + 240;
    *o++ = 53; *o++ = 1; *o++ = (uint8_t)type;
    *o++ = 54; *o++ = 4; put32(o, AP_IP); o += 4;
    *o++ = 1; *o++ = 4; put32(o, 0xFFFFFF00u); o += 4;
    *o++ = 3; *o++ = 4; put32(o, AP_IP); o += 4;
    *o++ = 255;
    static const uint8_t all[6] = {255, 255, 255, 255, 255, 255};
    udp_to_station(all, AP, AP_IP, 67, 0xFFFFFFFFu, 68, r, (uint32_t)(o - r));
}

static void ap_hears(const uint8_t *f, uint32_t len)
{
    CHECK(len >= 24 && len <= LINK_NET_TX_ROOM);
    CHECK(!memcmp(f + 4, AP, 6) && !memcmp(f + 10, STA, 6));
    CHECK(!(f[1] & 0x40));
    if (!on_air) return;
    if (f[0] == 0xB0) {
        if (deaf_auth) return;
        static const uint8_t ok[6] = {0, 0, 2, 0, 0, 0};
        if (get16(f + 24) != 0) auth_bad++;
        management(0xB0, ok, 6);
    } else if (f[0] == 0x00) {
        if (deaf_assoc) return;
        int ssid = 0, rsn = 0;
        for (uint32_t at = 28; at + 2 <= len; at += 2u + f[at + 1]) {
            if (f[at] == 0) ssid = f[at + 1] == 6 && !memcmp(f + at + 2, "ticker", 6);
            if (f[at] == 48 || f[at] == 221) rsn = 1;
        }
        if (!ssid || rsn || (f[24] & 0x10)) assoc_bad++;
        associations++;
        static const uint8_t ok[6] = {0x21, 0x04, 0, 0, 1, 0xC0};
        management(0x10, ok, 6);
    } else if (f[0] == 0x08) {
        CHECK((f[1] & 3) == 1);
        const uint8_t *llc = f + 24, *p = llc + 8, *da = f + 16;
        uint32_t type = get16(llc + 6);
        if (type == 0x0806) {
            uint32_t op = get16(p + 6), tpa = get32(p + 24);
            if (op == 1 && tpa == PEER_IP) arp_to_station(2, STA, PEER_MAC, PEER_IP, STA, STA_IP);
            if (op == 1 && tpa == AP_IP) arp_to_station(2, STA, AP, AP_IP, STA, STA_IP);
            if (op == 2 && tpa == PEER_IP) { CHECK(!memcmp(p + 8, STA, 6) && get32(p + 14) == STA_IP); sta_answered = 1; }
        } else if (type == 0x0800 && p[9] == 2) {
            if (get32(p + 16) == LC_MCAST_IP) igmp_seen++;
        } else if (type == 0x0800 && p[9] == 17) {
            const uint8_t *udp = p + 4u * (p[0] & 15u);
            uint32_t dst = get32(p + 16), sport = get16(udp), dport = get16(udp + 2), n = get16(udp + 4) - 8u;
            if (dport == 67) {
                if (deaf_dhcp) return;
                const uint8_t *m = udp + 8;
                uint32_t kind = 0;
                for (const uint8_t *o = m + 240; o < m + n && *o != 255; o += o[1] + 2u) if (*o == 53) kind = o[2];
                if (kind == 1) dhcp_answer(m, 2);
                if (kind == 3) dhcp_answer(m, 5);
            } else if (dst == LC_MCAST_IP) {
                struct packet *q = later(1);
                memcpy(q->b, udp + 8, n);
                q->len = n;
                q->src = get32(p + 12);
                q->src_port = sport;
                udp_to_station(multicast_mac(), STA, get32(p + 12), sport, dst, dport, udp + 8, n);
            } else if (dst == PEER_IP) {
                if (memcmp(da, PEER_MAC, 6)) { to_wrong_mac++; return; }
                struct packet *q = later(1);
                memcpy(q->b, udp + 8, n);
                q->len = n;
                q->src = get32(p + 12);
                q->src_port = sport;
            }
        }
    }
}

static void beacon(const uint8_t *bssid, const char *ssid, int privacy, int channel)
{
    uint8_t f[80];
    memset(f, 0, sizeof f);
    f[0] = 0x80;
    memset(f + 4, 0xFF, 6);
    memcpy(f + 10, bssid, 6);
    memcpy(f + 16, bssid, 6);
    f[32] = 100;
    f[34] = privacy ? 0x11 : 0x01;
    uint32_t o = 36, n = (uint32_t)strlen(ssid);
    f[o++] = 0; f[o++] = (uint8_t)n; memcpy(f + o, ssid, n); o += n;
    f[o++] = 3; f[o++] = 1; f[o++] = (uint8_t)channel;
    to_air(f, o);
}

static void beacons(void)
{
    if (!on_air || now % 102000) return;
    if (!hidden) {
        beacon(HIGHER_AP, "ticker", 0, 6);
        beacon(AP, "ticker", 0, 6);
    }
    beacon(LOCKED_AP, "ticker", 1, 6);
    beacon(OTHER_AP, "tickex", 0, 6);
}

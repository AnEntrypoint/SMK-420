/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#pragma once
#include <stdint.h>
#include "wifi_ip.h"
#include "wifi_sta_open.h"
#include "link_c.h"

#define LINK_NET_SSID "ticker"
enum { LINK_NET_CHANNEL = 6, LINK_NET_PORT = 20900, LINK_NET_TX_ROOM = 576, LINK_NET_FRAME_MOST = 1500 };
enum { LINK_NET_SCAN, LINK_NET_LEAVE, LINK_NET_AUTH, LINK_NET_ASSOC, LINK_NET_UP };
enum { LINK_NET_FINE, LINK_NET_DEAF = 2, LINK_NET_NO_AP, LINK_NET_NO_AUTH, LINK_NET_NO_ASSOC, LINK_NET_KICKED, LINK_NET_NO_DHCP, LINK_NET_LOST = 9 };
enum { LINK_NET_SCAN_US = 600000, LINK_NET_REST_US = 2000000, LINK_NET_LEAVE_US = 150000, LINK_NET_STEP_US = 400000,
       LINK_NET_TRIES = 6, LINK_NET_LOST_US = 8000000, LINK_NET_ADDRESS_US = 30000000 };

typedef struct {
    void (*send)(uint32_t len);
    void (*tune)(const uint8_t *own, const uint8_t *bssid, uint32_t channel);
    void (*listen)(int everything);
} link_net_radio_t;

typedef struct {
    const link_net_radio_t *radio;
    uint8_t *tx;
    int64_t now, since, heard_at;
    uint8_t mac[6], found[6];
    uint8_t state, tries, has_found, resting, code;
    uint32_t heard;
    struct wifi_sta sta;
    struct wifi_ip ip;
    struct lc_node node;
} link_net_t;

void link_net_init(link_net_t *n, const link_net_radio_t *radio, uint8_t *tx, const uint8_t mac[6], uint32_t seed, uint32_t micros_per_beat, int64_t now);
void link_net_frame(link_net_t *n, int64_t now, const uint8_t *frame, uint32_t len);
void link_net_poll(link_net_t *n, int64_t now);
int link_net_view(const link_net_t *n, int64_t now, uint16_t *peers, uint32_t *micros_per_beat, int64_t *beat);
void link_net_tempo(link_net_t *n, int64_t now, uint32_t micros_per_beat);

/* SPDX-License-Identifier: GPL-3.0-only OR MPL-2.0 */
/* Copyright (C) 2026 Henri David */
#ifndef WIFI_STA_OPEN_H
#define WIFI_STA_OPEN_H
#include <stdint.h>

#define WIFI_STA_SSID_MAX 32u

enum wifi_sta_state {
    WIFI_STA_STATE_IDLE = 0,
    WIFI_STA_STATE_AUTH,
    WIFI_STA_STATE_ASSOC,
    WIFI_STA_STATE_CONNECTED,
    WIFI_STA_STATE_FAILED,
};

struct wifi_sta {
    enum wifi_sta_state state;
    uint8_t mac[6];                        /* Station MAC address (SPA) */
    uint8_t bssid[6];                      /* AP BSSID / MAC address (AA) */
    uint8_t ssid[WIFI_STA_SSID_MAX];
    uint32_t ssid_len;
    uint16_t aid;                          /* Assigned Association ID */
    uint16_t tx_seq;                       /* Transmit sequence counter */
};

void wifi_sta_init(struct wifi_sta *sta, const uint8_t sta_mac[6]);
void wifi_sta_set_ap(struct wifi_sta *sta, const uint8_t bssid[6], const uint8_t *ssid, uint32_t ssid_len);
uint32_t wifi_sta_build_deauth(struct wifi_sta *sta, uint8_t *tx_buf);   /* leaving: reason 3 */
uint32_t wifi_sta_build_auth(struct wifi_sta *sta, uint8_t *tx_buf);
int wifi_sta_parse_auth_resp(const struct wifi_sta *sta, const uint8_t *frame, uint32_t len);
uint32_t wifi_sta_build_assoc_req(struct wifi_sta *sta, uint8_t *tx_buf);
int wifi_sta_parse_assoc_resp(struct wifi_sta *sta, const uint8_t *frame, uint32_t len);
int wifi_sta_rx_frame(struct wifi_sta *sta, const uint8_t *frame, uint32_t len);

#endif

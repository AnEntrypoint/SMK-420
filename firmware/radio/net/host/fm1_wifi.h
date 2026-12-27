/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#pragma once
#include <stdint.h>

#define FM1_WIFI_TX_HDR 24u
#define FM1_WIFI_RXWI 16u
#define FM1_WIFI_ADDR_OWN 0x1008u
#define FM1_WIFI_ADDR_BSSID 0x1010u
#define FM1_WIFI_WCID_ADDR(n) (0x1800u + 8u * (n))
#define FM1_WIFI_WCID_ATTR(n) (0x6800u + 4u * (n))
#define FM1_WIFI_RX_FILTER 0x1400u
#define FM1_WIFI_RX_FILTER_ALL 0x1u
#define FM1_WIFI_RX_FILTER_STA 0x15F97u

void fm1_wifi_up(const uint16_t *hi, const uint8_t *code, uint32_t n);
void fm1_wifi_set_channel(uint32_t ch);
void fm1_wifi_addr_wr(uint32_t r, const uint8_t *a, uint32_t top);
void fm1_wifi_mac_wr(uint32_t r, uint32_t v);
void fm1_wifi_tx_prepare(uint32_t *buf, uint32_t mpdu_len, uint32_t wcid, uint32_t ack);
int fm1_wifi_tx(uint32_t *buf);
int32_t fm1_wifi_rx(uint32_t *buf, uint32_t max);
static inline uint32_t fm1_wifi_rx_mpdu_len(const uint8_t *f) { return (uint32_t)(f[2] | f[3] << 8) & 0xFFFu; }

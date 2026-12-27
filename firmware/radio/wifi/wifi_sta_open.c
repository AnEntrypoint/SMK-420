/* SPDX-License-Identifier: GPL-3.0-only OR MPL-2.0 */
/* Copyright (C) 2026 Henri David */
#include "wifi_sta_open.h"
#include <string.h>
static void build_mgmt_hdr(struct wifi_sta *sta, uint8_t fc0, uint8_t *tx_buf)
{
    uint16_t seq = sta->tx_seq++;
    memset(tx_buf, 0, 24);
    tx_buf[0] = fc0;
    tx_buf[2] = 0x3A; tx_buf[3] = 0x01;             /* Duration */
    memcpy(tx_buf + 4, sta->bssid, 6);              /* Addr 1: DA (AP BSSID) */
    memcpy(tx_buf + 10, sta->mac, 6);               /* Addr 2: SA (Station MAC) */
    memcpy(tx_buf + 16, sta->bssid, 6);             /* Addr 3: BSSID */
    tx_buf[22] = (uint8_t)(seq << 4);               /* Sequence Control */
    tx_buf[23] = (uint8_t)(seq >> 4);
}
static int parse_mgmt_resp(const struct wifi_sta *sta, const uint8_t *frame, uint32_t len, uint8_t fc0)
{
    if (!sta || !frame || len < 30u)
        return -1;
    if ((frame[0] & 0xFCu) != fc0)
        return -1;
    if (memcmp(frame + 4, sta->mac, 6) != 0 || memcmp(frame + 10, sta->bssid, 6) != 0)
        return -1;
    return 0;
}
void wifi_sta_init(struct wifi_sta *sta, const uint8_t sta_mac[6])
{
    memset(sta, 0, sizeof(*sta));
    memcpy(sta->mac, sta_mac, 6);
    sta->state = WIFI_STA_STATE_IDLE;
}

void wifi_sta_set_ap(struct wifi_sta *sta, const uint8_t bssid[6], const uint8_t *ssid, uint32_t ssid_len)
{
    memcpy(sta->bssid, bssid, 6);
    sta->ssid_len = ssid_len > WIFI_STA_SSID_MAX ? WIFI_STA_SSID_MAX : ssid_len;
    memcpy(sta->ssid, ssid, sta->ssid_len);
    sta->state = WIFI_STA_STATE_AUTH;
}
uint32_t wifi_sta_build_auth(struct wifi_sta *sta, uint8_t *tx_buf)
{
    if (!sta || !tx_buf)
        return 0;
    build_mgmt_hdr(sta, 0xB0, tx_buf);
    /* Auth body: Algorithm Open System (0), Seq 1, Status 0 */
    tx_buf[24] = 0x00; tx_buf[25] = 0x00;           /* Auth algorithm 0 */
    tx_buf[26] = 0x01; tx_buf[27] = 0x00;           /* Auth transaction seq 1 */
    tx_buf[28] = 0x00; tx_buf[29] = 0x00;           /* Status code 0 */
    return 30u;
}
int wifi_sta_parse_auth_resp(const struct wifi_sta *sta, const uint8_t *frame, uint32_t len)
{
    if (parse_mgmt_resp(sta, frame, len, 0xB0) != 0)
        return -1;
    /* Body: Alg 0, Seq 2, Status 0 */
    if (frame[24] != 0 || frame[25] != 0 || frame[26] != 2 || frame[27] != 0 || frame[28] != 0 || frame[29] != 0)
        return -1;
    return 0;
}
/* Deauthentication, reason 3 (the sending station is leaving): the AP forgets us, so a later join starts clean */
uint32_t wifi_sta_build_deauth(struct wifi_sta *sta, uint8_t *tx_buf)
{
    if (!sta || !tx_buf)
        return 0;
    build_mgmt_hdr(sta, 0xC0, tx_buf);
    tx_buf[24] = 0x03; tx_buf[25] = 0x00;
    return 26u;
}
uint32_t wifi_sta_build_assoc_req(struct wifi_sta *sta, uint8_t *tx_buf)
{
    static const uint8_t rates[10] = {0x01, 0x08, 0x82, 0x84, 0x8B, 0x96, 0x0C, 0x12, 0x18, 0x24};
    static const uint8_t ext_rates[6] = {0x32, 0x04, 0x30, 0x48, 0x60, 0x6C};
    uint32_t off;

    if (!sta || !tx_buf)
        return 0;
    build_mgmt_hdr(sta, 0x00, tx_buf);
    off = 24;

    /* Fixed Parameters: Capability Info (0x0431), Listen Interval (10) */
    tx_buf[off++] = 0x21; tx_buf[off++] = 0x04;     /* ESS, Short Preamble, Short Slot */
    tx_buf[off++] = 0x0A; tx_buf[off++] = 0x00;     /* Listen interval: 10 */

    /* Tag 0: SSID */
    tx_buf[off++] = 0x00;
    tx_buf[off++] = (uint8_t)sta->ssid_len;
    memcpy(tx_buf + off, sta->ssid, sta->ssid_len);
    off += sta->ssid_len;

    /* Tag 1: Supported Rates (1, 2, 5.5, 11, 6, 9, 12, 18 Mbps) */
    memcpy(tx_buf + off, rates, sizeof(rates));
    off += sizeof(rates);

    /* Tag 50 (0x32): Extended Supported Rates (24, 36, 48, 54 Mbps) */
    memcpy(tx_buf + off, ext_rates, sizeof(ext_rates));
    off += sizeof(ext_rates);

    return off;
}
int wifi_sta_parse_assoc_resp(struct wifi_sta *sta, const uint8_t *frame, uint32_t len)
{
    uint16_t status;
    if (parse_mgmt_resp(sta, frame, len, 0x10) != 0)
        return -1;
    /* Fixed parameters: Capability (24..25), Status (26..27), AID (28..29) */
    status = (uint16_t)frame[26] | ((uint16_t)frame[27] << 8);
    if (status != 0)
        return -1;
    sta->aid = ((uint16_t)frame[28] | ((uint16_t)frame[29] << 8)) & 0x3FFFu;
    return 0;
}
int wifi_sta_rx_frame(struct wifi_sta *sta, const uint8_t *frame, uint32_t len)
{
    if (sta->state == WIFI_STA_STATE_AUTH && wifi_sta_parse_auth_resp(sta, frame, len) == 0) {
        sta->state = WIFI_STA_STATE_ASSOC;
        return 0;
    }
    if (sta->state == WIFI_STA_STATE_ASSOC && wifi_sta_parse_assoc_resp(sta, frame, len) == 0) {
        sta->state = WIFI_STA_STATE_CONNECTED;
        return 0;
    }
    return -1;
}

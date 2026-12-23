/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../../../firmware/src/scratch.h"
#define BOARD_SMK37 1
#define SMK_MODEL "SMK-37 Elite"
#define MELODEE_ID SMK_MODEL "_900"
#define MELODEE_OTA_DRYRUN 0
#define MUST(what, ok) do { if (!(ok)) { fprintf(stderr, "OTA: %s, line %d\n", what, __LINE__); abort(); } } while (0)

static uint8_t flash[0x100000], kept[0x100000], package[0x8000], wire[1024];
static uint32_t wire_n, wire_full, clock_ms, commits, changes, idles, session;
static const uint8_t *data;
static size_t left;
static uint8_t next(void) { if (!left) return 0; left--; return *data++; }
static uint32_t pack(const uint8_t *in, uint32_t n, uint8_t *out)
{
    uint32_t acc = 0, bits = 0, o = 0;
    while (n--) { acc |= (uint32_t)*in++ << bits; bits += 8; while (bits >= 7) { out[o++] = acc & 127u; acc >>= 7; bits -= 7; } }
    if (bits) out[o++] = acc & 127u;
    return o;
}
static uint32_t unpack(const uint8_t *in, uint32_t n, uint8_t *out)
{
    uint32_t acc = 0, bits = 0, o = 0;
    while (n--) { acc |= (uint32_t)*in++ << bits; bits += 7; if (bits >= 8) { out[o++] = (uint8_t)acc; acc >>= 8; bits -= 8; } }
    return o;
}
static int ota_wire_send(const uint8_t *p, uint32_t n)
{
    static uint8_t u[64], m[600];
    MUST("a whole frame", n < 60u && p[0] == 0xF0 && p[n - 1u] == 0xF7);
    unpack(p + 1, n - 2u, u);
    if (u[2] != 0x30) return 0;
    uint32_t at = u[7] | u[8] << 8 | u[9] << 16 | (uint32_t)u[10] << 24, k = u[11] | u[12] << 8 | (uint32_t)u[13] << 16, sum = 0;
    MUST("asks for what fits", k <= 512u);
    uint8_t mood = next();
    if (mood == 255u) return 0;
    if (mood == 254u) { wire_n = 0; while (wire_n < sizeof wire && left) wire[wire_n++] = next() & 127u; wire_full = 1; return 0; }
    memcpy(m, "\x00\x59\x30", 3);
    m[3] = (uint8_t)(k + 8u); m[4] = (uint8_t)((k + 8u) >> 8); m[5] = m[6] = 0;
    memcpy(m + 7, &at, 4);
    m[11] = (uint8_t)k; m[12] = (uint8_t)(k >> 8); m[13] = 0;
    for (uint32_t i = 0; i < k; i++) m[14 + i] = at == 0xE0000000u ? (i < 8u ? (uint8_t)"success"[i] : 0) : at + i < sizeof package ? package[at + i] : at + i - 0x4400u < 0x100000u ? kept[(at + i - 0x400u) & 0xFFFFFu] : 0;
    if (mood == 253u) m[14 + next() % k] ^= 1u;
    for (uint32_t i = 6; i < 14u + k; i++) sum += m[i];
    m[14 + k] = (uint8_t)~sum;
    wire_n = pack(m, 15u + k, wire);
    wire_full = 1;
    return 0;
}
static int ota_frame_get(const uint8_t **p, uint32_t *n) { if (!wire_full) return 0; *p = wire; *n = wire_n; return 1; }
static void ota_frame_done(void) { wire_full = 0; }
static uint32_t ota_now_ms(void) { return clock_ms; }
static void ota_idle(void) { clock_ms += 50; idles++; }
static int inside(uint32_t from, uint32_t n) { return from >= 0xBB000u && from <= 0xC0000u && n <= 0xC0000u - from; }
static int ota_erase(uint32_t from) { changes++; MUST("erases the staging area only", inside(from, 4096u) && !(from & 4095u)); memset(flash + from, 0xFF, 4096); return 0; }
static int ota_prog(uint32_t from, const void *p, uint32_t n) { changes++; MUST("writes the staging area only", inside(from, n)); for (uint32_t i = 0; i < n; i++) flash[from + i] &= ((const uint8_t *)p)[i]; return 0; }
static int ota_fread(uint32_t from, void *p, uint32_t n) { MUST("reads the chip only", from <= sizeof flash && n <= sizeof flash - from); memcpy(p, flash + from, n); return 0; }
static void ota_show(uint32_t step, int32_t code) { (void)step; (void)code; memset(&main_scratch, 0xA5, sizeof main_scratch); }
static uint32_t staged_whole(void);
static void ota_commit(const uint8_t *record) { commits++; MUST("a commit has its loader", staged_whole()); MUST("a commit has its record", !memcmp(flash + 0xBFF00, record, 112)); }
#include "../../../firmware/src/ota.c"

static uint32_t staged_whole(void)
{
    const uint8_t *h = flash + OTA_AREA;
    uint32_t len = ota_rd32(h + 8) - 32u;
    return ota_crc16(h + 2, 30, 0) == ota_rd16(h) && len <= OTA_AREA_LEN - 0x200u && ota_crc16(h + 0x40, len - 32u, 0) == ota_rd16(h + 0x22);
}

static void build(void)
{
    uint8_t *h = package;
    uint32_t entries = 1u + next() % 3u, official = 0, body = 64u + (next() | next() << 8) % 0x5000u, sloppy = next();
    memset(package, 0, sizeof package);
    for (uint32_t i = 0; i < sizeof package; i++) package[i] = (uint8_t)(i * 7u);
    memset(h, 0, 0x400);
    ota_wr16(h + 8, sloppy & 1u ? next() : entries);
    for (uint32_t i = 0; i < entries; i++) {
        uint8_t *e = h + 0x40 + i * 0x50u;
        uint32_t kind = i == 0 ? 0u : i == 1 ? 100u : 50u;
        ota_wr16(e, kind);
        ota_wr32(e + 8, i ? 0x600u : 0x400u);
        ota_wr32(e + 12, i ? body + 0x40u : 0x9D000u);
        if (sloppy & 2u) for (uint32_t k = 0; k < 6u; k++) e[next() % 0x50u] = next();
    }
    uint8_t *l = package + 0x600;
    memset(l, 0, 0x400);
    ota_wr32(l + 4, 0x20u);
    ota_wr32(l + 8, body + 0x20u);
    l[12] = 0x41;
    memcpy(l + 16, "usb_hid_ota.bin", 16);
    uint8_t *inner = l + 0x20;
    ota_wr32(inner + 4, next() * 512u);
    ota_wr32(inner + 8, 0x01C0A800u);
    memcpy(l + 0x48 + next() % 64u, "FELUCCA-LOADER-1", 16);
    if (sloppy & 4u) for (uint32_t k = 0; k < 6u; k++) l[next()] = next();
    ota_wr16(inner + 2, ota_crc16(inner + 32, body < 0x7000u - 0x640u ? body : 0, 0));
    ota_wr16(inner, ota_crc16(inner + 2, 30, 0));
    uint32_t len = ota_rd32(l + 8);
    if (len > 0x7000u) len = 0x7000u;
    ota_wr16(l + 2, ota_crc16(l + 0x20, len, 0));
    ota_wr16(l, ota_crc16(l + 2, 30, 0));
    uint32_t n = ota_rd16(h + 8);
    if (n > 11u) n = 11u;
    for (uint32_t i = 0; i < n; i++) ota_jl_enc(h + 0x40 + i * 0x50u, 0x50);
    ota_wr16(h + 2, ota_crc16(h + 0x40, n * 0x50u, 0));
    ota_wr16(h, ota_crc16(h + 2, 0x3E, 0));
    ota_jl_enc(h, 0x40);
    (void)official;
}

int LLVMFuzzerTestOneInput(const uint8_t *in, size_t size)
{
    if (size < 8) return 0;
    data = in; left = size;
    for (uint32_t i = 0; i < sizeof flash; i++) flash[i] = (uint8_t)(i >> 8 ^ i);
    memset(flash + 0xBB000, 0xFF, 0x5000);
    wire_full = commits = changes = idles = clock_ms = 0;
    uint8_t how = next();
    if (how & 1u) { wire_n = 0; while (wire_n < 640u && left) wire[wire_n++] = next() & 127u; wire_full = 1; ota_service(); return 0; }
    build();
    memcpy(kept, flash, sizeof kept);
    int result = ota_session();
    session++;
    MUST("ends in time", clock_ms < 1200000u);
    MUST("the rest of the chip is as it was", !memcmp(flash, kept, 0xBB000) && !memcmp(flash + 0xC0000, kept + 0xC0000, 0x40000));
    if (result) for (uint32_t i = 0xBB000; i < 0xC0000; i++) if (!commits) MUST("a refusal leaves nothing behind", flash[i] == 0xFF);
    return 0;
}

__attribute__((destructor)) static void said(void) { printf("sessions %u, last one: %u flash changes, %u commits\n", session, changes, commits); }

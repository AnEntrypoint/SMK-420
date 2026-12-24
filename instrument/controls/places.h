/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#pragma once
#include <stdint.h>
#include "memory.h"

enum { PLACES_FROM = 0xEB000, PLACE_SECTORS = 9, SECTOR_BYTES = 4096, SECTOR_HEAD = 32, SECTOR_ROOM = SECTOR_BYTES - SECTOR_HEAD, PAGE_BYTES = 256, PLACES = 8, PLACE_START = 0, PLACE_LAST = 6, PLACE_PAIRING = 7, NO_SECTOR = 255, PLACE_LAYOUT = 3 };
enum { HOLDS_NOTHING, HOLDS_SOUND, HOLDS_KIT, HOLDS_LOOPS, HOLDS_SET, HOLDS_START, HOLDS_PAIRING, HOLDS };
#define PLACE_MAGIC 0x37334B53u

typedef struct {
    void *self;
    int (*read)(void *self, uint32_t from, void *to, uint32_t n);
    int (*erase)(void *self, uint32_t sector);
    int (*write)(void *self, uint32_t to, const void *from, uint32_t n);
    int (*rest)(void *self);
} flash_t;
typedef struct { uint32_t magic, serial, check; uint16_t length; uint8_t place, holds, part, parts, layout, tells[4], spare[5]; uint32_t head_check; } sector_head_t;
_Static_assert(sizeof(sector_head_t) == SECTOR_HEAD, "the head fills its room");
typedef struct { uint8_t holds, parts, tells[4], sector[PLACE_SECTORS]; uint16_t length[PLACE_SECTORS]; uint32_t serial; } place_t;
_Static_assert(PLACES_FROM + PLACE_SECTORS * SECTOR_BYTES == 0xF4000, "up to the maker's resources and no further");
typedef struct { place_t place[PLACES]; uint32_t newest; uint8_t last; } places_t;
typedef struct {
    const flash_t *flash;
    uint32_t bytes;
    sector_head_t head;
    uint16_t at;
    uint8_t sector[PLACE_SECTORS], frees, parts, failed;
    uint8_t first[PAGE_BYTES], page[PAGE_BYTES];
} writer_t;
typedef struct { const flash_t *flash; const place_t *place; uint16_t at; uint8_t part, have, used, over, some[64]; } reader_t;

static uint32_t check_of(uint32_t check, const void *what, uint32_t n)
{
    static const uint32_t NIBBLE[16] = {0x00000000, 0x1DB71064, 0x3B6E20C8, 0x26D930AC, 0x76DC4190, 0x6B6B51F4, 0x4DB26158, 0x5005713C, 0xEDB88320, 0xF00F9344, 0xD6D6A3E8, 0xCB61B38C, 0x9B64C2B0, 0x86D3D2D4, 0xA00AE278, 0xBDBDF21C};
    const uint8_t *b = what;
    check = ~check;
    while (n--) {
        check ^= *b++;
        check = check >> 4 ^ NIBBLE[check & 15u];
        check = check >> 4 ^ NIBBLE[check & 15u];
    }
    return ~check;
}

static uint32_t sector_at(uint32_t sector) { return PLACES_FROM + sector * SECTOR_BYTES; }

static int sector_good(const flash_t *f, uint32_t sector, sector_head_t *h)
{
    uint8_t some[64];
    if (f->read(f->self, sector_at(sector), h, sizeof *h)) return 0;
    if (h->magic != PLACE_MAGIC || h->head_check != check_of(0, h, sizeof *h - 4u) || h->layout != PLACE_LAYOUT) return 0;
    if (h->place >= PLACES || !h->holds || h->holds >= HOLDS || !h->parts || h->parts > PLACE_SECTORS || h->part >= h->parts || h->length > SECTOR_ROOM) return 0;
    uint32_t check = 0;
    for (uint32_t at = 0; at < h->length; at += sizeof some) {
        uint32_t n = h->length - at < sizeof some ? h->length - at : sizeof some;
        if (f->read(f->self, sector_at(sector) + SECTOR_HEAD + at, some, n)) return 0;
        check = check_of(check, some, n);
    }
    return check == h->check;
}

static void places_find(places_t *p, const flash_t *f)
{
    sector_head_t head[PLACE_SECTORS];
    uint32_t good = 0;
    memset(p, 0, sizeof *p);
    p->last = PLACE_SECTORS - 1u;
    for (uint32_t s = 0; s < PLACE_SECTORS; s++) {
        if (!sector_good(f, s, &head[s])) continue;
        good |= 1u << s;
        if (head[s].serial > p->newest) { p->newest = head[s].serial; p->last = (uint8_t)s; }
    }
    for (uint32_t s = 0; s < PLACE_SECTORS; s++) {
        if (!(good >> s & 1u) || head[s].part) continue;
        place_t found = {.holds = head[s].holds, .parts = head[s].parts, .serial = head[s].serial};
        uint32_t parts = 0;
        memcpy(found.tells, head[s].tells, sizeof found.tells);
        for (uint32_t o = 0; o < PLACE_SECTORS; o++) {
            if (!(good >> o & 1u) || head[o].serial != head[s].serial || head[o].place != head[s].place || head[o].parts != head[s].parts) continue;
            found.sector[head[o].part] = (uint8_t)o;
            found.length[head[o].part] = head[o].length;
            parts |= 1u << head[o].part;
        }
        place_t *there = &p->place[head[s].place];
        if (parts == (1u << head[s].parts) - 1u && (!there->holds || found.serial > there->serial)) *there = found;
    }
}

static uint32_t places_free(const places_t *p, uint8_t sector[PLACE_SECTORS])
{
    uint32_t taken = 0, frees = 0;
    for (uint32_t n = 0; n < PLACES; n++) for (uint32_t s = 0; p->place[n].holds && s < p->place[n].parts; s++) taken |= 1u << p->place[n].sector[s];
    for (uint32_t s = 1; s <= PLACE_SECTORS; s++) { uint32_t at = (p->last + s) % PLACE_SECTORS; if (!(taken >> at & 1u)) sector[frees++] = (uint8_t)at; }
    return frees;
}

static int written(const flash_t *f, uint32_t to, const void *from, uint32_t n)
{
    uint8_t back[64];
    if (f->write(f->self, to, from, n)) return 0;
    for (uint32_t at = 0; at < n; at += sizeof back) {
        uint32_t some = n - at < sizeof back ? n - at : sizeof back;
        if (f->read(f->self, to + at, back, some)) return 0;
        for (uint32_t b = 0; b < some; b++) if (back[b] != ((const uint8_t *)from)[at + b]) return 0;
    }
    f->rest(f->self);
    return 1;
}

static void writer_page(writer_t *w)
{
    uint32_t from = (w->at - 1u) / PAGE_BYTES * PAGE_BYTES;
    if (from && !w->failed && !written(w->flash, sector_at(w->sector[w->head.part]) + from, w->page, w->at - from)) w->failed = 1;
}

static void writer_seals(writer_t *w)
{
    if (w->at % PAGE_BYTES) writer_page(w);
    if (w->failed) return;
    w->head.length = (uint16_t)(w->at - SECTOR_HEAD);
    w->head.head_check = check_of(0, &w->head, sizeof w->head - 4u);
    memcpy(w->first, &w->head, sizeof w->head);
    if (!written(w->flash, sector_at(w->sector[w->head.part]), w->first, w->at < PAGE_BYTES ? w->at : PAGE_BYTES)) w->failed = 1;
    w->head.part++;
    w->at = 0;
}

static void writer_byte(writer_t *w, uint32_t value)
{
    w->bytes++;
    if (!w->flash || w->failed) return;
    if (!w->at) {
        if (w->head.part >= w->head.parts || w->flash->erase(w->flash->self, sector_at(w->sector[w->head.part]))) { w->failed = 1; return; }
        w->flash->rest(w->flash->self);
        w->at = SECTOR_HEAD;
        w->head.check = 0;
    }
    uint8_t byte = (uint8_t)value;
    (w->at < PAGE_BYTES ? w->first : w->page)[w->at % PAGE_BYTES] = byte;
    w->head.check = check_of(w->head.check, &byte, 1);
    w->at++;
    if (w->at % PAGE_BYTES == 0u) writer_page(w);
    if (w->at == SECTOR_BYTES) writer_seals(w);
}

typedef void (*says_t)(void *self, writer_t *w);
enum { PUT_DONE, PUT_FULL, PUT_FAILED };

static uint32_t places_want(const places_t *p, writer_t *w, uint32_t place, says_t say, void *self)
{
    memset(w, 0, sizeof *w);
    say(self, w);
    uint32_t parts = (w->bytes + SECTOR_ROOM - 1u) / SECTOR_ROOM, spare = place == PLACE_PAIRING ? 0u : p->place[PLACE_PAIRING].holds ? 1u : 2u, old = p->place[place].holds ? p->place[place].parts : 0u;
    memset(w, 0, sizeof *w);
    w->frees = (uint8_t)places_free(p, w->sector);
    w->parts = (uint8_t)(parts > 255u ? 255u : parts);
    return w->parts + (spare > old ? spare - old : 0u);
}

static uint32_t places_put(places_t *p, const flash_t *f, writer_t *w, uint32_t place, uint32_t holds, const uint8_t tells[4], says_t say, void *self)
{
    uint32_t wants = places_want(p, w, place, say, self), parts = w->parts;
    if (!parts || wants > w->frees) return PUT_FULL;
    w->head = (sector_head_t){.magic = PLACE_MAGIC, .serial = p->newest + 1u, .place = (uint8_t)place, .holds = (uint8_t)holds, .parts = (uint8_t)parts, .layout = PLACE_LAYOUT};
    memcpy(w->head.tells, tells, sizeof w->head.tells);
    w->flash = f;
    say(self, w);
    if (w->at) writer_seals(w);
    uint32_t serial = p->newest + 1u;
    places_find(p, f);
    return !w->failed && p->place[place].serial == serial && p->place[place].holds == holds ? PUT_DONE : PUT_FAILED;
}

static uint32_t places_empty(places_t *p, const flash_t *f, uint32_t place)
{
    int failed = 0;
    for (uint32_t left = PLACE_SECTORS; left; left--) {
        uint32_t oldest = 0, at = NO_SECTOR;
        for (uint32_t s = 0; s < PLACE_SECTORS; s++) {
            sector_head_t h;
            if (sector_good(f, s, &h) && h.place == place && (at == NO_SECTOR || h.serial < oldest)) { oldest = h.serial; at = s; }
        }
        if (at == NO_SECTOR) break;
        failed |= f->erase(f->self, sector_at(at));
        f->rest(f->self);
    }
    places_find(p, f);
    return failed || p->place[place].holds ? PUT_FAILED : PUT_DONE;
}

static void reader_start(reader_t *r, const flash_t *f, const place_t *place) { *r = (reader_t){.flash = f, .place = place}; }

static uint32_t reader_byte(reader_t *r)
{
    if (r->used == r->have) {
        const place_t *p = r->place;
        while (!r->over && r->at >= p->length[r->part]) { r->at = 0; if (++r->part >= p->parts) r->over = 1; }
        if (r->over) return 0;
        uint32_t left = (uint32_t)p->length[r->part] - r->at;
        r->have = (uint8_t)(left < sizeof r->some ? left : sizeof r->some);
        r->used = 0;
        if (r->flash->read(r->flash->self, sector_at(p->sector[r->part]) + SECTOR_HEAD + r->at, r->some, r->have)) { r->over = 1; r->have = 0; return 0; }
        r->at = (uint16_t)(r->at + r->have);
    }
    return r->some[r->used++];
}

#pragma once
#include <setjmp.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define RAMFN
#define RAMINL static inline
#define FL_FAR(fn) (&fn)
#include "fm1_flash_map.h"

enum { CHIP_BYTES = 1 << 20, CHIP_SECTORS = CHIP_BYTES / 4096, HEAD_BYTES = 32, CUT_NOTHING = 0, CUT_DONE, CUT_FRONT, CUT_BACK, CUT_BITS, CUT_NEARLY, CUT_WAYS, ONE_TOO_MANY = CUT_WAYS, BAD_WAYS };
typedef struct { uint32_t sfc_con, spi_con; } fl_saved_t;
static struct { uint8_t mem[CHIP_BYTES], page[256], command; uint32_t cs, count, address, wel, busy, clock, acts, cut_at, cut_way, power_stays, last_bytes, last_from, deaf_from, slow, wants_write, erases[CHIP_SECTORS]; } chip;
static jmp_buf power_lost;
static uint32_t seed = 11;
static uint32_t chance(uint32_t most) { seed = seed * 1664525u + 1013904223u; return (seed >> 8) % most; }

static uint8_t part_done(uint8_t was, uint8_t wanted, uint32_t at, uint32_t n, uint32_t edge, uint32_t left_bit)
{
    uint8_t moving = was ^ wanted;
    switch (chip.cut_way) {
    case CUT_NOTHING: return was;
    case CUT_DONE: return wanted;
    case CUT_FRONT: return at < edge ? wanted : was;
    case CUT_BACK: return at >= edge ? wanted : was;
    case CUT_BITS: return (uint8_t)(was ^ (moving & chance(256)));
    case ONE_TOO_MANY: return at == left_bit / 8u % n ? (uint8_t)(wanted & ~(1u << left_bit % 8u)) : wanted;
    default: return at == left_bit / 8u % n ? (uint8_t)(was ^ (moving & ~(1u << left_bit % 8u))) : wanted;
    }
}
static void chip_acts(uint32_t from, uint32_t n, int erases)
{
    int cut = ++chip.acts == chip.cut_at;
    uint32_t edge = chance(n + 1u), left_bit = chance(n * 8u);
    chip.last_bytes = erases ? 4096u : n;
    chip.last_from = from;
    if (erases) chip.erases[from / 4096u]++;
    for (uint32_t i = 0; i < n; i++) {
        uint8_t *there = &chip.mem[from + i], wanted = erases ? 0xFFu : (uint8_t)(*there & chip.page[i]);
        *there = cut ? part_done(*there, wanted, i, n, edge, left_bit) : wanted;
    }
    chip.wel = 0;
    chip.busy = chip.slow && erases ? 600000u : 2u;
    if (cut && !chip.power_stays) longjmp(power_lost, 1);
}
static int fl_enter(fl_saved_t *s) { (void)s; return 0; }
static void fl_exit(const fl_saved_t *s) { (void)s; if (chip.busy) abort(); }
static void fl_cs(int high)
{
    if (!high) { chip.cs = 1; chip.count = 0; chip.command = 0; return; }
    if (chip.cs && chip.command == 0x20u && chip.wel && chip.count == 4u) chip_acts(chip.address & 0xFF000u, 4096, 1);
    if (chip.cs && chip.command == 0x02u && chip.wel && chip.count > 4u) {
        if ((chip.address & 0xFFu) + chip.count - 4u > 256u) abort();
        chip_acts(chip.address & 0xFFFFFu, chip.count - 4u, 0);
    }
    chip.cs = 0;
}
static void fl_tx(uint8_t b)
{
    if (!chip.count) { chip.command = b; chip.address = 0; if (b == 0x06u && !(chip.deaf_from && ++chip.wants_write >= chip.deaf_from)) chip.wel = 1; }
    else if (chip.count < 4u) chip.address = chip.address << 8 | b;
    else if (chip.command == 0x02u) chip.page[(chip.count - 4u) % 256u] = b;
    chip.count++;
}
static void fl_addr(uint32_t a) { fl_tx((uint8_t)(a >> 16)); fl_tx((uint8_t)(a >> 8)); fl_tx((uint8_t)a); }
static uint8_t fl_rdsr(uint8_t command) { (void)command; if (chip.busy) { chip.busy--; return 1; } return (uint8_t)(chip.wel << 1); }
static void fl_wren(void) { fl_cs(0); fl_tx(0x06); fl_cs(1); }
static void fl_inval(uint32_t from, uint32_t n) { (void)from; (void)n; }
static uint32_t irq_save(void) { return 0; }
static void irq_restore(uint32_t f) { (void)f; }
static const uint8_t *fm1_xip_ptr(uint32_t from) { return &chip.mem[from]; }
#define T4_CNT (chip.clock += 24u)

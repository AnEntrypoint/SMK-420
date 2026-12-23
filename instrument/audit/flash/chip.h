#include <assert.h>
#include <stdint.h>
#define BOARD_SMK37 1
#define RAMFN
#define RAMINL static inline
#define FL_FAR(fn) (&fn)
#ifdef FOR_LOADER
#define FL_RANGE_OK(off, n) FL_LDR_RANGE_OK(off, n)
#endif
#include "fm1_flash_map.h"
#include "bounds.h"

typedef struct { uint32_t sfc_con, spi_con; } fl_saved_t;
uint32_t any_word(void);
static struct { uint32_t cs, count, address, wel, busy, cache, page_start; uint8_t command; } chip = {.cache = 1};

static void allowed(uint32_t at)
{
    at &= 0xFFFFFu;
    assert(at >= WINDOW_LOW && at < WINDOW_HIGH);
    assert(at >= 0x4000u);
    assert(at < 0xC0000u || at >= 0xEB000u);
    assert(at < 0xF4000u);
}
static int fl_enter(fl_saved_t *s)
{
    (void)s;
    if (any_word() & 1u) return -1;
    chip.cache = 0;
    return 0;
}
static void fl_exit(const fl_saved_t *s)
{
    (void)s;
    assert(chip.busy == 0);
    chip.cache = 1;
}
static void fl_cs(int high)
{
    if (!high) { chip.cs = 1; chip.count = 0; return; }
    if (chip.cs && chip.command == 0x20u) {
        assert(chip.wel && chip.count == 4u && !(chip.address & 0xFFFu));
        allowed(chip.address);
        allowed(chip.address + 0xFFFu);
        chip.busy = 1u + (any_word() & 1u);
        chip.wel = 0;
    }
    if (chip.cs && chip.command == 0x02u) {
        assert(chip.wel && chip.count > 4u);
        chip.busy = 1u + (any_word() & 1u);
        chip.wel = 0;
    }
    chip.cs = 0;
    chip.command = 0;
}
static void fl_tx(uint8_t b)
{
    assert(!chip.cache);
    if (chip.count == 0) chip.command = b;
    else if (chip.count < 4u) chip.address = (chip.address << 8 | b) & 0xFFFFFFu;
    else if (chip.command == 0x02u) {
        uint32_t at = chip.address + (chip.count - 4u);
        assert(at >> 8 == chip.address >> 8);
        allowed(at);
    }
    chip.count++;
}
static void fl_addr(uint32_t a) { fl_tx((uint8_t)(a >> 16)); fl_tx((uint8_t)(a >> 8)); fl_tx((uint8_t)a); }
static uint8_t fl_rdsr(uint8_t command)
{
    (void)command;
    if (chip.busy) { chip.busy--; return (uint8_t)(1u | chip.wel << 1); }
    return (uint8_t)(chip.wel << 1);
}
static void fl_wren(void) { chip.wel = any_word() & 1u; }
static void fl_inval(uint32_t off, uint32_t n) { (void)off; (void)n; assert(!chip.cache); }
static uint32_t irq_save(void) { return 0; }
static void irq_restore(uint32_t f) { (void)f; }
static void audio_silence(void) {}
#define T4_CNT any_word()

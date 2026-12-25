#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#pragma GCC diagnostic ignored "-Wint-to-pointer-cast"
#define __attribute__(x)
#include INPUT
#undef __attribute__
static uint32_t r = 77;
static uint32_t rnd(uint32_t n) { r ^= r << 13; r ^= r >> 17; r ^= r << 5; return r % n; }
#ifdef OLD
static void column(uint32_t c, uint32_t rows) { fm1_in.raw[c] = (uint8_t)rows; }
static void contacts(uint32_t now) { smk__keys(now); smk__buttons(); }
#else
static void column(uint32_t c, uint32_t rows) { smk__column(c, rows); }
static void contacts(uint32_t now) { smk__contacts(now); }
#endif
int main(void)
{
    static uint8_t held[16];
    uint64_t h = 1469598103934665603ull;
    uint32_t events = 0, quiet = 0;
    smk_trim_defaults();
    for (uint32_t f = 0; f < 4000000u; f++) {
        uint32_t busy = f / 700u % 3u;
        for (uint32_t c = 0; c < 16u; c++) {
            if (busy == 0 && !rnd(12)) held[c] ^= (uint8_t)(1u << rnd(7));
            if (busy == 1 && !rnd(300)) held[c] ^= (uint8_t)(1u << rnd(7));
            uint32_t rows = held[c];
            if (busy == 0 && !rnd(20)) rows ^= 1u << rnd(7);
            column(c, rows);
        }
        if (!rnd(200)) fm1_in.remote ^= 1u << rnd(18);
        if (!rnd(200)) fm1_in.remote_tap |= 1u << rnd(18);
        if (!rnd(40)) fm1_in.remote = 0;
        contacts(f * 38400u);
        uint32_t seen[8] = {fm1_in.notes, fm1_in.buttons, fm1_in.pressed, fm1_in.released, (uint32_t)fm1_in.keys, (uint32_t)(fm1_in.keys >> 32), fm1_in.notes_retrig, fm1_in.remote_tap};
        events += (fm1_in.pressed | fm1_in.released | fm1_in.notes_pressed) != 0;
        quiet += !(fm1_in.pressed | fm1_in.released | fm1_in.notes_pressed);
        if (!rnd(3)) { fm1_in.pressed = fm1_in.released = fm1_in.notes_pressed = fm1_in.notes_retrig = 0; smk_extq_r = smk_extq_w; }
        const uint8_t *all[] = {(const uint8_t *)seen, (const uint8_t *)fm1_in.key_vel, (const uint8_t *)fm1_in.ks_stab, (const uint8_t *)fm1_in.ks_rel, (const uint8_t *)fm1_in.ks_t1, (const uint8_t *)smk_extq};
        const size_t long_[] = {sizeof seen, sizeof fm1_in.key_vel, sizeof fm1_in.ks_stab, sizeof fm1_in.ks_rel, sizeof fm1_in.ks_t1, sizeof smk_extq};
        for (uint32_t a = 0; a < 6; a++) for (size_t i = 0; i < long_[a]; i++) h = (h ^ all[a][i]) * 1099511628211ull;
        if (f % 500000u == 499999u) printf("%u %016llx events %u quiet %u\n", f, (unsigned long long)h, events, quiet);
    }
    return 0;
}

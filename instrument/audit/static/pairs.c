#include <string.h>
#include <stddef.h>
static void *heard_set(void *, int, size_t); static void *heard_copy(void *, const void *, size_t);
#define memset heard_set
#define memcpy heard_copy
#define memmove heard_copy
#define __builtin_memset heard_set
#define __builtin_memcpy heard_copy
#define __builtin_memmove heard_copy
TESTHEAD
#undef memset
#undef memcpy
#undef memmove
#undef __builtin_memset
#undef __builtin_memcpy
#undef __builtin_memmove
static uint32_t crowds, crowds_seen;
#ifdef CROWDS
static __attribute__((no_sanitize("thread"))) void crowd(snd_rig_t *r, uint32_t block)
{
    snd_rig_crowd(r);
    if (block >> 5 & 1u) for (uint32_t t = 0; t < SND_KINDS; t++) r->part[t].crowded = 0;
    crowds++;
    crowds_seen += r->part[SND_PAD].crowded || r->part[SND_STAB].crowded || r->part[SND_LEAD].crowded;
}
#define CROWD(r, block) crowd(r, block)
#else
#define CROWD(r, block) ((void)(r))
#endif
enum { ROOM = sizeof(snd_rig_t) + TAPE + sizeof room[0] + 65536 };
uint8_t *wrote[SND_JOBS], *read_[SND_JOBS];
volatile int now = -1; unsigned long beyond, heard; const void *beyond_at;
extern char __data_start, _end;
static __attribute__((no_sanitize("thread"))) long spot(const void *p)
{
    uintptr_t a = (uintptr_t)p, r = (uintptr_t)&rig[0], t = (uintptr_t)&tape[0], m = (uintptr_t)&room[0];
    if (a - r < sizeof(snd_rig_t)) return (long)(a - r);
    if (a - t < TAPE) return (long)(sizeof(snd_rig_t) + a - t);
    if (a - m < sizeof room[0]) return (long)(sizeof(snd_rig_t) + TAPE + a - m);
    if (a >= (uintptr_t)&__data_start && a < (uintptr_t)&_end) return -2;
    return -1;
}
static __attribute__((no_sanitize("thread"))) void touch(const void *p, size_t n, int writes)
{
    if (now < 0) return;
    heard++;
    long s = spot(p);
    if (s == -2 && writes) { beyond++; beyond_at = p; }
    if (s < 0) return;
    for (size_t i = 0; i < n; i++) (writes ? wrote : read_)[now][s + (long)i] = 1;
}
static __attribute__((no_sanitize("thread"))) void *heard_set(void *a, int v, size_t n) { touch(a, n, 1); return memset(a, v, n); }
static __attribute__((no_sanitize("thread"))) void *heard_copy(void *a, const void *b, size_t n) { touch(b, n, 0); touch(a, n, 1); return memmove(a, b, n); }
#define QUIET __attribute__((no_sanitize("thread")))
#define HOOK(n) QUIET void __tsan_read##n(void *p) { touch(p, n, 0); } QUIET void __tsan_write##n(void *p) { touch(p, n, 1); } QUIET void __tsan_unaligned_read##n(void *p) { touch(p, n, 0); } QUIET void __tsan_unaligned_write##n(void *p) { touch(p, n, 1); } QUIET void __tsan_volatile_read##n(void *p) { touch(p, n, 0); } QUIET void __tsan_volatile_write##n(void *p) { touch(p, n, 1); }
HOOK(1) HOOK(2) HOOK(4) HOOK(8) HOOK(16)
QUIET void __tsan_read_range(void *p, unsigned long n) { touch(p, n, 0); }
QUIET void __tsan_write_range(void *p, unsigned long n) { touch(p, n, 1); }
QUIET void __tsan_init(void) {}
static uint32_t before[SND_JOBS];
#if __has_include("shapes.h")
static uint32_t opened[SND_SHAPED], struck[SND_SHAPED];
QUIET static void shape(snd_rig_t *r, uint32_t block)
{
    uint32_t luck = block * 48271u + 11u;
    for (uint32_t i = 0; i < 6; i++) {
        luck = luck * 1664525u + 1013904223u;
        uint32_t loop = (luck >> 20) % SND_SHAPED, kind = (luck >> 8) % SND_KINDS, note = 36u + (luck >> 12) % 48u;
        if (loop < SND_SHAPED_LOOPS) {
            snd_rig_hit_from(r, (luck >> 4) % SND_DRUMS, 40u + (luck >> 16) % 80u, SND_LOOPS + loop);
            if (i & 1u) snd_part_on_from(&r->part[kind], note, 100, SND_LOOPS + loop);
            else snd_part_off_from(&r->part[kind], note, SND_LOOPS + loop);
        }
        if (block > 300 && i < 2) snd_rig_shape(r, loop, (luck >> 9) % SND_SHAPES, luck >> 28 ? (int32_t)(luck >> 10 & 16383u) : 0);
    }
    if (block % 150 == 0) for (uint32_t l = 0; l < SND_SHAPED; l++) for (uint32_t k = 0; k < SND_SHAPES; k++) snd_rig_shape(r, l, k, (int32_t)(1500u + (l * 977u + k * 1811u + block * 7u) % 14000u));
    if (block % 97 == 96) snd_rig_shape_hand(r, SND_SHAPED_LOOPS + block % 5u, block / 97u % SND_SHAPED_LOOPS, block * 7u % SND_SHAPE_ROUND);
    for (uint32_t l = 0; l < SND_SHAPED; l++) {
        float ticks = l & 1u ? 2.8f : 1.4f, length = l < SND_SHAPED_LOOPS ? (float)(SND_SHAPE_BAR << l % 3u) : (float)SND_SHAPE_ROUND;
        snd_rig_shape_step(r, l, __builtin_fmodf((float)block * ticks * 9.0f, length), length, ticks);
        opened[l] |= r->shapes.open[l];
    }
}
QUIET static void shaped(void)
{
    for (uint32_t l = 0; l < SND_SHAPED; l++) for (uint32_t j = 0; j < SND_JOBS; j++) if (rig[0].shapes.gain[l] < 1.0f && read_[j][offsetof(snd_rig_t, shapes.gain) + l * sizeof(float)]) { struck[l]++; break; }
}
QUIET static int unshaped(void)
{
    uint32_t few = ~0u, poor = 0;
    for (uint32_t l = 0; l < SND_SHAPED; l++) { poor += opened[l] != (1u << SND_SHAPES) - 1u; if (struck[l] < few) few = struck[l]; }
    printf("volume effects: %u slots of %u without all %u open at some time, the least heard slot was below full gain and read by a piece in %u blocks\n", poor, SND_SHAPED, SND_SHAPES, few);
    return poor || !few;
}
#define SHAPES IN(shapes)
#else
static void shape(snd_rig_t *r, uint32_t block) { (void)r; (void)block; }
static void shaped(void) {}
static int unshaped(void) { return 0; }
#define SHAPES
#endif
QUIET static const char *where(uint32_t s)
{
    static char text[80];
#define IN(field) if (s >= offsetof(snd_rig_t, field) && s < offsetof(snd_rig_t, field) + sizeof ((snd_rig_t *)0)->field) { snprintf(text, sizeof text, #field "+%u", (unsigned)(s - offsetof(snd_rig_t, field))); return text; }
    IN(bench) IN(drums.group) IN(drums.used) IN(drums) IN(part) SHAPES
    if (s >= sizeof(snd_rig_t) + TAPE) return "reverb words";
    if (s >= sizeof(snd_rig_t)) return "tape";
    snprintf(text, sizeof text, "rig+%u", s); return text;
}
static __attribute__((noinline)) void one(uint32_t job, uint32_t core) { snd_job_run(&rig[0], job, core); }
QUIET static uint32_t orders(void)
{
    for (uint32_t done = 0, again = 1; again;) { again = 0; for (uint32_t j = 0; j < SND_JOBS; j++) if (!(done >> j & 1u)) { uint32_t all = SND_JOB_ALL & ~(1u << j), need = 0; for (uint32_t k = 0; k < SND_JOBS; k++) if (k != j && !(SND_JOB_FREE >> j & 1u) && snd_jobs_pick(~(1u << j) & SND_JOB_ALL, all & ~(1u << k), 0) != j) need |= 1u << k; before[j] = need; } done = SND_JOB_ALL; }
    for (uint32_t n = 0; n < SND_JOBS; n++) for (uint32_t j = 0; j < SND_JOBS; j++) for (uint32_t k = 0; k < SND_JOBS; k++) if (before[j] >> k & 1u) before[j] |= before[k];
    uint32_t edges = 0; for (uint32_t j = 0; j < SND_JOBS; j++) edges += (uint32_t)__builtin_popcount(before[j]);
    return edges;
}
#ifndef REPAIRS
QUIET int main(void)
{
    for (uint32_t j = 0; j < SND_JOBS; j++) { wrote[j] = calloc(1, ROOM); read_[j] = calloc(1, ROOM); }
    uint32_t edges = orders();
    sends_on = 1; start(&rig[0], 0, 9000);
    unsigned long pairs[2] = {0, 0}, clash[2] = {0, 0}, ran_jobs = 0; uint32_t luck = 5; static uint8_t told[SND_JOBS][SND_JOBS]; static uint8_t both_cores[ROOM];
    for (uint32_t block = 0; block < 1500; block++) {
        events(&rig[0], block);
        shape(&rig[0], block);
        CROWD(&rig[0], block);
        uint32_t core[SND_JOBS], claimed = 0, done = 0, side = rig[0].front & 1u;
        for (uint32_t j = 0; j < SND_JOBS; j++) { memset(wrote[j], 0, ROOM); memset(read_[j], 0, ROOM); }
        while (claimed != SND_JOB_ALL) {
            luck = luck * 1664525u + 1013904223u;
            uint32_t skip = luck >> 8 & SND_JOB_ALL, job = snd_jobs_pick(claimed | skip, done, 0);
            if (job >= SND_JOBS) job = snd_jobs_pick(claimed, done, 0);
            core[job] = luck >> 4 & 1u;
            now = (int)job; __asm__ volatile("" ::: "memory"); one(job, core[job]); __asm__ volatile("" ::: "memory"); now = -1; ran_jobs++;
            claimed |= 1u << job; done |= 1u << job;
        }
        for (uint32_t a = 0; a < SND_JOBS; a++) for (uint32_t b = a + 1; b < SND_JOBS; b++) {
            if (core[a] == core[b] || before[a] >> b & 1u || before[b] >> a & 1u) continue;
            pairs[side]++;
            for (uint32_t s = 0; s < ROOM; s += 8) if (*(uint64_t *)(wrote[a] + s) | *(uint64_t *)(wrote[b] + s)) for (uint32_t i = s; i < s + 8; i++) if ((wrote[a][i] && (wrote[b][i] || read_[b][i])) || (wrote[b][i] && read_[a][i])) {
                clash[side]++;
                if (!told[a][b]) { told[a][b] = 1; printf("  position %u: pieces %u and %u meet at %s (%s)\n", side, a, b, where(i), wrote[a][i] && wrote[b][i] ? "both write" : "one writes, one reads"); }
                break;
            }
        }
        shaped();
#ifndef UNCLOSED
        float left[SND_BLOCK], right[SND_BLOCK];
        snd_rig_mix_apart(&rig[0], left, right, SND_BLOCK);
#endif
    }
    printf("%lu pieces run, %u orders between pieces, %lu writes to a global\n", ran_jobs, edges, beyond);
    for (uint32_t s = 0; s < 2; s++) printf("position %u: %lu pairs that may run side by side, %lu byte clashes\n", s, pairs[s], clash[s]);
    if (!pairs[0] || !pairs[1]) { printf("a buffer position was never checked\n"); return 4; }
    printf("%u times healed\n", rig[0].healed);
    printf("snd_rig_crowd ran %u times, crowded in %u of them\n", crowds, crowds_seen);
    if (crowds && (!crowds_seen || crowds_seen == crowds)) { printf("only one of the two ways was run\n"); return 5; }
    if (unshaped()) return 3;
    if (!heard) { printf("nothing was heard\n"); return 2; }
    return clash[0] || clash[1] || beyond;
}
#endif

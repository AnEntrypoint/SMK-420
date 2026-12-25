#include "../../sound/fast.h"
void sum_each(float *to, const float *from, uint32_t n) { SND_EACH(i, n, SND_FOUR) to[i] += from[i]; }
void sum_two(float *to, const float *from, uint32_t n) { SND_EACH(i, n, SND_TWO) to[i] += from[i]; }
void sum_const(float *to, const float *from) { SND_FOUR for (uint32_t i = 0; i < SND_BLOCK; i++) to[i] += from[i]; }
#define COP2(i, at, step, unit) SND_FULL for (uint32_t i##_c = 0, i = (at); i##_c < (unit); i##_c++, i = (at) + i##_c * (step))
#define EACH2(i, n, how) SND_ONCE for (uint32_t i##_bound = SND_BOUND(n), i##_at = 0; i##_at < i##_bound && i##_at < SND_BLOCK; i##_at += SND_UNIT_##how) COP2(i, i##_at, 1u, SND_UNIT_##how)
void sum_other(float *to, const float *from, uint32_t n) { EACH2(i, n, SND_FOUR) to[i] += from[i]; }
#define EACH3(i, n, how) for (uint32_t i##_bound = SND_BOUND(n), i##_at = 0; i##_at < i##_bound && i##_at < SND_BLOCK; i##_at += SND_UNIT_##how) SND_COPIES(i, i##_at, 1u, SND_UNIT_##how)
void sum_noonce(float *to, const float *from, uint32_t n) { EACH3(i, n, SND_FOUR) to[i] += from[i]; }

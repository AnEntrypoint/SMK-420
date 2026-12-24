#include <math.h>
#include <stdio.h>
#include <string.h>
#include "rig.h"

static int failed;
#define CHECK(ok, ...) do { if (!(ok) && failed++ < 20) { printf("line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

enum { TAPE = 28672 };
static snd_rig_t rig;
static uint8_t tape[TAPE];
static int16_t room[SND_REVERB_WORDS];

static void begin(void) { snd_rig_start(&rig, tape, TAPE, room); }

static void the_start(void)
{
    begin();
    CHECK(rig.mod == SND_MOD_BASE && rig.loud == 1.0f && rig.behind == 1.0f, "start: sweep %u, loud %g, behind %g", rig.mod, (double)rig.loud, (double)rig.behind);
    CHECK(SND_DUCK_SHARE[SND_BASS] == 1.0f, "the bass does not give way fully");
    for (uint32_t k = 0; k < SND_KINDS; k++) CHECK(SND_DUCK_SHARE[k] > 0.0f && SND_DUCK_SHARE[k] <= 1.0f, "share of %u is %g", k, (double)SND_DUCK_SHARE[k]);
    CHECK(rig.to_reverb[SND_BASS].cut > 0.0f && rig.to_delay[SND_BASS].cut > 0.0f && rig.to_reverb[SND_STAB].cut == 0.0f, "only the bass keeps its low end out of the sends");
    snd_rig_clock(&rig, -1.0f);
    CHECK(rig.position == 0.0f, "clock before the start");
    snd_rig_clock(&rig, 5000.0f);
    CHECK(rig.position == 4096.0f, "clock past the end");
    snd_rig_beside(&rig, 900);
    CHECK(rig.beside == 500, "beside %u", rig.beside);
}

static void track_knobs(void)
{
    begin();
    snd_rig_set(&rig, SND_STAB, SND_TRACK_LEVEL, 12288);
    CHECK(fabsf(rig.level[SND_STAB] - 1.0f) < 1e-3f, "three quarters of the level knob is %g", (double)rig.level[SND_STAB]);
    float full = snd_part_of(SND_TOP) * snd_part_of(SND_TOP), half = snd_part_of(SND_TOP / 2) * snd_part_of(SND_TOP / 2);
    snd_rig_set(&rig, SND_TRACK_DRUMS, SND_TRACK_REVERB, SND_TOP);
    snd_rig_set(&rig, SND_TRACK_DRUMS, SND_TRACK_DELAY, SND_TOP);
    for (uint32_t d = 0; d < SND_DRUMS; d++) {
        float want = rig.drums.kicks >> d & 1u ? half : full;
        CHECK(rig.drums.voice[d].target[SND_DRUM_REVERB] == want && rig.drums.voice[d].target[SND_DRUM_DELAY] == want, "drum %u sends %g and %g", d,
              (double)rig.drums.voice[d].target[SND_DRUM_REVERB], (double)rig.drums.voice[d].target[SND_DRUM_DELAY]);
    }
    CHECK(rig.drums.kicks >> SND_KICK & 1u && !(rig.drums.kicks >> SND_SNARE & 1u), "which drums are kicks");
    snd_rig_set(&rig, SND_TRACK_DRUMS, SND_RESONANCE, SND_TOP);
    snd_rig_set(&rig, SND_TRACK_DRUMS, SND_PITCH, SND_TOP);
    snd_rig_set(&rig, SND_TRACK_DRUMS, SND_SHAPE, 0);
    snd_rig_set(&rig, SND_TRACK_DRUMS, SND_LENGTH, 0);
    for (uint32_t d = 0; d < SND_DRUMS; d++) {
        const float *target = rig.drums.voice[d].target;
        CHECK(fabsf(target[SND_DRUM_RING] - 1.0f) < 1e-4f && fabsf(target[SND_DRUM_TUNE] - 24.0f) < 1e-3f, "drum %u ring %g tune %g", d, (double)target[SND_DRUM_RING], (double)target[SND_DRUM_TUNE]);
        CHECK(fabsf(target[SND_DRUM_SHAPE] + 1.0f) < 1e-4f && fabsf(target[SND_DRUM_DECAY] + 3.0f) < 1e-3f, "drum %u shape %g decay %g", d, (double)target[SND_DRUM_SHAPE], (double)target[SND_DRUM_DECAY]);
    }
    CHECK(fabsf(rig.filter[SND_TRACK_DRUMS].target_resonance - 1.0f) < 1e-4f, "the drum filter has no resonance");
    snd_rig_set(&rig, SND_TRACK_DRUMS, SND_FILTER, 0);
    CHECK(fabsf(rig.filter[SND_TRACK_DRUMS].position + 1.0f) < 1e-4f, "the drum filter does not go back");
    snd_rig_set(&rig, SND_STAB, SND_FILTER, 0);
    CHECK(rig.filter[SND_STAB].position == 0.0f, "back on a synth is the voices' own filter");
    snd_rig_set(&rig, SND_STAB, SND_FILTER, SND_TOP);
    CHECK(fabsf(rig.filter[SND_STAB].position - 1.0f) < 1e-4f, "forward on a synth is the track's high pass");
}

static void shared_knobs(void)
{
    begin();
    snd_rig_shared(&rig, SND_SHARED_TIME, 3);
    CHECK(rig.place == 3 && fabsf(rig.delay.seconds - SND_TIME_BEATS[3] * 0.5f) < 1e-6f, "echo place %u, %g s", rig.place, (double)rig.delay.seconds);
    snd_rig_shared(&rig, SND_SHARED_TIME, 99);
    CHECK(rig.place == SND_TIMES - 1, "echo place past the end %u", rig.place);
    snd_rig_shared(&rig, SND_SHARED_TIME, -5);
    CHECK(rig.place == 0, "echo place before the start %u", rig.place);
    snd_rig_shared(&rig, SND_SHARED_FEEDBACK_HELD, 1);
    CHECK(rig.delay.held == 1, "feedback is not held");
    snd_rig_shared(&rig, SND_SHARED_FEEDBACK_HELD, 0);
    CHECK(rig.delay.held == 0, "feedback stays held");
    snd_rig_shared(&rig, SND_SHARED_DUCK_LENGTH, 0);
    CHECK(fabsf(rig.duck_beats - 0.25f) < 1e-4f && fabsf(rig.duck.length - 0.125f) < 1e-4f, "shortest duck %g beats %g s", (double)rig.duck_beats, (double)rig.duck.length);
    snd_rig_shared(&rig, SND_SHARED_DUCK_LENGTH, SND_TOP);
    CHECK(fabsf(rig.duck_beats - 4.0f) < 2e-3f && fabsf(rig.duck.length - 2.0f) < 1e-3f, "longest duck %g beats %g s", (double)rig.duck_beats, (double)rig.duck.length);
    rig.sweep = 0.7f;
    snd_rig_shared(&rig, SND_SHARED_SWEEP, 1);
    CHECK(rig.sweeping == 1 && rig.sweep == 0.0f, "a sweep does not start from the bottom: %g", (double)rig.sweep);
    snd_rig_shared(&rig, SND_SHARED_CHOP, 1);
    CHECK(rig.pulse.chop == 1.0f, "chop %g", (double)rig.pulse.chop);
    snd_rig_shared(&rig, SND_SHARED_CHOP, 0);
    CHECK(rig.pulse.chop == 0.0f, "chop stays %g", (double)rig.pulse.chop);
    snd_rig_shared(&rig, SND_SHARED_MOD_RATE, 99);
    snd_rig_shared(&rig, SND_SHARED_PULSE, 99);
    CHECK(rig.mod == SND_MODS - 1 && rig.pulse.pulse == SND_PULSES - 1, "rates past the end %u %u", rig.mod, rig.pulse.pulse);
    snd_rig_tempo(&rig, 9.0f);
    CHECK(rig.beat == 4.0f, "slowest beat %g", (double)rig.beat);
    snd_rig_tempo(&rig, 0.01f);
    CHECK(rig.beat == 0.1f, "fastest beat %g", (double)rig.beat);
}

static void throws(void)
{
    begin();
    uint16_t some = rig.drums.throws, all = (uint16_t)(4095u & ~(uint32_t)rig.drums.kicks);
    snd_rig_throw(&rig, SND_THROW_REVERB, SND_STAB, 1);
    CHECK(rig.to_reverb[SND_STAB].thrown && !rig.to_reverb[SND_LEAD].thrown && !rig.to_delay[SND_STAB].thrown, "throw into the room");
    CHECK(rig.drums.thrown[0] == some && !rig.drums.thrown[1], "drums into the room %x %x", rig.drums.thrown[0], rig.drums.thrown[1]);
    snd_rig_throw(&rig, SND_THROW_REVERB, SND_STAB, 0);
    CHECK(!rig.to_reverb[SND_STAB].thrown && !rig.drums.thrown[0], "the throw stays");
    snd_rig_throw(&rig, SND_THROW_DELAY, SND_STAB, 1);
    CHECK(rig.to_delay[SND_STAB].thrown && !rig.to_reverb[SND_STAB].thrown && rig.drums.thrown[1] == some && !rig.drums.thrown[0], "throw into the echo");
    snd_rig_throw(&rig, SND_THROW_DELAY, SND_STAB, 0);
    snd_rig_throw(&rig, SND_THROW_REVERB, SND_BASS, 1);
    CHECK(!rig.to_reverb[SND_BASS].thrown, "a thrown bass muddies the room");
    snd_rig_throw(&rig, SND_THROW_REVERB, SND_BASS, 0);
    snd_rig_throw(&rig, SND_THROW_FREEZE, SND_BASS, 1);
    CHECK(rig.to_reverb[SND_BASS].thrown && rig.reverb.asked.frozen == 1 && rig.drums.thrown[0] == all, "freeze takes everything: %x", rig.drums.thrown[0]);
    snd_rig_throw(&rig, SND_THROW_FREEZE, SND_BASS, 0);
    CHECK(!rig.to_reverb[SND_BASS].thrown && rig.reverb.asked.frozen == 0 && !rig.drums.thrown[0], "freeze stays");
}

static void the_kick_ducks(void)
{
    begin();
    snd_rig_hit(&rig, SND_SNARE, 100);
    CHECK(!rig.duck.moving, "a snare ducks");
    snd_rig_hit(&rig, SND_KICK, 100);
    CHECK(rig.duck.moving, "a kick does not duck");
    begin();
    snd_rig_shared(&rig, SND_SHARED_KICK_DUCKS, 0);
    snd_rig_hit(&rig, SND_KICK, 100);
    CHECK(!rig.duck.moving, "a kick ducks though it is off");
}

static void healing_the_shared_part(void)
{
    begin();
    rig.cloud = rig.shimmer = rig.noise = rig.sweep = NAN;
    rig.cloud_heard = rig.shimmer_heard = rig.noise_heard = rig.stop = NAN;
    rig.loud = rig.behind = rig.behind_up = rig.beat = rig.position = NAN;
    rig.duck.depth = 0.5f;
    rig.duck.length = 1.5f;
    rig.duck.gain = NAN;
    rig.pulse.pulse = 7;
    for (uint32_t k = 0; k < SND_KINDS; k++) {
        rig.to_reverb[k].target = NAN;
        rig.to_delay[k].target = 0.5f;
        rig.to_reverb[k].heard = rig.to_reverb[k].low[0][0] = rig.to_reverb[k].low[0][1] = rig.to_reverb[k].low[1][0] = rig.to_reverb[k].low[1][1] = NAN;
    }
    for (uint32_t i = 0; i < SND_LOW; i++) rig.shine[i] = rig.wet[i] = rig.wet_side[i] = rig.echo[i] = NAN;
    snd_rig_heal_shared(&rig);
    CHECK(rig.healed == 1, "healed %u", rig.healed);
    CHECK(rig.cloud == 0.0f && rig.shimmer == 0.0f && rig.noise == 0.0f && rig.sweep == 0.0f, "knobs stay broken");
    CHECK(rig.cloud_heard == 0.0f && rig.shimmer_heard == 0.0f && rig.noise_heard == 0.0f && rig.stop == 0.0f, "what is heard stays broken");
    CHECK(rig.loud == 1.0f && rig.behind == 1.0f && rig.behind_up == 0.0f && rig.beat == 0.5f && rig.position == 0.0f, "loud %g behind %g beat %g place %g",
          (double)rig.loud, (double)rig.behind, (double)rig.beat, (double)rig.position);
    CHECK(rig.duck.gain == 1.0f && rig.duck.depth == 0.5f && rig.duck.length == 1.5f && rig.pulse.pulse == 7, "the duck or the pulse is lost");
    for (uint32_t k = 0; k < SND_KINDS; k++) {
        const snd_send_t *s = &rig.to_reverb[k];
        CHECK(s->target == 0.0f && s->heard == 0.0f && s->low[0][0] == 0.0f && s->low[0][1] == 0.0f && s->low[1][0] == 0.0f && s->low[1][1] == 0.0f, "send %u stays broken", k);
        CHECK(rig.to_delay[k].target == 0.5f, "send %u loses its knob", k);
    }
    for (uint32_t i = 0; i < SND_LOW; i++) CHECK(rig.shine[i] == 0.0f && rig.wet[i] == 0.0f && rig.wet_side[i] == 0.0f && rig.echo[i] == 0.0f, "return %u stays broken", i);
    rig.cloud = 0.25f;
    rig.beat = 4.0f;
    rig.position = 4096.0f;
    snd_rig_heal_shared(&rig);
    CHECK(rig.cloud == 0.25f && rig.beat == 4.0f && rig.position == 4096.0f, "sound values are lost: %g %g %g", (double)rig.cloud, (double)rig.beat, (double)rig.position);
}

static void the_track_chain(void)
{
    begin();
    snd_page_t *page = snd_rig_front(&rig);
    float *left = page->bus[SND_STAB].left;
    for (uint32_t i = 0; i < SND_BLOCK; i++) left[i] = 1.0f;
    rig.level[SND_STAB] = 0.5f;
    snd_rig_chain(&rig, SND_STAB, 0, 1, SND_BLOCK);
    float now = rig.level_heard[SND_STAB];
    CHECK(now < 1.0f && now > 0.5f, "the level does not glide: %g", (double)now);
    CHECK(left[0] > left[SND_BLOCK - 1] && fabsf(left[SND_BLOCK - 1] - now) < 1e-5f, "the level ramps from %g to %g for %g", (double)left[0], (double)left[SND_BLOCK - 1], (double)now);
    for (uint32_t i = 0; i < SND_BLOCK; i++) left[i] = 1.0f;
    left[SND_BLOCK - 1] = NAN;
    rig.level[SND_STAB] = NAN;
    snd_rig_chain(&rig, SND_STAB, 0, 1, SND_BLOCK);
    CHECK(rig.healed == 1 && rig.level[SND_STAB] == 1.0f && rig.level_heard[SND_STAB] == 1.0f, "a broken track is not healed");
    for (uint32_t i = 0; i < SND_BLOCK; i++) CHECK(left[i] == 0.0f, "a broken track still sounds at %u", i);
}

static void what_goes_to_the_effects(void)
{
    begin();
    snd_page_t *page = snd_rig_front(&rig);
    for (uint32_t i = 0; i < SND_BLOCK; i++) page->drum_wet[i] = 0.001f * (float)(i + 1u), page->drum_echo[i] = 0.002f * (float)(i + 1u);
    for (uint32_t i = 0; i < SND_LOW; i++) rig.shine[i] = 0.1f, rig.wet_side[i] = 9.0f;
    snd_rig_send(&rig, page);
    for (uint32_t i = 0; i < SND_LOW; i++) {
        CHECK(fabsf(rig.wet[i] - (0.001f * (float)(4u * i + 3u) + 0.2f)) < 1e-5f, "room gets %g at %u", (double)rig.wet[i], i);
        CHECK(fabsf(rig.echo[i] - 0.002f * (float)(4u * i + 3u)) < 1e-5f, "echo gets %g at %u", (double)rig.echo[i], i);
        CHECK(rig.wet_side[i] == 0.0f, "drums are wide in the room");
    }
    begin();
    page = snd_rig_front(&rig);
    for (uint32_t i = 0; i < SND_BLOCK; i++) page->bus[SND_STAB].left[i] = 0.01f * (float)i, page->bus[SND_STAB].right[i] = 0.004f * (float)i;
    page->wide[SND_STAB] = 1;
    page->thin[SND_STAB] = 1;
    rig.to_reverb[SND_STAB].goal = rig.to_reverb[SND_STAB].heard = 1.0f;
    snd_rig_send(&rig, page);
    for (uint32_t i = 0; i < SND_LOW; i++) {
        float l = 0.01f * (2.0f * (float)i + 0.5f), r = 0.004f * (2.0f * (float)i + 0.5f);
        CHECK(fabsf(rig.wet[i] - (l + r)) < 1e-5f && fabsf(rig.wet_side[i] - (l - r)) < 1e-5f, "a wide track sends %g %g at %u", (double)rig.wet[i], (double)rig.wet_side[i], i);
    }
}

static void the_shimmer_glides(void)
{
    begin();
    rig.shimmer_goal = 1.0f;
    snd_rig_effects_of(&rig, snd_rig_front(&rig));
    float first = rig.shimmer_heard;
    CHECK(first > 0.0f && first < 0.5f, "shimmer starts at %g", (double)first);
    for (uint32_t i = 0; i < 200; i++) snd_rig_effects_of(&rig, snd_rig_front(&rig));
    CHECK(rig.shimmer_heard == 1.0f, "shimmer arrives at %g", (double)rig.shimmer_heard);
}

static float out_left[SND_BLOCK], out_right[SND_BLOCK];

static void finish(float level_left, float level_right)
{
    snd_page_t *page = snd_rig_front(&rig);
    for (uint32_t i = 0; i < SND_BLOCK; i++) {
        page->bus[SND_TRACK_DRUMS].left[i] = level_left;
        page->bus[SND_TRACK_DRUMS].right[i] = level_right;
        out_left[i] = out_right[i] = 0.0f;
    }
    snd_rig_finish(&rig, out_left, out_right, SND_BLOCK);
}

static void the_end_of_the_mix(void)
{
    begin();
    uint8_t front = rig.front;
    finish(0.1f, 0.2f);
    CHECK(fabsf(out_left[31] - 0.1f) < 1e-6f && fabsf(out_right[31] - 0.2f) < 1e-6f, "drums come out as %g %g", (double)out_left[31], (double)out_right[31]);
    CHECK(rig.front != front, "the pages are not swapped");
    CHECK(fabsf(rig.position - 32.0f / 22050.0f) < 1e-7f, "the clock moves to %g", (double)rig.position);
    rig.position = 4095.9995f;
    finish(0.0f, 0.0f);
    CHECK(rig.position < 1.0f, "the clock does not wrap: %g", (double)rig.position);
    snd_rig_shared(&rig, SND_SHARED_LOW_CUT, 1);
    finish(0.0f, 0.0f);
    CHECK(rig.cut.position == 0.4037f, "low cut at %g", (double)rig.cut.position);
    snd_rig_shared(&rig, SND_SHARED_SWEEP, 1);
    finish(0.0f, 0.0f);
    CHECK(rig.sweep > 0.0f && fabsf(rig.cut.position - (0.4f + 0.6f * rig.sweep)) < 1e-6f, "sweep %g at %g", (double)rig.sweep, (double)rig.cut.position);
    begin();
    snd_rig_shared(&rig, SND_SHARED_TAPE_STOP, 1);
    for (uint32_t i = 0; i < 345; i++) finish(0.1f, 0.1f);
    CHECK(out_left[31] > 0.085f && out_left[31] < 0.099f, "half way through a tape stop %g", (double)out_left[31]);
    CHECK(fabsf(rig.drums.fall + 12.0f) < 0.2f && rig.part[SND_PAD].fall == rig.drums.fall, "half way the pitch has fallen %g", (double)rig.drums.fall);
    for (uint32_t i = 0; i < 400; i++) finish(0.1f, 0.1f);
    CHECK(out_left[31] == 0.0f && out_right[31] == 0.0f, "a stopped tape sounds: %g", (double)out_left[31]);
    for (uint32_t k = 0; k < SND_KINDS; k++) CHECK(rig.part[k].fall == -48.0f, "part %u falls %g", k, (double)rig.part[k].fall);
    CHECK(rig.drums.fall == -48.0f, "drums fall %g", (double)rig.drums.fall);
    snd_rig_shared(&rig, SND_SHARED_TAPE_STOP, 0);
    for (uint32_t i = 0; i < 400; i++) finish(0.1f, 0.1f);
    CHECK(fabsf(out_left[31] - 0.1f) < 1e-6f && rig.drums.fall == 0.0f, "the tape does not start again: %g", (double)out_left[31]);
    begin();
    rig.noise = 1.0f;
    double power = 0.0, apart = 0.0;
    finish(0.0f, 0.0f);
    for (uint32_t i = 0; i < SND_BLOCK; i++) power += (double)out_left[i] * (double)out_left[i];
    CHECK(power > 0.0, "the first block of noise is silent");
    for (uint32_t block = 0; block < 200; block++) finish(0.0f, 0.0f);
    for (uint32_t i = 0; i < SND_BLOCK; i++) apart += fabs((double)out_left[i] - (double)out_right[i]);
    CHECK(apart > 0.1, "noise is the same on both sides");
    begin();
    rig.soft_was[0][1] = NAN;
    finish(0.1f, 0.1f);
    CHECK(rig.healed == 1, "a broken mix is not healed");
    for (uint32_t i = 0; i < SND_BLOCK; i++) CHECK(out_left[i] == 0.0f && out_right[i] == 0.0f, "a broken block is heard");
}

int main(void)
{
    the_start();
    track_knobs();
    shared_knobs();
    throws();
    the_kick_ducks();
    healing_the_shared_part();
    the_track_chain();
    what_goes_to_the_effects();
    the_shimmer_glides();
    the_end_of_the_mix();
    return failed != 0;
}

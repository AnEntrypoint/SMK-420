#define REPAIRS
#include "pairs.c"
#include <math.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>

enum { WARM = 60, LEAD_IN = 6, STRIKE = 20, WATCH = 300, RECORD = 12, AFTER = 3000, LETS_GO = 1200, AGAIN = 2000, ROOM_BACK = SND_TRACKS + 1, SHINE, HEARD_KINDS, MOST = 400, SHARED = SND_TRACKS, KINDS = SND_TRACKS + 1, ALL = -2, VALUES = 3, SETS = 2, LATE = 140 };
enum how { IN_RIG, IN_VOICE, IN_DRUM };
typedef struct { char name[56]; int track, source, with; enum how how; size_t at; } fault_t;
typedef struct {
    uint32_t done, missing, heals[KINDS][2], beside[KINDS][2], late, last, others, whose, pairs[2], clash[2], counter, broken_out, still, wrote_far, mask, apart, sampled[33], ends_differ, first[KINDS], used, use_heals, use_out, use_still, use_late, read_first, read_after;
    float loud[3][HEARD_KINDS], gap, gap_of;
    float was;
    float moved[2][KINDS];
    char met[96], cause[KINDS][200];
} result_t;
static fault_t fault[MOST];
static uint32_t faults;
static const float VALUE[VALUES] = {NAN, INFINITY, 1e30f};
static const char *const CALLED[VALUES] = {"not a number", "infinity", "1e30"};

QUIET static void add(int track, int source, enum how how, size_t at, int with, const char *what, int number)
{
    static const char *const of[] = {"bass", "lead", "stab", "pad", "drums"};
    fault_t *f = &fault[faults++];
    *f = (fault_t){.track = track, .source = source, .how = how, .at = at, .with = with};
    snprintf(f->name, sizeof f->name, "%s%s %s%s", track >= 0 && track < SHARED ? of[track] : track == ALL ? "all" : "shared", how == IN_VOICE ? source == SND_LIVE ? " live" : " loop" : "", what, number < 0 ? "" : (char[2]){(char)('0' + number % 10), 0});
}
#define AT(field) offsetof(snd_rig_t, field)
QUIET static void fill(void)
{
#define VOICE(field) add(t, s, IN_VOICE, offsetof(snd_voice_t, field), 0, #field, -1)
    for (int t = 0; t < SND_KINDS; t++) for (int s = SND_LIVE; s <= SND_LOOPS; s++) { VOICE(stage[0]); VOICE(loud); VOICE(note); VOICE(velocity); VOICE(lag); VOICE(rest[0]); }
#define PART(field, with) add(t, 0, IN_RIG, AT(part) + (size_t)t * sizeof(snd_part_t) + offsetof(snd_part_t, field), with, "part." #field, -1)
    for (int t = 0; t < SND_KINDS; t++) { PART(heard[0], 0); PART(level_heard[0], 0); PART(level_heard[1], 0); PART(before[0], 0); PART(block_dc[0], 0); PART(share[0], 0); PART(target[0], 1); PART(target[SND_LENGTH], 1); PART(target[SND_WIDTH], 1); PART(level[0], 1); PART(level[1], 1); }
#define EACH(what, type, field, with) add(t, 0, IN_RIG, AT(what) + (size_t)t * sizeof(type) + offsetof(type, field), with, #what "." #field, -1)
    for (int t = 0; t < SND_TRACKS; t++) {
        EACH(drive, snd_drive_t, heard, 0); EACH(drive, snd_drive_t, ramp[0], 0); EACH(drive, snd_drive_t, low[0][0], 0); EACH(drive, snd_drive_t, tone[0], 0); EACH(drive, snd_drive_t, power_in, 0); EACH(drive, snd_drive_t, power_out, 0); EACH(drive, snd_drive_t, held, 0); EACH(drive, snd_drive_t, lean[0], 0); EACH(drive, snd_drive_t, target, 1);
        EACH(filter, snd_filter_t, heard, 0); EACH(filter, snd_filter_t, state[0][0], 0); EACH(filter, snd_filter_t, resonance, 0); EACH(filter, snd_filter_t, trim, 0); EACH(filter, snd_filter_t, coefficient[0], 0); EACH(filter, snd_filter_t, position, 1); EACH(filter, snd_filter_t, target_resonance, 1);
        EACH(colour, snd_colour_t, heard, 0); EACH(colour, snd_colour_t, crush_heard, 0); EACH(colour, snd_colour_t, back[0], 0); EACH(colour, snd_colour_t, hold[0], 0); EACH(colour, snd_colour_t, stage[0][0], 0); EACH(colour, snd_colour_t, target, 1); EACH(colour, snd_colour_t, crush, 1);
        add(t, 0, IN_RIG, AT(level_heard) + (size_t)t * sizeof(float), 0, "level_heard", -1);
        add(t, 0, IN_RIG, AT(level) + (size_t)t * sizeof(float), 1, "level", -1);
    }
#define DRUM(field, with) add(SND_TRACK_DRUMS, d, IN_DRUM, offsetof(snd_drum_voice_t, field), with, "voice." #field " drum ", d)
    for (int k = 0; k < 3; k++) { int d = (const int[]){SND_KICK, SND_SECOND, SND_OPEN_HAT}[k]; DRUM(loud, 0); DRUM(velocity, 0); DRUM(gain, 0); DRUM(band[0], 0); DRUM(heard[SND_DRUM_LEVEL], 0); DRUM(target[SND_DRUM_LEVEL], 1); DRUM(target[SND_DRUM_TUNE], 1); }
#define DRUMS(field, with) add(SND_TRACK_DRUMS, 0, IN_RIG, AT(field), with, #field, -1)
    DRUMS(drums.rest[0], 0); DRUMS(drums.rumble.follow, 0); DRUMS(drums.rumble.low[0], 0); DRUMS(drums.rumble.heard, 0); DRUMS(drums.rumble.amount, 1);
#define BOTH(field, with) add(SHARED, 0, IN_RIG, AT(field), with, #field, -1)
    BOTH(reverb.low[0], 0); BOTH(reverb.feed[0], 0); BOTH(reverb.input, 0); BOTH(reverb.tone, 0); BOTH(delay.dark[0], 0); BOTH(delay.heard[0], 0); BOTH(delay.low, 0); BOTH(delay.near_in[0], 0);
    BOTH(limiter.level, 0); BOTH(limiter.reduction, 0); BOTH(soft_was[0][1], 0); BOTH(low_was[0][0], 0); BOTH(full_was[0][0], 0); BOTH(cloud_heard, 0); BOTH(shimmer_heard, 0); BOTH(noise_heard, 0); BOTH(stop, 0); BOTH(loud, 0); BOTH(behind, 0); BOTH(duck.gain, 0); BOTH(duck.from, 0); BOTH(pulse.gate_heard, 0); BOTH(pulse.pump_heard, 0); BOTH(octave.low, 0); BOTH(cut.state[0][0], 0); BOTH(all.state[0][0], 0); BOTH(cut.heard, 0); BOTH(all.heard, 0); BOTH(shine[0], 0); BOTH(to_reverb[1].heard, 0); BOTH(to_reverb[1].low[0][0], 0); BOTH(to_delay[1].heard, 0);
    BOTH(cloud, 1); BOTH(shimmer, 1); BOTH(noise, 1); BOTH(sweep, 1); BOTH(beat, 1); BOTH(position, 1); BOTH(duck.depth, 1); BOTH(duck.length, 1); BOTH(to_reverb[1].target, 1); BOTH(to_delay[1].target, 1); BOTH(delay.target[0], 1); BOTH(delay.seconds, 1); BOTH(reverb.tone_target, 1); BOTH(reverb.tail, 1); BOTH(cut.position, 1); BOTH(all.position, 1); BOTH(all.target_resonance, 1);
#if __has_include("shapes.h")
    BOTH(shapes.target[1][2], 1); BOTH(shapes.heard[1][2], 1); BOTH(shapes.gain[1], 1);
    add(SND_LEAD, SND_LOOPS, IN_RIG, AT(shapes.gain[0]), 0, "shapes.gain of its loop", -1);
    add(SND_LEAD, SND_LOOPS, IN_RIG, AT(shapes.heard[0][2]), 0, "shapes.heard of its loop", -1);
    add(SND_LEAD, SND_LOOPS, IN_RIG, AT(shapes.target[0][2]), 0, "shapes.target of its loop", -1);
#endif
    add(ALL, 0, IN_RIG, 0, 0, "tracks in one block", -1);
}

QUIET static void strike(snd_rig_t *r, int track, int source)
{
    if (track >= 0 && track < SND_KINDS) snd_part_on_from(&r->part[track], 50, 110, (uint32_t)source);
    else for (uint32_t d = 0; d < 3; d++) snd_rig_hit(r, (const uint32_t[]){SND_KICK, SND_SECOND, SND_OPEN_HAT}[d], 110);
    if (track < 0 || track == SHARED) for (uint32_t t = 0; t < SND_KINDS; t++) snd_part_on(&r->part[t], 50, 110);
}

QUIET static float *place(snd_rig_t *r, const fault_t *f)
{
    if (f->how == IN_RIG) return (float *)((char *)r + f->at);
    if (f->how == IN_DRUM) return r->drums.voice[f->source].sounds ? (float *)((char *)&r->drums.voice[f->source] + f->at) : 0;
    snd_part_t *p = &r->part[f->track];
    snd_voice_t *best = 0;
    for (uint32_t i = 0; i < p->count; i++) if (snd_voice_sounds(&p->voices[i]) && p->voices[i].source == f->source && (!best || p->voices[i].age > best->age)) best = &p->voices[i];
    return best ? (float *)((char *)best + f->at) : 0;
}

QUIET static void trigger(snd_rig_t *r, int track)
{
    if (track < 0) { for (int t = 0; t < SND_TRACKS; t++) trigger(r, t); return; }
    if (track < SND_KINDS) r->part[track].block_dc[0] = NAN;
    else if (track == SND_TRACK_DRUMS) r->drums.rest[0] = NAN;
    else r->soft_was[0][0] = r->soft_was[0][1] = r->limiter.level = r->reverb.low[0] = r->all.state[0][0] = r->cut.state[0][0] = NAN;
}

QUIET static int bus_differs(uint32_t t)
{
    const snd_page_t *a = snd_rig_front(&rig[0]), *b = snd_rig_front(&rig[1]);
    if (a->thin[t] != b->thin[t] || a->wide[t] != b->wide[t]) return 1;
    size_t n = SND_BLOCK / (a->thin[t] == 2u ? 2u : 1u) * sizeof(float);
    if (memcmp(a->bus[t].left, b->bus[t].left, n) || (a->wide[t] && memcmp(a->bus[t].right, b->bus[t].right, n))) return 1;
    return t == SND_TRACK_DRUMS && (memcmp(a->drum_wet, b->drum_wet, sizeof a->drum_wet) || memcmp(a->drum_echo, b->drum_echo, sizeof a->drum_echo));
}

QUIET static float travels(const float *x, uint32_t n) { float all = 0.0f; for (uint32_t i = 1; i < n; i++) { float way = fabsf(x[i] - x[i - 1u]); if (way < 1e6f) all += way; } return all; }

static struct { float loud[2][HEARD_KINDS], gap[HEARD_KINDS], peak[HEARD_KINDS]; } meter;
static int metered;
static size_t place_at;
static uint32_t place_read;
QUIET static void weigh(uint32_t kind, const float *a, const float *b, uint32_t n)
{
    meter.loud[0][kind] += travels(a, n);
    meter.loud[1][kind] += travels(b, n);
    for (uint32_t i = 0; i < n; i++) {
        float away = fabsf(a[i] - b[i]), size = fabsf(b[i]);
        if (!(away <= meter.gap[kind])) meter.gap[kind] = snd_sound_number(away) ? away : INFINITY;
        if (size > meter.peak[kind]) meter.peak[kind] = size;
    }
}
QUIET static void weigh_tracks(void)
{
    float a[2][SND_BLOCK], b[2][SND_BLOCK];
    for (uint32_t t = 0; t < SND_TRACKS; t++) { snd_rig_heard(&rig[0], t, a[0], a[1]); snd_rig_heard(&rig[1], t, b[0], b[1]); weigh(t, a[0], b[0], SND_BLOCK); }
    weigh(ROOM_BACK, rig[0].returned.left, rig[1].returned.left, SND_LOW);
    weigh(SHINE, rig[0].shine, rig[1].shine, SND_LOW);
}
QUIET static float share_of(uint32_t k) { return meter.loud[1][k] < 0.05f ? -1.0f : meter.loud[0][k] / meter.loud[1][k]; }

QUIET static uint32_t kind_of(uint32_t job)
{
    return job == SND_JOB_DRUMS_CLOSE ? SND_TRACK_DRUMS : job == SND_JOB_STAB_CLOSE ? SND_STAB : job == SND_JOB_PAD_CLOSE ? SND_PAD : job == SND_JOB_LEAD ? SND_LEAD : job == SND_JOB_BASS ? SND_BASS : SHARED;
}

QUIET static uint32_t weak_bits(float x)
{
    snd_bits_t b = {.f = x};
    uint32_t mask = 0;
    for (uint32_t n = 0; n < 32; n++) { snd_bits_t c = {.u = b.u ^ 1u << n}; if (!snd_sound_number(c.f)) mask |= 1u << n; }
    return mask;
}

static uint32_t luck = 5, block, cause_at = ~0u;
static uint8_t pointers[sizeof(snd_rig_t)], unlike[sizeof(snd_rig_t)];
QUIET static void member(char *to, size_t room_left, uint32_t s)
{
#define OF(field, one) if (s >= AT(field) && s < AT(field) + sizeof ((snd_rig_t *)0)->field) { uint32_t in = s - (uint32_t)AT(field); snprintf(to, room_left, #field "[%u]+%u", in / (uint32_t)sizeof(one), in % (uint32_t)sizeof(one)); return; }
#define IS(field) if (s >= AT(field) && s < AT(field) + sizeof ((snd_rig_t *)0)->field) { snprintf(to, room_left, #field); return; }
    for (uint32_t t = 0; t < SND_KINDS; t++) if (s >= AT(part) + t * sizeof(snd_part_t) + offsetof(snd_part_t, fall) && s < AT(part) + t * sizeof(snd_part_t) + offsetof(snd_part_t, fall) + sizeof(float)) { snprintf(to, room_left, "part[%u].fall", t); return; }
#ifdef CROWDS
    for (uint32_t t = 0; t < SND_KINDS; t++) if (s >= AT(part) + t * sizeof(snd_part_t) + offsetof(snd_part_t, crowded) && s < AT(part) + t * sizeof(snd_part_t) + offsetof(snd_part_t, crowded) + sizeof ((snd_part_t *)0)->crowded) { snprintf(to, room_left, "part[%u].crowded", t); return; }
#endif
    IS(kick) IS(drums.fall) IS(duck) IS(seed) IS(beat) IS(front) IS(pulse) IS(mod) IS(steps) IS(position)
    OF(voices, snd_voice_t) OF(part, snd_part_t) OF(drive, snd_drive_t) OF(filter, snd_filter_t) OF(colour, snd_colour_t) OF(page, snd_page_t) OF(bench, snd_bench_t)
    IS(shapes.gain) IS(shapes.heard) IS(shapes.target)
    snprintf(to, room_left, "%s", where(s));
}
QUIET static void compare(void) { const uint8_t *a = (const uint8_t *)&rig[0], *b = (const uint8_t *)&rig[1]; for (uint32_t s = 0; s < sizeof(snd_rig_t); s++) unlike[s] = !pointers[s] && a[s] != b[s]; }
QUIET static void explain(result_t *out, uint32_t job, uint32_t from)
{
    for (uint32_t t = 0; t < SND_TRACKS; t++) {
        if (out->first[t] != from || out->cause[t][0] || !(snd_job_tracks(job) >> t & 1u)) continue;
        size_t used = 0;
        for (uint32_t s = 0; s < sizeof(snd_rig_t); s++) if (unlike[s] && read_[job][s]) {
            char one_[64];
            member(one_, sizeof one_, s);
            char *cut = strrchr(one_, '+');
            if (cut && one_[0] != 'p') *cut = 0;
            if (strstr(out->cause[t], one_) || used + strlen(one_) + 2u >= sizeof out->cause[t]) continue;
            used += (size_t)snprintf(out->cause[t] + used, sizeof out->cause[t] - used, "%s%s", used ? " " : "", one_);
        }
    }
}
QUIET static void step(result_t *out, int recorded, const fault_t *f, int late)
{
    uint32_t core[SND_JOBS], claimed = 0, done = 0, side = rig[0].front & 1u, healing = 0;
    for (uint32_t i = 0; i < 2; i++) { events(&rig[i], block); shape(&rig[i], block); CROWD(&rig[i], block); }
    block++;
    if (recorded) for (uint32_t j = 0; j < SND_JOBS; j++) { memset(wrote[j], 0, ROOM); memset(read_[j], 0, ROOM); }
    while (claimed != SND_JOB_ALL) {
        luck = luck * 1664525u + 1013904223u;
        uint32_t skip = luck >> 8 & SND_JOB_ALL, job = snd_jobs_pick(claimed | skip, done, 0), healed = rig[0].healed;
        if (job >= SND_JOBS) job = snd_jobs_pick(claimed, done, 0);
        core[job] = luck >> 4 & 1u;
        if (recorded) now = (int)job;
        if (out && cause_at != ~0u && recorded) { now = -1; memset(read_[job], 0, ROOM); compare(); now = (int)job; }
        __asm__ volatile("" ::: "memory"); one(job, core[job]); __asm__ volatile("" ::: "memory");
        now = -1;
        if (out && cause_at != ~0u && recorded) explain(out, job, cause_at);
        snd_job_run(&rig[1], job, core[job]);
        claimed |= 1u << job; done |= 1u << job;
        if (out && rig[0].healed != healed) { out->heals[kind_of(job)][side] += rig[0].healed - healed; healing |= 1u << job; }
    }
    if (recorded) for (uint32_t a = 0; a < SND_JOBS; a++) for (uint32_t b = a + 1; b < SND_JOBS; b++) {
        if (core[a] == core[b] || before[a] >> b & 1u || before[b] >> a & 1u) continue;
        out->pairs[side]++;
        if (healing >> a & 1u) out->beside[kind_of(a)][side]++;
        if (healing >> b & 1u) out->beside[kind_of(b)][side]++;
        for (uint32_t s = 0; s < ROOM; s += 8) if (*(uint64_t *)(wrote[a] + s) | *(uint64_t *)(wrote[b] + s)) for (uint32_t i = s; i < s + 8; i++) if ((wrote[a][i] && (wrote[b][i] || read_[b][i])) || (wrote[b][i] && read_[a][i])) {
            if (i >= AT(healed) && i < AT(healed) + sizeof(uint32_t)) { out->counter++; i |= 3u; continue; }
            if (!out->clash[0] && !out->clash[1]) snprintf(out->met, sizeof out->met, "pieces %u and %u at %s", a, b, where(i));
            out->clash[side]++;
            break;
        }
    }
    if (out) for (uint32_t t = 0; t < SND_TRACKS; t++) if (f->track >= 0 && (int)t != f->track && bus_differs(t)) { out->others++; out->whose |= 1u << t; if (!out->first[t]) out->first[t] = block; }
    if (out && late) for (uint32_t i = 0; i < 2; i++) for (uint32_t t = 0; t < SND_TRACKS; t++) {
        const snd_page_t *page = snd_rig_front(&rig[i]);
        out->moved[i][t] += travels(page->bus[t].left, page->thin[t] == 2u ? SND_BLOCK / 2u : SND_BLOCK);
    }
    float ends[2][2][SND_BLOCK];
    uint32_t healed = rig[0].healed;
    unsigned long was_beyond = beyond;
    if (metered) weigh_tracks();
    if (recorded) {
        for (uint32_t j = 0; j < SND_JOBS; j++) place_read += read_[j][place_at];
        memset(read_[0], 0, ROOM);
        now = 0;
    }
    __asm__ volatile("" ::: "memory");
    snd_rig_mix_apart(&rig[0], ends[0][0], ends[0][1], SND_BLOCK);
    __asm__ volatile("" ::: "memory");
    now = -1;
    beyond = was_beyond;
    if (recorded) place_read += read_[0][place_at];
    snd_rig_mix_apart(&rig[1], ends[1][0], ends[1][1], SND_BLOCK);
    if (metered) weigh(SHARED, ends[0][0], ends[1][0], SND_BLOCK);
    if (!out) return;
    out->ends_differ += memcmp(ends[0], ends[1], sizeof ends[0]) != 0;
    out->heals[SHARED][side] += rig[0].healed - healed;
    if (healing || rig[0].healed != healed) { out->last = block; out->late++; }
    for (uint32_t s = 0; s < 2; s++) for (uint32_t i = 0; i < SND_BLOCK; i++) out->broken_out += !snd_sound_number(ends[0][s][i]);
    if (late) for (uint32_t i = 0; i < 2; i++) out->moved[i][SHARED] += travels(ends[i][0], SND_BLOCK);
}

QUIET static int named(const fault_t *f, const char *what) { return strstr(f->name, what) != 0; }
QUIET static void uses(snd_rig_t *r, const fault_t *f)
{
    uint32_t t = f->track >= 0 && f->track < SHARED ? (uint32_t)f->track : 1u;
    if (named(f, " drive.")) snd_rig_set(r, t, SND_TRACK_DRIVE, 11000);
    if (named(f, " filter.")) { snd_filter_set(&r->filter[t], 12000); snd_filter_resonance(&r->filter[t], 7000); }
    if (named(f, " colour.")) { snd_colour_set(&r->colour[t], named(f, "back") || named(f, "stage") ? 3000 : 13000); snd_colour_crush(&r->colour[t], 7000); }
    if (named(f, "to_reverb")) snd_rig_set(r, 1, SND_TRACK_REVERB, 12000);
    if (named(f, "to_delay") || named(f, "delay.")) for (uint32_t d = 0; d < SND_TRACKS; d++) snd_rig_set(r, d, SND_TRACK_DELAY, 12000);
    if (named(f, "rumble")) snd_rig_shared(r, SND_SHARED_RUMBLE, 12000);
    if (named(f, "shared all.")) snd_rig_shared(r, SND_SHARED_FILTER, 12000);
    if (named(f, "shared cut.")) snd_rig_shared(r, SND_SHARED_LOW_CUT, 1);
    if (named(f, "sweep")) snd_rig_shared(r, SND_SHARED_SWEEP, 1);
    if (named(f, "cloud")) snd_rig_shared(r, SND_SHARED_CLOUD, 9000);
    if (named(f, "shimmer") || named(f, "octave")) snd_rig_shared(r, SND_SHARED_SHIMMER, 9000);
    if (named(f, "noise")) snd_rig_shared(r, SND_SHARED_NOISE, 9000);
    if (named(f, "pulse.")) { snd_rig_shared(r, SND_SHARED_GATE_PUMP, 13000); snd_rig_shared(r, SND_SHARED_CHOP, 1); }
    if (named(f, "duck.")) { snd_rig_shared(r, SND_SHARED_KICK_DUCKS, 1); snd_rig_shared(r, SND_SHARED_DUCK, 12000); snd_rig_shared(r, SND_SHARED_DUCK_LENGTH, 9000); }
    if (named(f, "shared stop") || named(f, "shared loud") || named(f, "shared behind")) snd_rig_shared(r, SND_SHARED_TAPE_STOP, 0);
    if (named(f, "shapes.")) snd_rig_shape(r, 1, 2, 9000);
}

enum { PLANT = -1, LOOK = -2 };
QUIET static void episode(const fault_t *f, float value, int bit, uint32_t odd, result_t *out)
{
    if (odd) step(0, 0, 0, 0);
    for (uint32_t i = 0; i < 2; i++) strike(&rig[i], f->track, f->source);
    for (uint32_t b = 0; b < LEAD_IN; b++) step(0, 0, 0, 0);
    for (uint32_t i = 0; i < 2; i++) strike(&rig[i], f->track, f->source);
    uint32_t start_at = block;
    float *at = f->track == ALL ? &rig[0].part[0].block_dc[0] : place(&rig[0], f);
    if (!at) { out->missing = 1; return; }
    if (bit == PLANT && (f->with || f->track == ALL)) trigger(&rig[0], f->track);
    out->was = *at;
    out->mask = weak_bits(*at);
    if (bit >= 0) *(uint32_t *)at ^= 1u << bit; else if (bit == PLANT) *at = value;
    place_at = (size_t)((char *)at - (char *)&rig[0]);
    place_read = 0;
    for (uint32_t b = 0; b < WATCH; b++) {
        if (b == LATE && bit == PLANT) { metered = 1; memset(&meter, 0, sizeof meter); }
        if (b == STRIKE || b == LATE) for (uint32_t i = 0; i < 2; i++) strike(&rig[i], f->track, f->source);
        uint32_t differ = out->others;
        step(out, cause_at != ~0u ? block + 1u == cause_at : bit == PLANT && b < RECORD, f, b >= LATE);
        if (cause_at != ~0u && block == cause_at) { out->done = 1; return; }
        if (b >= WATCH - 20u) out->apart += out->others != differ;
        if (bit == LOOK) out->sampled[__builtin_popcount(weak_bits(*at))]++;
    }
    out->still = !snd_sound_number(*at);
    uint32_t heals = 0;
    for (uint32_t k = 0; k < KINDS; k++) heals += out->heals[k][0] + out->heals[k][1];
    out->read_first = place_read;
    if (out->still && !heals && bit == PLANT) {
        static result_t after;
        out->used = 1;
        for (uint32_t k = 0; k < HEARD_KINDS; k++) out->loud[0][k] = share_of(k);
        memset(&meter, 0, sizeof meter);
        metered = 0;
        place_read = 0;
        for (uint32_t i = 0; i < 2; i++) uses(&rig[i], f);
        for (uint32_t b = 0; b < AFTER; b++) {
            if (b == 0 || b == STRIKE || b == LATE || b == AGAIN || b == AGAIN + LATE || b == AFTER - LATE) for (uint32_t i = 0; i < 2; i++) strike(&rig[i], f->track, f->source);
            if (b == LETS_GO) for (uint32_t i = 0; i < 2; i++) for (uint32_t t = 0; t < SND_KINDS; t++) snd_part_all_off(&rig[i].part[t]);
            if (b == LETS_GO) { metered = 0; for (uint32_t k = 0; k < HEARD_KINDS; k++) out->loud[1][k] = share_of(k); }
            if (b == LATE || b == AFTER - 500u) { metered = 1; memset(&meter, 0, sizeof meter); }
            step(&after, b < 60u, f, 0);
        }
        metered = 0;
        out->read_after = place_read;
        for (uint32_t k = 0; k < HEARD_KINDS; k++) {
            out->loud[2][k] = share_of(k);
            float gap = meter.peak[k] > 0.001f ? meter.gap[k] / meter.peak[k] : meter.gap[k] > 0.001f ? 1.0f : 0.0f;
            if (!(gap <= out->gap)) { out->gap = gap; out->gap_of = (float)k; }
        }
        for (uint32_t k = 0; k < KINDS; k++) out->use_heals += after.heals[k][0] + after.heals[k][1];
        out->use_out = after.broken_out;
        out->use_late = after.last && block - after.last < 500u;
        out->use_still = !snd_sound_number(*at);
        if (f->how == IN_VOICE) { out->use_still = 0; for (uint32_t i = 0; i < rig[0].part[f->track].count; i++) out->use_still += !snd_sound_number(*(float *)((char *)&rig[0].part[f->track].voices[i] + f->at)); }
    }
    out->last = out->last ? out->last - start_at : 0;
    out->wrote_far = (uint32_t)beyond;
    out->done = 1;
}

QUIET static void settle(uint32_t set)
{
    block = 0;
    luck = 5;
    for (uint32_t i = 0; i < 2; i++) {
        start(&rig[i], i, 9000);
        for (uint32_t t = 0; t < SND_TRACKS; t++) {
            if (!set) { snd_rig_set(&rig[i], t, SND_TRACK_DRIVE, 0); continue; }
            snd_filter_set(&rig[i].filter[t], t & 1u ? 11000 : 5000);
            snd_filter_resonance(&rig[i].filter[t], 6000);
            snd_colour_set(&rig[i].colour[t], t & 1u ? 12000 : 4000);
            snd_colour_crush(&rig[i].colour[t], t == SND_STAB || t == SND_TRACK_DRUMS ? 6000 : 0);
        }
        if (set) rig[i].cloud = rig[i].shimmer = rig[i].noise = 0.2f;
    }
    memset(pointers, 0, sizeof pointers);
    compare();
    memcpy(pointers, unlike, sizeof pointers);
    for (uint32_t b = 0; b < WARM; b++) step(0, 0, 0, 0);
}

QUIET static uint32_t silent_tracks(const result_t *all)
{
    uint32_t weak = 0;
    for (uint32_t t = 0; t < KINDS; t++) if (all->moved[1][t] >= 0.05f && all->moved[0][t] < 0.1f * all->moved[1][t]) weak |= 1u << t;
    return weak;
}

enum { SAME, FADES, OTHER, CURED, MUTE, STOPPED, ENDS };
static const char *const ENDING[ENDS] = {"no difference in any block", "a difference that is gone at the end", "still different at the end, all tracks heard", "repaired and all tracks heard", "a track or the output silent at the end", "the program stops"};

QUIET static int flipped(const fault_t *f, int bit, result_t *all)
{
    memset(all, 0, sizeof *all);
    fflush(stdout);
    pid_t child = fork();
    if (!child) { alarm(20); episode(f, 0.0f, bit, 0, all); _exit(0); }
    int status = 0;
    waitpid(child, &status, 0);
    if (!all->done) return all->missing ? -1 : STOPPED;
    uint32_t heals = 0;
    for (uint32_t k = 0; k < KINDS; k++) heals += all->heals[k][0] + all->heals[k][1];
    if (silent_tracks(all)) return MUTE;
    return heals ? CURED : !all->others ? SAME : all->apart ? OTHER : FADES;
}

QUIET static int flips(uint32_t throws)
{
    result_t *all = mmap(0, sizeof *all, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
    printf("rig %u bytes, places planted %u\n", (unsigned)sizeof(snd_rig_t), faults - 1u);
    for (uint32_t set = 0; set < SETS; set++) {
        settle(set);
        uint32_t places = 0, weak = 0, none = 0, ends[ENDS] = {0}, by[33] = {0};
        unsigned long samples = 0, sum = 0;
        printf("%s\n", set ? "with drive, filter, colour and crush on the tracks:" : "without effects on the tracks:");
        for (uint32_t n = 0; n < faults; n++) {
            fault_t f = fault[n];
            if (f.track == ALL) continue;
            if (flipped(&f, LOOK, all) < 0 || !all->done) { printf("  %s: no such sound\n", f.name); continue; }
            places++;
            uint32_t mask = all->mask;
            float was = all->was;
            for (uint32_t k = 0; k < 33; k++) { by[k] += all->sampled[k] ? 1u : 0u; samples += all->sampled[k]; sum += (unsigned long)k * all->sampled[k]; }
            if (!mask) none++;
            for (uint32_t bit = 0; bit < 32; bit++) if (mask >> bit & 1u) {
                int end = flipped(&f, (int)bit, all);
                weak++;
                if (end >= 0) ends[end]++;
                snd_bits_t to = {.f = was};
                to.u ^= 1u << bit;
                if (end == MUTE || end == STOPPED) printf("  %s, bit %u: %g becomes %g, %s\n", f.name, bit, (double)was, (double)to.f, ENDING[end]);
            }
        }
        printf("%u places of 32 bits: %u single bits break the value they hold at the strike, %u places have none; over time %.3f bits a place\n", places, weak, none, samples ? (double)sum / (double)samples : 0.0);
        for (uint32_t e = 0; e < ENDS; e++) printf("  %u: %s\n", ends[e], ENDING[e]);
        uint32_t dice = 77, any[ENDS] = {0};
        for (uint32_t n = 0; n < throws; n++) {
            dice = dice * 1664525u + 1013904223u;
            uint32_t at = (uint32_t)((uint64_t)dice * (sizeof(snd_rig_t) / 4u) >> 32) * 4u;
            dice = dice * 1664525u + 1013904223u;
            fault_t f = {.track = SHARED, .source = 0, .how = IN_RIG, .at = at};
            int end = flipped(&f, (int)(dice >> 27), all);
            if (end >= 0) any[end]++;
        }
        printf("%u random single bits anywhere in the sound engine's state:\n", throws);
        for (uint32_t e = 0; e < ENDS; e++) printf("  %u: %s\n", any[e], ENDING[e]);
    }
    return 0;
}

QUIET int main(int count, char **word)
{
    uint32_t values = count > 1 ? 1u : VALUES;
    setvbuf(stdout, 0, _IOLBF, 0);
    for (uint32_t j = 0; j < SND_JOBS; j++) { wrote[j] = calloc(1, ROOM); read_[j] = calloc(1, ROOM); }
    orders();
    fill();
    sends_on = 1;
    if (count > 1 && !strcmp(word[1], "flips")) return flips(count > 2 ? (uint32_t)atoi(word[2]) : 4000u);
    result_t *all = mmap(0, sizeof *all, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
    uint32_t reached[KINDS][VALUES][2] = {{{0}}}, beside[KINDS][2] = {{0}}, pairs[2] = {0, 0}, clash[2] = {0, 0}, counter = 0, others[VALUES] = {0}, moved = 0, runs = 0, lasting = 0, silent = 0, lost = 0, unreached = 0, incomplete = 0, far = 0, quiet = 0, leaked = 0, twins = 0;
    uint32_t good = 0, healthy = 0, vain = 0, dumb = 0, harmless = 0;
    static uint8_t healed_of[MOST], cured[MOST];
    static struct { char what[200]; uint32_t blocks, cases, shapes; char faults[200]; } cause[64];
    uint32_t causes = 0, explained = 0, unexplained = 0, by_shapes = 0, equal = 0, rescued = 0, never_read = 0, harmful = 0;
    for (uint32_t set = 0; set < SETS; set++) {
        settle(set);
        for (uint32_t t = 0; t < SND_TRACKS; t++) twins += (uint32_t)bus_differs(t);
        printf("%s\n", set ? "with drive, filter, colour and crush on the tracks:" : "without effects on the tracks:");
        printf("snd_rig_crowd ran %u times, crowded in %u of them before the faults\n", crowds, crowds_seen);
        for (uint32_t f = 0; f < faults; f++) for (uint32_t v = 0; v < values; v++) {
            uint32_t heals = 0, last = 0, still = 0, differ = 0, whose = 0, out = 0, meets = 0, weak = 0;
            float least = 1e9f;
            char met[96] = "";
            for (uint32_t odd = 0; odd < 2; odd++) {
                memset(all, 0, sizeof *all);
                fflush(stdout);
                pid_t child = fork();
                if (!child) { episode(&fault[f], VALUE[v], PLANT, odd, all); _exit(0); }
                int status = 0;
                waitpid(child, &status, 0);
                runs++;
                if (!all->done) { lost++; printf("  %s, %s: %s %d\n", fault[f].name, CALLED[v], all->missing ? "no such sound" : "ended by signal", WTERMSIG(status)); continue; }
                uint32_t own = 0;
                for (uint32_t k = 0; k < KINDS; k++) for (uint32_t s = 0; s < 2; s++) { heals += all->heals[k][s]; reached[k][v][s] += all->heals[k][s]; beside[k][s] += all->beside[k][s]; if ((int)k == fault[f].track) own += all->heals[k][s]; }
                for (uint32_t s = 0; s < 2; s++) { pairs[s] += all->pairs[s]; clash[s] += all->clash[s]; meets += all->clash[s]; }
                if (meets && !met[0]) memcpy(met, all->met, sizeof met);
                counter += all->counter;
                far += all->wrote_far;
                if (own) { healed_of[f] = 1; if (!all->still) cured[f] = 1; }
                if (all->last > last) last = all->last;
                uint32_t least_kind = 0;
                float least_loud = 1e9f;
                for (uint32_t phase = 0; phase < 3; phase++) for (uint32_t k = 0; k < HEARD_KINDS; k++) if (all->used && all->loud[phase][k] >= 0.0f && all->loud[phase][k] < least_loud) { least_loud = all->loud[phase][k]; least_kind = k; }
                int loud_enough = least_loud >= 0.9f;
                if (all->use_heals) {
                    loud_enough = !all->use_late;
                    for (uint32_t k = 0; k < HEARD_KINDS; k++) if (all->loud[2][k] >= 0.0f && all->loud[2][k] < 0.5f) loud_enough = 0;
                }
                int clean = all->used && loud_enough && !all->use_out && (all->gap <= 0.001f || all->use_heals);
                static const char *const part_name[HEARD_KINDS] = {"bass", "lead", "stab", "pad", "drums", "output", "echo and room", "shimmer"};
                equal += (uint32_t)(clean && all->gap <= 0.001f);
                rescued += (uint32_t)(clean && all->gap > 0.001f);
                never_read += (uint32_t)(clean && !all->read_after);
                harmful += (uint32_t)(all->used && !clean);
                if (all->used) printf("  %s %s, %s, %s: %s, after switching on %s, %u repairs, %u broken samples, largest difference at the end %.5f of the loudest (%s), weakest %.2f (%s)%s\n", clean ? "harmless:" : "NOT HARMLESS:", fault[f].name, CALLED[v], odd ? "other page" : "one page", all->read_first ? "read before" : "not read before", all->read_after ? "read" : "not read", all->use_heals, all->use_out, (double)all->gap, part_name[(uint32_t)all->gap_of], (double)least_loud, part_name[least_kind], all->use_still ? ", value still broken" : "");
                if (all->used && (!clean || all->use_heals)) for (uint32_t k = 0; k < HEARD_KINDS; k++) if ((all->loud[0][k] >= 0.0f && all->loud[0][k] < 0.9f) || (all->loud[1][k] >= 0.0f && all->loud[1][k] < 0.9f) || (all->loud[2][k] >= 0.0f && all->loud[2][k] < 0.9f)) printf("    %s against the twin: %.2f before the switch, %.2f after it, %.2f after all keys were let go and struck again\n", part_name[k], (double)all->loud[0][k], (double)all->loud[1][k], (double)all->loud[2][k]);
                still += all->still && !clean;
                uint32_t apart = all->others;
                int shapes_only = 0;
                if (apart && fault[f].track >= 0 && fault[f].track < SHARED) {
                    uint32_t first[KINDS], at = ~0u;
                    memcpy(first, all->first, sizeof first);
                    char what[200] = "";
                    for (uint32_t t = 0; t < SND_TRACKS; t++) if (first[t] && first[t] < at) at = first[t];
                    result_t saved = *all;
                    memset(all, 0, sizeof *all);
                    memcpy(all->first, first, sizeof first);
                    child = fork();
                    if (!child) { cause_at = at; episode(&fault[f], VALUE[v], PLANT, odd, all); _exit(0); }
                    waitpid(child, &status, 0);
                    for (uint32_t t = 0; t < SND_TRACKS; t++) if (all->cause[t][0] && !what[0]) snprintf(what, sizeof what, "%s", all->cause[t]);
                    *all = saved;
                    if (!what[0]) { snprintf(what, sizeof what, "not found"); unexplained += apart; } else explained += apart;
                    shapes_only = named(&fault[f], "shapes.") && strstr(what, "shapes.") != 0;
                    if (shapes_only) by_shapes += apart;
                    uint32_t c = 0;
                    while (c < causes && strcmp(cause[c].what, what)) c++;
                    if (c < 64) {
                        if (c == causes) { causes++; snprintf(cause[c].what, sizeof cause[c].what, "%s", what); }
                        cause[c].blocks += apart; cause[c].cases++;
                        size_t used = strlen(cause[c].faults);
                        if (!strstr(cause[c].faults, fault[f].name) && used + strlen(fault[f].name) + 3u < sizeof cause[c].faults) snprintf(cause[c].faults + used, sizeof cause[c].faults - used, "%s%s", used ? ", " : "", fault[f].name);
                    }
                }
                differ += shapes_only ? 0u : apart;
                whose |= all->whose;
                out += all->broken_out;
                for (uint32_t t = 0; t < KINDS; t++) {
                    if (all->moved[1][t] < 0.05f) continue;
                    float share = all->moved[0][t] / all->moved[1][t];
                    if (share < 0.1f) weak |= 1u << t;
                    if ((int)t == (fault[f].track < 0 ? SHARED : fault[f].track) && share < least) least = share;
                }
            }
            int own_track = fault[f].track >= 0 && fault[f].track < SHARED;
            if (own_track) others[v] += differ; else if (fault[f].track == SHARED) moved += differ != 0;
            quiet += !heals;
            leaked += out != 0;
            int stays = still || last > WATCH - 100u;
            lasting += (uint32_t)stays;
            silent += weak != 0;
            if (heals && !stays && !weak) good++;
            if (!heals && !stays && !weak) healthy++;
            if (heals && (stays || weak)) vain++;
            if (!heals && weak) dumb++;
            if (!heals && stays && !weak) harmless++;
            if (meets || stays || weak || out || (own_track && differ))
                printf("  %s, %s: %u repairs, last in block %u%s, moves %.2f of its twin%s%s, silent tracks %02x, other tracks differ in %u blocks (%02x), broken samples out %u, %u overlaps %s\n", fault[f].name, CALLED[v], heals, last, still ? ", value stays broken" : "", least < 1e9f ? least : -1.0f, weak ? ", SILENT" : "", heals ? "" : ", never noticed", weak, differ, whose, out, meets, met);
        }
    }
    for (uint32_t f = 0; f < faults; f++) if (fault[f].with && !cured[f]) { if (healed_of[f]) { incomplete++; printf("the repair leaves %s broken\n", fault[f].name); } else { unreached++; printf("the repair of %s was never seen\n", fault[f].name); } }
    static const char *const kind[KINDS] = {"bass", "lead", "stab", "pad", "drums", "shared"};
    for (uint32_t k = 0; k < KINDS; k++) {
        printf("repair of %s:", kind[k]);
        for (uint32_t v = 0; v < values; v++) { printf(" %s %u/%u,", CALLED[v], reached[k][v][0], reached[k][v][1]); unreached += !reached[k][v][0] + !reached[k][v][1]; }
        printf(" pairs beside it %u/%u\n", beside[k][0], beside[k][1]);
        if (k != SHARED) unreached += !beside[k][0] + !beside[k][1];
    }
    printf("%u faults, %u runs, twins differed before the faults: %u\n", faults, runs, twins);
    printf("of %u cases: %u repaired and heard again, %u repaired in vain, %u passed by themselves, %u never repaired and a track or the output silent, %u never repaired and the value still broken but all tracks heard; %u never noticed\n", runs / 2u, good, vain, healthy, dumb, harmless, quiet);
    for (uint32_t s = 0; s < 2; s++) printf("position %u: %u pairs that may run side by side, %u overlaps\n", s, pairs[s], clash[s]);
    printf("two repairs counting at once: %u, writes to a global %u\n", counter, far);
    printf("blocks in which another track differed after a fault in one track:");
    for (uint32_t v = 0; v < values; v++) printf(" %s %u,", CALLED[v], others[v]);
    printf(" cases in which a shared fault moved a track: %u\n", moved);
    for (uint32_t c = 0; c < causes; c++) printf("%u blocks in %u runs because another track reads %s: %s\n", cause[c].blocks, cause[c].cases, cause[c].what, cause[c].faults);
    printf("other tracks: %u blocks with a cause, %u without, %u of them the loop shapes which tracks share by design\n", explained, unexplained, by_shapes);
    printf("runs whose value stays broken without a repair: %u equal to the twin after it is switched on (within 0.001 of the loudest), %u repaired then and heard, %u not harmless; %u of the harmless are not read even then\n", equal, rescued, harmful, never_read);
    printf("cases that stay broken %u, with a silent track or output at the end %u, with broken samples in the output %u; repairs that leave their value broken %u, unreached %u, without a sound or ended %u\n", lasting, silent, leaked, incomplete, unreached, lost);
    if (!pairs[0] || !pairs[1]) return 64;
    return (clash[0] || clash[1] || far || twins) | (others[0] || others[1] || others[2] ? 2 : 0) | (unreached || lost ? 4 : 0) | (lasting || silent || incomplete ? 8 : 0) | (harmful ? 16 : 0);
}

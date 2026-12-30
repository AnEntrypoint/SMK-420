/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#ifndef SND_RARE
#define SND_RARE __attribute__((noinline, section(".text.rare")))
#endif
static void hands_took(uint32_t part);
#define HANDS_TOOK(part) hands_took(part)
#include "../../instrument/controls/lights.h"
#include "../../instrument/controls/ways.h"
#include "../../instrument/controls/heard.h"

static int jobs_stuck(uint32_t core);
static void job_timed(snd_rig_t *r, uint32_t job, uint32_t core);
#define SND_FENCE() fm1_aw_fence()
#define SND_LOAD(at) (*(at))
#define SND_STORE(at, value) (*(at) = (value))
#define SND_ARRIVE() SND_FENCE()
#define SND_PAUSE() fm1_aw_relax()
#define SND_STUCK(core) jobs_stuck(core)
#define SND_JOB_RUN(rig, job, core) job_timed(rig, job, core)
#include "../../instrument/sound/jobs.h"

enum { TAPE_BYTES = 66400 };
enum { REST_BLOCKS = 8 };
enum { COST_LEAD, COST_STAB, COST_PAD, COST_BASS, COST_DRUMS, COST_WAIT, COST_MIX, COST_WHOLE, COST_HANDS, COST_EFFECTS, COST_FAR, COSTS };
_Static_assert(CTL == SND_BLOCK, "one block size");

static snd_rig_t rig __attribute__((aligned(32)));
static uint8_t rig_tape[TAPE_BYTES] __attribute__((section(".pool"), aligned(4)));
static int16_t rig_room[SND_REVERB_WORDS] __attribute__((section(".low"), aligned(4)));
static float rig_left[SND_BLOCK], rig_right[SND_BLOCK], rig_master;
static instrument_t instrument __attribute__((section(".pool"), aligned(4)));
static wheel_t bend_wheel, up_wheel;
static struct { uint32_t since_ms; uint8_t known, rests, down, side; } pedal;
enum { PEDAL_LOW = 150, PEDAL_HIGH = 870, PEDAL_STANDS_MS = 50 };
static uint8_t rig_ready;
static volatile uint8_t instrument_rests;
static uint8_t resting;
static float said_last[2];
volatile struct { uint32_t blocks, most[COSTS], sum[COSTS]; } instrument_cost __attribute__((used));
volatile struct { uint32_t most[HANDS_PARTS], sum[HANDS_PARTS], worst[HANDS_PARTS], now[HANDS_PARTS], whole; } hands_cost __attribute__((used));
static uint32_t hands_since;
volatile struct { uint32_t twice, never, unread; } jobs_count __attribute__((used));
volatile uint32_t blocks_mended __attribute__((used));

static void cost_put(uint32_t which, uint32_t took)
{
    instrument_cost.sum[which] += took;
    if (took > instrument_cost.most[which]) instrument_cost.most[which] = took;
}

static void cost_add(uint32_t which, uint32_t since) { cost_put(which, fm1_ticks() - since); }

static void hands_took(uint32_t part)
{
    uint32_t now = fm1_ticks(), took = now - hands_since;
    hands_since = now;
    hands_cost.sum[part] += took;
    hands_cost.now[part] = took;
    if (part == HANDS_WAYS) {
        uint32_t whole = 0;
        for (uint32_t p = 0; p < HANDS_PARTS; p++) whole += hands_cost.now[p];
        if (whole > hands_cost.whole) { hands_cost.whole = whole; for (uint32_t p = 0; p < HANDS_PARTS; p++) hands_cost.worst[p] = hands_cost.now[p]; }
    }
    if (took > hands_cost.most[part]) hands_cost.most[part] = took;
}

static void clock_sends(uint32_t ports, uint32_t packet)
{
    uint32_t pulse = packet >> 8 == 0xF8u;
    if (ports & PORT_JACK) smo_put(packet);
    uint32_t ie = fm1_icfg();
    fm1_irq_off();
    if (ports & PORT_RADIO) mel_ble_sync(packet, pulse);
    if (!(instrument.out.hears & PORT_USB) && usb_midi_out_ready() && rt_w - rt_r < (pulse ? RTQ - 4u : RTQ)) {
        midi_rt_q[rt_w % RTQ] = packet;
        RING_PUBLISH();
        rt_w++;
    }
    fm1_icfg_set(ie);
}

enum { WAY_JACK, WAY_USB, WAY_RADIO, WAYS = WAY_RADIO + BLE_LINKS };
static way_t way[WAYS] __attribute__((aligned(4)));

static int jack_ready(void *self) { (void)self; return trs_out && !smo.dead; }
static uint32_t jack_room(void *self) { (void)self; return (SMO_RING - (smo.w - smo.r)) / 3u; }
static int jack_put(void *self, uint32_t packet) { (void)self; smo_put(packet); return 1; }
static int cable_ready(void *self) { (void)self; return usb_midi_out_ready() && !midi_usb_deaf; }
static uint32_t cable_room(void *self) { (void)self; return MQ - (mo_w - mo_r); }
static int cable_put(void *self, uint32_t packet) { (void)self; midi_out_q[mo_w % MQ] = packet; RING_PUBLISH(); mo_w++; return 1; }
static uint32_t radio_link(void *self) { return (uint32_t)(uintptr_t)self; }
static int radio_ready(void *self) { return mb.on && mb.ln[radio_link(self)].ready; }
static uint32_t radio_room(void *self) { const struct mb_link *l = &mb.ln[radio_link(self)]; return MBQ - (l->tw - l->tr); }
static int radio_put(void *self, uint32_t packet) { return mel_ble_emit_to(packet, 1u << radio_link(self)); }
static const way_out_t WAY_OUT[] = {
    [WAY_JACK] = {jack_ready, jack_room, jack_put, 0}, [WAY_USB] = {cable_ready, cable_room, cable_put, 0},
    [WAY_RADIO] = {radio_ready, radio_room, radio_put, 0},
#if BLE_LINKS > 1
    [WAY_RADIO + 1] = {radio_ready, radio_room, radio_put, (void *)1},
#endif
};
_Static_assert(sizeof WAY_OUT / sizeof WAY_OUT[0] == WAYS, "every way out has its book");

static void ways_send(uint32_t ports, uint32_t packet)
{
    uint32_t ie = fm1_icfg();
    fm1_irq_off();
    for (uint32_t n = 0; n < WAYS; n++) if (ports & (n == WAY_JACK ? PORT_JACK : n == WAY_USB ? PORT_USB : PORT_RADIO)) way_sends(&way[n], &WAY_OUT[n], packet);
    fm1_icfg_set(ie);
}

static void sysex_heard(uint32_t port, uint8_t byte) { if (port < LINK_PORTS) link_in_byte(&instrument.link_in[port], byte); }

static void link_looks(void)
{
    link_t *l = &instrument.link;
    uint32_t up = usb_midi_out_ready() ? 1u : 0u;
    l->room[0] = cable_room(0);
    for (uint32_t n = 0; n < BLE_LINKS; n++) {
        void *self = (void *)(uintptr_t)n;
        if (radio_ready(self)) up |= 2u << n;
        l->room[1u + n] = radio_room(self);
    }
    l->up = (uint8_t)up;
}

static void link_pays(void)
{
    link_t *l = &instrument.link;
    uint32_t ie = fm1_icfg();
    fm1_irq_off();
    static uint8_t leaves_out;
    for (; l->r != l->w; l->r++) {
        uint32_t packet = l->packet[l->r % LINK_QUEUE], port = l->to[l->r % LINK_QUEUE], kind = packet & 15u, needs = (packet >> 8 & 255u) == 0xF0u ? 4u : 1u;
        const way_out_t *o = &WAY_OUT[port ? WAY_RADIO + port - 1u : WAY_USB];
        if (port > BLE_LINKS || !o->ready(o->self)) continue;
        if (needs == 4u) leaves_out = 0;
        if (kind >= 4u && kind <= 7u && leaves_out) continue;
        if (o->room(o->self) < needs) {
            if (port == l->port) break;
            leaves_out = kind >= 4u && kind <= 7u;
            continue;
        }
        o->put(o->self, packet);
    }
    fm1_icfg_set(ie);
}

static void ways_pay(void)
{
    uint32_t ie = fm1_icfg();
    fm1_irq_off();
    for (uint32_t n = 0; n < WAYS; n++) way_pays(&way[n], &WAY_OUT[n]);
    fm1_icfg_set(ie);
}

static void instrument_sends(void *self, uint32_t ports, uint32_t tick, uint8_t byte)
{
    static uint32_t packet, have;
    (void)self;
    (void)tick;
    if (byte >= 0xF8u) { clock_sends(ports, 0xFu | (uint32_t)byte << 8); return; }
    if (byte & 0x80u) { packet = (uint32_t)byte >> 4 | (uint32_t)byte << 8; have = 1; return; }
    packet |= (uint32_t)byte << (8u + 8u * have);
    if (++have < 3u) return;
    ways_send(ports, packet);
}

static void instrument_start(void)
{
    snd_rig_start(&rig, rig_tape, TAPE_BYTES, rig_room);
    instrument_begin(&instrument, &rig, instrument_sends, 0);
    wheel_start(&bend_wheel, BEND_MIDDLE, BEND_LOW, BEND_HIGH);
    wheel_start(&up_wheel, 0, UP_TOP, UP_REST);
    smk_pad_key = SMK_PK_NONE;
    rig_ready = 1;
}

static void pedal_turn(uint32_t raw)
{
    uint32_t side = raw < PEDAL_LOW ? 1u : raw > PEDAL_HIGH ? 2u : 0u;
    if (side != pedal.side) { pedal.side = (uint8_t)side; pedal.since_ms = instrument.ms; }
    int stands = instrument.ms - pedal.since_ms >= PEDAL_STANDS_MS;
    if (!pedal.known && side && stands) { pedal.known = 1; pedal.rests = (uint8_t)side; }
    if (!pedal.known) return;
    if (side == pedal.rests || (!side && stands)) pedal.down = 0;
    else if (side) pedal.down = 1;
    instrument_pedal(&instrument, pedal.down);
}

static int instrument_plays(void) { return loops_playing(&instrument.loops) || instrument.loops.take != NO_PAD; }

static void instrument_note(uint32_t channel, uint32_t note, uint32_t velocity)
{
    if (channel < SND_KINDS) {
        if (velocity) snd_part_on(&rig.part[channel], note, velocity);
        else snd_part_off(&rig.part[channel], note);
    } else if (channel == SND_TRACK_DRUMS && velocity && note >= 36u && note < 36u + SND_DRUMS) snd_rig_hit(&rig, note - 36u, velocity);
}

_Static_assert(HEARD_PARTS == SND_KINDS, "every part has its notes");
enum { FROM_USB = 1, FROM_JACK = 2, FROM_RADIO = 3 };
static heard_t heard;
static void heard_ends(void *self, uint32_t part, uint32_t note) { (void)self; snd_part_off(&rig.part[part], note); }

static void links_lost(void)
{
    static uint8_t cable_was;
    uint8_t cable = (uint8_t)(usb_midi_out_ready() != 0);
    if (!cable && (cable_was || heard_from(&heard, FROM_USB))) midi_usb_lost = 1;
    cable_was = cable;
    if (midi_usb_lost) { midi_usb_lost = 0; heard_lost(&heard, FROM_USB, mi_w, heard_ends, 0); }
    if (midi_ble_lost) { midi_ble_lost = 0; heard_lost(&heard, FROM_RADIO, mi_w, heard_ends, 0); }
}

static void instrument_events(void)
{
    static uint64_t keys_were;
    if (instrument.acting) act_ends(&instrument);
    links_lost();
    link_looks();
    HANDS_TOOK(HANDS_LINKS);
    uint32_t published = mi_r, lag = 0;
    for (uint32_t left = MIQ; left; left--) {
        uint32_t read = published + lag;
        if (read == mi_w) break;
        uint32_t at = read % MIQ, packet = midi_in_q[at], status = packet >> 8 & 255u, note = packet >> 16 & 127u, value = packet >> 24 & 127u, from = midi_in_source[at];
        uint32_t occupancy = mi_w - read;
        if (++lag >= 8u || occupancy + lag >= MIQ - 16u) { published = read + 1u; mi_r = published; RING_PUBLISH(); lag = 0; }
        if (heard_stale(&heard, from, read)) continue;
        if ((status & 0xE0u) == 0x80u && (status & 15u) < HEARD_PARTS) heard_note(&heard, from, status & 15u, note, (status & 0x10u) ? value : 0u);
        if ((status & 0xF0u) == 0x90u && value && (status & 15u) == SND_TRACK_DRUMS) instrument.drum_ms = fm1_ms ? fm1_ms : 1u;
        if ((status & 0xE0u) == 0x80u) instrument_note(status & 15u, note, (status & 0x10u) ? value : 0u);
        else if (status >= 0xF2u) link_in_midi(&instrument.follow, from == FROM_RADIO ? PORT_RADIO : PORT_USB, status, note, value);
        else if ((status & 0xF0u) == 0xB0u && (status & 15u) < SND_TRACKS) {
            if ((note == 120u || note >= 123u) && (status & 15u) < HEARD_PARTS) heard_part_off(&heard, from, status & 15u, heard_ends, 0);
            if (note == 91u) snd_rig_set(&rig, status & 15u, SND_TRACK_REVERB, (int32_t)value << 7);
            if (note == 93u) snd_rig_set(&rig, status & 15u, SND_TRACK_DELAY, (int32_t)value << 7);
            if (note == 74u) snd_rig_set(&rig, status & 15u, SND_FILTER, (int32_t)value << 7);
            if (note == 71u) snd_rig_set(&rig, status & 15u, SND_RESONANCE, (int32_t)value << 7);
            if (note == 75u) snd_rig_set(&rig, status & 15u, SND_TRACK_DRIVE, (int32_t)value << 7);
        }
    }
    if (lag) { mi_r = published + lag; RING_PUBLISH(); }
    if (midi_in_overflow) {
        for (uint32_t k = 0; k < SND_KINDS; k++) snd_part_all_off(&rig.part[k]);
        memset(&heard, 0, sizeof heard);
        mi_r = mi_w;
        midi_in_overflow = 0;
    }
    instrument.outside = (uint8_t)heard_any(&heard);
    HANDS_TOOK(HANDS_MIDI);
    static uint32_t buttons_were, unheard;
    uint32_t ie = fm1_icfg();
    fm1_irq_off();
    uint64_t keys = fm1_in.keys;
    uint32_t buttons = fm1_in.buttons;
    int32_t turned[CONTROL_KNOBS];
    for (uint32_t e = 0; e < CONTROL_KNOBS; e++) { turned[e] = smk_turned[e]; smk_turned[e] = 0; }
    fm1_icfg_set(ie);
    if (question.asks) unheard |= buttons & ~buttons_were;
    for (uint32_t moved = (buttons ^ buttons_were) & ~(unheard & (buttons | buttons_were)); moved; moved &= moved - 1u) {
        uint32_t b = (uint32_t)__builtin_ctz(moved);
        instrument_button(&instrument, b, (int)(buttons >> b & 1u));
    }
    unheard &= buttons;
    buttons_were = buttons;
    for (uint32_t e = 0; e < CONTROL_KNOBS; e++) if (turned[e]) instrument_turn(&instrument, e, turned[e]);
    for (int32_t pad; (pad = smk_pad_take()) >= 0;) instrument_pad(&instrument, (uint32_t)pad >> 8, (uint32_t)pad & 127u);
    for (uint64_t moved = keys ^ keys_were; moved; moved &= moved - 1u) {
        uint32_t k = (uint32_t)moved ? (uint32_t)__builtin_ctz((uint32_t)moved) : 32u + (uint32_t)__builtin_ctz((uint32_t)(moved >> 32));
        instrument_key(&instrument, k, keys >> k & 1u ? fm1_in.key_vel[k] : 0u);
    }
    keys_were = keys;
    if (fm1_in.adc_ok > 64u) {
        for (uint32_t f = 0; f < CONTROL_FADERS; f++) instrument_fader(&instrument, f, (uint32_t)fm1_in.fader[f] << 3);
        instrument_bend(&instrument, wheel_bend(&bend_wheel, fm1_in.wheel[0], fm1_ms));
        pedal_turn(fm1_in.pedal);
        instrument_wheel(&instrument, wheel_up(&up_wheel, fm1_in.wheel[1]));
    }
    HANDS_TOOK(HANDS_KEYS);
}

enum { JOBS_STUCK_US = 2000 };
static snd_jobs_t jobs __attribute__((aligned(32)));
static uint32_t job_spent[2][SND_TRACKS + 1], jobs_since;

static int jobs_stuck(uint32_t core)
{
    return !core && (fm1_core1_fault.count || fm1_ticks() - jobs_since >= JOBS_STUCK_US * FM1_TICKS_PER_US);
}

static void job_timed(snd_rig_t *r, uint32_t job, uint32_t core)
{
    uint32_t since = fm1_ticks();
    snd_job_run(r, job, core);
    uint32_t tracks = snd_job_tracks(job), at = job == SND_JOB_PARTS_OPEN ? SND_STAB : tracks ? (uint32_t)__builtin_ctz(tracks) : SND_TRACKS + 1u;
    if (at <= SND_TRACKS && core < 2u) job_spent[core][at] += fm1_ticks() - since;
}

static void instrument_far(void *context)
{
    (void)context;
    snd_jobs_run(&rig, &jobs, 1);
}

static void jobs_paid(void)
{
    static const uint8_t COST_OF[SND_TRACKS + 1] = {[SND_BASS] = COST_BASS, [SND_LEAD] = COST_LEAD, [SND_STAB] = COST_STAB, [SND_PAD] = COST_PAD, [SND_TRACK_DRUMS] = COST_DRUMS, [SND_TRACKS] = COST_EFFECTS};
    uint32_t far = 0;
    for (uint32_t t = 0; t <= SND_TRACKS; t++) far += job_spent[1][t];
    cost_put(COST_FAR, far);
    for (uint32_t t = 0; t <= SND_TRACKS; t++) {
        cost_put(COST_OF[t], job_spent[0][t] + job_spent[1][t]);
        job_spent[0][t] = job_spent[1][t] = 0;
    }
}

static void far_lost(int32_t *out, uint32_t n)
{
    snd_jobs_rest(&rig, &jobs);
    uint32_t lost = snd_jobs_lost(&jobs);
    for (uint32_t t = 0; t < SND_TRACKS; t++) if (lost >> t & 1u) snd_rig_heal_track(&rig, t, n);
    if (lost >> SND_TRACKS & 1u) snd_rig_heal_shared(&rig);
    for (uint32_t i = 0; i < n; i++) for (uint32_t side = 0; side < 2u; side++) out[2u * i + side] = (int32_t)(said_last[side] * (float)(n - 1u - i) / (float)n);
    said_last[0] = said_last[1] = rig_master = 0.0f;
}

static int32_t inputs_heard[2u * SND_BLOCK] __attribute__((section(ZEROED_AT_START), aligned(4)));
static uint32_t inputs_routed;

static void inputs_take(void)
{
    uint32_t through = mc_there(&instrument) ? 0u : instrument.inputs_fx;
    float unity = 1.0f / (8388352.0f * 0.35f);
    if (through && !inputs_routed) memset(inputs_heard, 0, sizeof inputs_heard);
    inputs_routed = through;
    snd_rig_take(&rig, inputs_heard, through & 1u ? unity : 0.0f, through & 2u ? unity : 0.0f);
}

static void instrument_block(int32_t *out, uint32_t n)
{
    if (!instrument_rests) resting = 0;
    if (!rig_ready || resting >= REST_BLOCKS) { memset(out, 0, 2u * n * sizeof *out); rig_master = said_last[0] = said_last[1] = 0.0f; inputs_routed = 0; return; }
    if (instrument_rests) resting++;
    uint32_t whole = fm1_ticks(), since;
    hands_since = whole;
    snd_jobs_early(&jobs);
    HANDS_TOOK(HANDS_EARLY);
    int far = audio_worker_submit(instrument_far, 0);
    snd_rig_early(&rig, far);
    HANDS_TOOK(HANDS_SUBMIT);
    instrument_events();
    HANDS_TOOK(HANDS_EVENTS);
    hands_took(HANDS_COME);
    instrument_run(&instrument, fm1_ms, n);
    ways_pay();
    link_pays();
    hands_took(HANDS_WAYS);
    cost_add(COST_HANDS, whole);
    snd_rig_beside(&rig, (hands_since - whole + FM1_TICKS_PER_US - 1u) / FM1_TICKS_PER_US);
    snd_rig_crowd(&rig);
    snd_jobs_go(&jobs);
    jobs_since = fm1_ticks();
    int all = (int)snd_jobs_run(&rig, &jobs, 0);
    since = fm1_ticks();
    int whole_rig = !far || audio_worker_join();
    if (whole_rig && !all) snd_jobs_rest(&rig, &jobs);
    cost_add(COST_WAIT, since);
    jobs_paid();
    if (!whole_rig) { far_lost(out, n); cost_add(COST_WHOLE, whole); return; }
    uint32_t twice = 0, never = 0, unread = 0;
    snd_jobs_count(&jobs, &twice, &never, &unread);
    jobs_count.twice += twice;
    jobs_count.never += never;
    jobs_count.unread += unread;
    since = fm1_ticks();
    inputs_take();
    snd_rig_mix_apart(&rig, rig_left, rig_right, n);
    cost_add(COST_MIX, since);
    float target = gain_of(instrument.now.value[0][J_OUTPUT]) * (8388352.0f * 0.35f) * (float)(REST_BLOCKS - resting) * (1.0f / (float)REST_BLOCKS), step = (target - rig_master) * (1.0f / (float)SND_BLOCK);
    blocks_mended += snd_rig_put(rig_left, rig_right, out, said_last, rig_master, step, n);
    rig_master = target;
    cost_add(COST_WHOLE, whole);
    instrument_cost.blocks++;
}

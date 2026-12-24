#include "test_homes.h"
static uint16_t kit_echo[SND_KITS][3];
#define KIT_ECHO kit_echo
#include "lights.h"
#include "../screen/far.h"
#include <stdio.h>
#include <stdlib.h>

static instrument_t in;
static snd_rig_t rig;
static uint8_t tape[66400];
static int16_t room[SND_REVERB_WORDS];
static uint32_t ms_whole, frames, checks, bad, sent_count, sent_tick[64];
static uint8_t sent_byte[64];
static float left[SND_BLOCK], right[SND_BLOCK];
static screen_far_t au_shown;
static screen_view_t au_view;
static far_t au_far;
#define EXPECT(what, that) do { checks++; if (!(that)) { bad++; printf("FAIL line %d: %s\n", __LINE__, what); } } while (0)

static void sent(void *self, uint32_t ports, uint32_t tick, uint8_t byte)
{
    (void)self;
    if (!(ports & PORT_JACK) || sent_count >= 64u) return;
    sent_tick[sent_count] = tick;
    sent_byte[sent_count++] = byte;
}
static void turn(void)
{
    instrument_run(&in, ms_whole, SND_BLOCK);
    snd_rig_block(&rig, left, right, SND_BLOCK);
    frames += SND_BLOCK;
    ms_whole = (uint32_t)((uint64_t)frames * 17u / 750u);
}
static void wait(uint32_t ms) { for (uint32_t until = ms_whole + ms; ms_whole < until;) turn(); }
static void fresh(void)
{
    memset(&rig, 0, sizeof rig);
    snd_rig_start(&rig, tape, sizeof tape, room);
    instrument_begin(&in, &rig, sent, 0);
    ms_whole = frames = 0;
    wait(1000);
    sent_count = 0;
}
static void tap_pad(uint32_t pad) { instrument_pad(&in, pad, 100); wait(30); instrument_pad(&in, pad, 0); }
static void key(uint32_t k, uint32_t held) { instrument_key(&in, k, 100); wait(held); instrument_key(&in, k, 0); }
static void beat_loop(uint32_t pad)
{
    tap_pad(pad);
    for (uint32_t n = 0; n < 4; n++) { key(0, 60); wait(440); }
    tap_pad(pad);
    EXPECT("a loop to work on", loop_full(&in.loops.loop[pad]));
}

static void waits_are_exact(void)
{
    fresh();
    in.ms = 5000;
    instrument_button(&in, OUT, 1);
    in.ms = 5000 + HOLD_MS - 1;
    instrument_button(&in, OUT, 0);
    EXPECT("a tap on OUT stays", in.route.out);
    fresh();
    in.ms = 5000;
    instrument_button(&in, OUT, 1);
    in.ms = 5000 + 350;
    instrument_button(&in, OUT, 0);
    EXPECT("OUT held 350 ms is momentary", !in.route.out);

    for (uint32_t early = 0; early < 2u; early++) {
        fresh();
        in.moment[2] = in.now;
        in.moment[2].used = 1;
        in.choices = 1u << 2;
        in.key[2].sound = PATCH;
        in.choice_ms[2] = in.ms - (1000u - early);
        pads_held(&in);
        EXPECT("a moment key held one second empties it, not sooner", in.moment[2].used == early);
    }

    fresh();
    in.controls.since[PATCH] = 5000;
    in.controls.used = 0;
    in.struck_ms = 4900;
    in.ms = 5000 + 349;
    EXPECT("right after drumming a hold is not yet one", !settled(&in, PATCH));
    in.ms = 5000 + 350;
    EXPECT("after 350 ms it is", settled(&in, PATCH));

    au_far.there = 1;
    au_view.held = 1;
    scr_far_automation(&au_shown, &au_far, 100, &au_view);
    au_far.live_automation = 1;
    scr_far_automation(&au_shown, &au_far, 10000, &au_view);
    scr_far_automation(&au_shown, &au_far, 11499, &au_view);
    EXPECT("a notice still stands", au_shown.switched);
    scr_far_automation(&au_shown, &au_far, 11500, &au_view);
    EXPECT("a notice stands 1.5 s", !au_shown.switched);

    fresh();
    in.ms = 777;
    says(&in, SAYS_STOP, 0);
    EXPECT("a notice is dated", in.notice == SAYS_STOP && in.notice_ms == 777);
}

static void loops_keys_and_takes(void)
{
    fresh();
    in.loops.loop[0].own[OWN_LEVEL] = OWN_NO_GAIN / 2;
    loop_plays(&in, instrument_tick(&in), KO_PART, 40, 101, 0);
    EXPECT("half the level of 101 rounds to 51", sent_count == 3u && sent_byte[0] == 0x90 && sent_byte[1] == 40 && sent_byte[2] == 51);

    fresh();
    recent_keep(&in, 100, 0, 60, 90);
    recent_keep(&in, 110, 1, 60, 90);
    recent_keep(&in, 120, 0, 62, 90);
    recent_keep(&in, 150, 0, 60, 0);
    EXPECT("a release ends its own note only", in.recent[0].length == 50 && !in.recent[1].length && !in.recent[2].length);

    loop_t p = LOOP_PLAIN;
    p.copied = 2 * BAR_TICKS;
    p.room = 3 * BAR_TICKS;
    EXPECT("two bars copied are the second place", loop_place_of(&p, J_COPY) == 1u);
    EXPECT("three bars of room are the third", loop_place_of(&p, J_ROOM) == 3u);

    fresh();
    in.picked = 0;
    in.loops.loop[0].own[OWN_SPEED] = 100;
    EXPECT("an empty pad shows the job's own start", own_get(&in, SEQ, K3) == job_base(J_LOOP_SPEED) && job_base(J_LOOP_SPEED) != 100);

    fresh();
    beat_loop(0);
    in.picked = 0;
    loop_set(&in, K1, J_COPY, place_value(J_COPY, 3));
    EXPECT("COPY asks for four bars", loop_wanted(&in.loops, 0).copied == 4 * BAR_TICKS);
    loop_set(&in, K2, J_ROOM, place_value(J_ROOM, 2));
    EXPECT("ROOM asks for two bars of rest", loop_wanted(&in.loops, 0).room == 2 * BAR_TICKS);

    fresh();
    take_opens(&in, 0);
    (void)take_ends(&in);
    EXPECT("an empty take sets no tempo", !in.tempo_set && in.beat.bpm == 120000);

    fresh();
    beat_loop(0);
    in.loops.stopped = 1;
    in.loops.waits = 4;
    take_opens(&in, 1);
    EXPECT("a take while stopped forgets what waited", !in.loops.waits && in.loops.take == 1);

    for (uint32_t bars = 1; bars <= 2u; bars++) {
        fresh();
        uint32_t now = instrument_tick(&in), bar = now - 100u;
        in.loops.top = bar - 3u * BAR_TICKS;
        in.recent[0] = (recent_t){.tick = bar - (bars - 1u) * BAR_TICKS + 50u, .length = 20, .part = DRUM_PART, .note = 3, .velocity = 100, .source = SND_LIVE};
        in.recents = 1;
        just_played(&in, 0);
        EXPECT("what was just played is kept, as long as it was", loop_full(&in.loops.loop[0]) && in.loops.loop[0].content == bars * BAR_TICKS);
    }

    fresh();
    beat_loop(0);
    moment_kept(&in, 2);
    EXPECT("a kept moment knows which loops play", in.moment[2].playing == 1u);

    fresh();
    beat_loop(0);
    in.loops.cursor[0].ready = 1;
    speed_all(&in, 0);
    EXPECT("after half or double the loop finds its place again", !in.loops.cursor[0].ready && !in.half_double);
    speed_all(&in, -1);
    EXPECT("half is told", in.half_double == 1);
    speed_all(&in, 0);
    speed_all(&in, 1);
    EXPECT("double is told", in.half_double == 3);

    fresh();
    beat_loop(0);
    in.pads = 1;
    in.pads_took = 0;
    in.pad_ms[0] = in.ms - LOOP_ERASE_MS;
    uint32_t revision = in.revision;
    pads_held(&in);
    EXPECT("a pad held long erases and is told", !loop_full(&in.loops.loop[0]) && in.revision > revision);

    fresh();
    revision = in.revision;
    all_to_the_top(&in, instrument_tick(&in));
    EXPECT("all to the top is told", in.revision > revision);
    revision = in.revision;
    instrument_turn(&in, K1, 100);
    EXPECT("a turn is told", in.revision > revision);
}

static void sets_and_values(void)
{
    fresh();
    in.now.value[0][J_ARP_LATCH] = 0;
    in.arp[0].count = 3;
    in.arp[0].down = 1;
    arps_set(&in, 0);
    EXPECT("held keys keep their notes", in.arp[0].count == 3);
    in.arp[0].down = 0;
    arps_set(&in, 0);
    EXPECT("without latch and keys the arp has no notes", !in.arp[0].count);

    fresh();
    in.now.repeats = 1;
    repeat_set(&in);
    EXPECT("repeat on", in.repeat.on);
    in.now.repeats = 0;
    in.now.value[0][J_REPEAT_LATCH] = 0;
    in.repeat.latched = 5;
    repeat_set(&in);
    EXPECT("repeat off, nothing latched without latch", !in.repeat.on && !in.repeat.latched);

    fresh();
    tempo_set(&in, 40000);
    EXPECT("the slowest tempo is the knob's start", !in.now.value[0][J_TEMPO]);
    tempo_set(&in, 140000);
    EXPECT("140 is at half of the knob", in.now.value[0][J_TEMPO] == 8191);

    fresh();
    tap_tempo(&in, 1000);
    tap_tempo(&in, 1600);
    tap_tempo(&in, 2200);
    tap_tempo(&in, 2800);
    EXPECT("four taps 600 ms apart are 100", in.beat.bpm == 100000);

    fresh();
    in.refreshing = 1;
    in.refresh_sound = in.refresh_job = 0;
    instrument_refresh(&in);
    EXPECT("twelve values a turn", !in.refresh_sound && in.refresh_job == 12);
    in.refresh_sound = SOUND_COUNT;
    in.refresh_job = CONTROL_COUNT - 1;
    instrument_refresh(&in);
    EXPECT("drum after drum", in.refresh_sound == SOUND_COUNT + 1 && in.refresh_job == 11);
    in.refresh_sound = SOUND_COUNT + KIT_DRUMS;
    in.refresh_job = 0;
    instrument_refresh(&in);
    EXPECT("after the last drum it ends", !in.refreshing);

    fresh();
    in.refreshing = 0;
    instrument_everything(&in);
    EXPECT("everything is set anew", in.refreshing);

    fresh();
    uint16_t step = in.loops.step;
    swap_keep(&in);
    EXPECT("what is kept for BACK has a step of its own", in.swapped == SWAPPED_SET && in.loops.step == (uint16_t)(step + 1u) && in.swapped_step == in.loops.step);
    swap_back(&in);
    EXPECT("taken back once", !in.swapped);

    fresh();
    in.chosen = 3;
    own_set(&in, NO_HOLD, K1, 100);
    EXPECT("a turned value is no chosen key", in.chosen == NOBODY);

    fresh();
    for (uint32_t n = 0; n < sizeof BIG; n++) in.now.value[0][BIG[n]] = (int16_t)set_base(&in.now, 0, BIG[n]);
    EXPECT("nothing big is open", !big_open(&in));
    in.now.value[0][J_RATE] = (int16_t)(set_base(&in.now, 0, J_RATE) ? 0 : VALUE_TOP);
    EXPECT("RATE alone opens nothing", !big_open(&in));
    in.now.value[0][J_ROLL] = VALUE_TOP;
    EXPECT("ROLL is big", big_open(&in));
    in.now.value[0][J_ROLL] = (int16_t)set_base(&in.now, 0, J_ROLL);
    in.now.value[0][J_CLOUD] = VALUE_TOP;
    EXPECT("CLOUD is big", big_open(&in));

    fresh();
    in.moment[1] = in.now;
    in.moment[1].used = 1;
    in.moment[1].sound = 2;
    in.now.sound = 1;
    moment_turns(&in, 1);
    EXPECT("a called moment leaves the chosen sound", in.now.sound == 1);
}

static void the_same_notes_again(void)
{
    fresh();
    again_begins(&in, 480);
    EXPECT("nothing played, nothing to repeat", !in.again_on);
    uint32_t now = instrument_tick(&in);
    in.again[0] = (recent_t){.tick = now - 100u, .part = KO_PART, .note = 40, .velocity = 90};
    in.agains = 1;
    again_begins(&in, 480);
    EXPECT("repeats from the last note", in.again_on && in.again_at == now - 100u && in.again_length == 480);
    again_ends(&in);
    EXPECT("ends", !in.again_on);
    in.again[0].tick = now - BAR_TICKS - 1u;
    again_begins(&in, 480);
    EXPECT("a note long gone is not the start", in.again_on && in.again_at == now);

    for (uint32_t late = 0; late < 2u; late++) {
        fresh();
        in.again_on = 1;
        in.again_at = 1000;
        in.again_length = 960;
        in.agains = 1;
        in.again[0] = (recent_t){.tick = 1100, .part = KO_PART, .note = 40, .velocity = 90, .source = SND_LIVE};
        uint32_t from = 1000u + 2u * 960u + (late ? 200u : 50u), at = 1000u + (late ? 3u : 2u) * 960u + 100u;
        again_run(&in, from, from + (late ? 900u : 100u));
        EXPECT("the next pass, at its place", sent_count == 6u && sent_tick[0] == at && sent_tick[3] == at);
        EXPECT("ended first, then struck", sent_byte[0] == 0x80 && sent_byte[1] == 40 && !sent_byte[2] && sent_byte[3] == 0x90 && sent_byte[4] == 40 && sent_byte[5] == 90);
    }
}

static void holds_taps_and_keys(void)
{
    fresh();
    route_t route = in.route;
    went_t w = route_press(&route, 0);
    EXPECT("the lowest key is a drum", w.goes == GOES_DRUM);
    if (w.goes == GOES_DRUM) {
        int32_t base = drum_base(&in.now, w.note, K1);
        in.now.drum[w.note][K1] = (int16_t)(base > VALUE_MIDDLE ? base - 100 : base + 100);
        instrument_button(&in, BACK, 1);
        wait(20);
        instrument_key(&in, 0, 100);
        EXPECT("BACK and a drum key give the drum its own again", in.now.drum[w.note][K1] == drum_base(&in.now, w.note, K1));
        instrument_key(&in, 0, 0);
        instrument_button(&in, BACK, 0);
    }

    fresh();
    in.out_mask = 5;
    instrument_button(&in, SEQ, 1);
    wait(20);
    instrument_key(&in, 0, 100);
    EXPECT("a key in SEQ forgets the stopped loops", !in.out_mask);
    instrument_key(&in, 0, 0);
    instrument_button(&in, SEQ, 0);

    fresh();
    instrument_pad(&in, 1, 100);
    EXPECT("a press on an empty pad is used up", in.pads_took >> 1 & 1u);
    instrument_pad(&in, 1, 0);
    fresh();
    instrument_button(&in, PATCH, 1);
    wait(20);
    instrument_pad(&in, 0, 100);
    EXPECT("a pad that chose a sound is used up", in.pads_took & 1u);
    instrument_pad(&in, 0, 0);
    instrument_button(&in, PATCH, 0);

    fresh();
    tempo_set(&in, 90000);
    instrument_button(&in, BACK, 1);
    wait(20);
    instrument_button(&in, GLOBE, 1);
    EXPECT("BACK and GLOBE give 120", in.beat.bpm == 120000 && in.swapped == SWAPPED_SET);
    instrument_button(&in, GLOBE, 0);
    instrument_button(&in, BACK, 0);
    fresh();
    instrument_button(&in, BACK, 1);
    wait(20);
    instrument_button(&in, GLOBE, 1);
    EXPECT("at 120 there is nothing to take back", in.beat.bpm == 120000 && !in.swapped);
    instrument_button(&in, GLOBE, 0);
    instrument_button(&in, BACK, 0);

    fresh();
    in.loops.top = instrument_tick(&in) - 999u;
    own_tap(&in, ARP);
    EXPECT("an arp starting alone sets the bar", in.now.arps && in.loops.top == instrument_tick(&in));

    fresh();
    in.now.repeats = 1;
    in.now.value[0][J_REPEAT_LATCH] = VALUE_TOP;
    repeat_set(&in);
    own_tap(&in, NOTE_REPEAT);
    EXPECT("a tap ends repeat and its latch", !in.now.repeats && !in.now.value[0][J_REPEAT_LATCH] && !in.repeat.latched);

    fresh();
    in.loops.loop[0].state = LOOP_MUTED;
    uint32_t now = instrument_tick(&in);
    in.loops.top = now + 30u;
    own_tap(&in, KNOB_BANK);
    EXPECT("just before the beat the drop waits for it", in.drops && in.drop_at == now + 30u);

    fresh();
    EXPECT("no fingers", !fingers(&in));
    in.repeat.on = 1;
    in.repeat.down = 1;
    EXPECT("a repeating key is a finger", fingers(&in));

    fresh();
    in.now.moves[in.now.sound] = SND_MOVES_OPEN;
    choice(&in, PARA, LOW_D, 1);
    EXPECT("PARA and a low key choose how it moves", in.now.moves[in.now.sound] == SND_MOVES_SHAPE);
    globe_choice(&in, LOW_CS, 1);
    EXPECT("any beat on", in.loops.any_beat);
    globe_choice(&in, LOW_CS, 1);
    EXPECT("any beat off", !in.loops.any_beat);

    fresh();
    in.now.sound = SOUND_LEAD;
    in.now.chords |= (uint8_t)(1u << SOUND_LEAD);
    in.now.chord[SOUND_LEAD] = 0;
    in.now.value[SOUND_LEAD][J_STRUM] = VALUE_TOP;
    uint32_t now2 = instrument_tick(&in);
    sound_pressed(&in, 20, (went_t){GOES_SOUND, 60, SOUND_LEAD}, 100);
    uint32_t count = in.key[20].count;
    EXPECT("a chord", count >= 3u);
    if (count >= 3u) {
        uint32_t every = strum_ticks(&in) / (count - 1u);
        EXPECT("a strum takes time", every > 0u);
        for (uint32_t n = 1; n < count; n++) EXPECT("the strum is spread evenly, one after the other", in.later[n - 1u].waits == 1 && in.later[n - 1u].note == in.key[20].note[n] && in.later[n - 1u].tick == now2 + n * every);
    }

    fresh();
    in.rig->part[0].target[SND_BEND] = 7.0f;
    in.now.sound = 1;
    instrument_bend(&in, 12000);
    EXPECT("the wheel bends the chosen sound only", in.bend == 12000 && in.rig->part[0].target[SND_BEND] == 0.0f && in.rig->part[1].target[SND_BEND] > 0.0f);
}

int main(void)
{
    waits_are_exact();
    loops_keys_and_takes();
    sets_and_values();
    the_same_notes_again();
    holds_taps_and_keys();
    printf("audit instrument: %u checks, %u wrong\n", checks, bad);
    return bad != 0;
}

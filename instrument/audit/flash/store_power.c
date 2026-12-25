#include <signal.h>
#include <stdlib.h>
#include <time.h>
#include <ucontext.h>
#include "instrument.h"
#include "screen/player.h"
#include "store_chip.h"
#include "driver_parts.h"

static instrument_t instrument;
static uint8_t flash_ok = 1;
static volatile uint8_t instrument_rests;
static struct { uint32_t halves; } smk_sound;
static uint32_t fm1_ms, mb_revision, wild_now, wild_taken, sound_stopped;
static struct { struct { struct { uint32_t info; } dev; } store; } mb;
static uint32_t interrupts = 0x100u;
static uint32_t fm1_icfg(void) { return interrupts; }
static void fm1_icfg_set(uint32_t v) { interrupts = v; }
static void fm1_irq_off(void) { interrupts = 0; }
static void time_goes_on(void) { chip.clock += 24000u; fm1_ms++; if (!sound_stopped) smk_sound.halves++; }
static void fm1_wdt_feed(void) { time_goes_on(); }
static uint32_t fm1_ticks(void) { time_goes_on(); return chip.clock; }
static void screen_turn(int seen);
static void mel_ble_poll(void);
#include "smk_parts.h"
static int view_turn(void) { time_goes_on(); return 1; }
static void screen_turn(int seen) { (void)seen; }

static uint32_t wild_tries(uint32_t from, uint32_t to)
{
    static const uint8_t zeros[256];
    uint32_t taken = 0;
    for (uint32_t s = from; s < to; s++) {
        taken += !STORE_FLASH.erase(0, s << 12);
        taken += !STORE_FLASH.write(0, s << 12, zeros, 4);
        taken += !STORE_FLASH.write(0, (s << 12) + 0xF00u, zeros, 256);
    }
    return taken;
}
static uint32_t wild_outside(void)
{
    static const uint8_t zeros[256];
    uint32_t taken = wild_tries(0, 0xEB) + wild_tries(0xF4, 0x100) + wild_tries(0x1EB, 0x1F4);
    taken += !STORE_FLASH.write(0, 0xEAFFFu, zeros, 2) + !STORE_FLASH.write(0, 0xF3FFFu, zeros, 2) + !STORE_FLASH.erase(0, 0xEB001u);
    return taken;
}
static void mel_ble_poll(void) { if (wild_now) { wild_now = 0; wild_taken = wild_outside(); } }

static snd_rig_t rig;
static uint8_t tape[66400], store_may_at_power_on;
static int16_t room[SND_REVERB_WORDS];
static uint8_t first_chip[CHIP_BYTES], before[CHIP_BYTES], bytes[PLACE_SECTORS * SECTOR_BYTES];
static uint32_t checks, bad, told;
static void expect(int that, const char *check, const char *what)
{
    checks++;
    if (that) return;
    bad++;
    if (told++ < 12u) printf("  FAIL %s %s: act %u, way %u\n", check, what, chip.cut_at, chip.cut_way);
}
static void result(const char *check, const char *what, uint32_t wrong_before) { printf("  %s %s %s\n", bad == wrong_before ? "ok  " : "FAIL", check, what); told = 0; }

typedef struct { uint32_t holds, length, sum; uint8_t tells[4]; } kept_t;
typedef struct { kept_t place[PLACES]; } seen_t;
static void sent(void *self, uint32_t ports, uint32_t tick, uint8_t byte) { (void)self; (void)ports; (void)tick; (void)byte; }
static instrument_t clean;
static void power_on(void)
{
    chip.cs = chip.wel = chip.busy = 0;
    chip.cut_at = 0;
    store_may = store_may_at_power_on;
    memset(&pairing, 0, sizeof pairing);
    memset(&mb_saved, 0, sizeof mb_saved);
    memset(&instrument, 0, sizeof instrument);
    mb_revision = fm1_ms = 0;
    uint32_t acts = chip.acts;
    places_find(&instrument.places, &STORE_FLASH);
    pairing_brings();
    places_t kept = instrument.places;
    memset(&rig, 0, sizeof rig);
    snd_rig_start(&rig, tape, sizeof tape, room);
    instrument_begin(&instrument, &rig, sent, 0);
    instrument.places = kept;
    memcpy(&clean, &instrument, sizeof clean);
    start_brings(&instrument, &STORE_FLASH);
    for (uint32_t n = 0; n < 3; n++) store_turn();
    expect(chip.acts == acts, "S5", "a start without a change writes");
}
static seen_t seen(void)
{
    seen_t s;
    memset(&s, 0, sizeof s);
    for (uint32_t p = 0; p < PLACES; p++) {
        const place_t *place = &instrument.places.place[p];
        kept_t *k = &s.place[p];
        reader_t r;
        if (!place->holds) continue;
        for (uint32_t n = 0; n < place->parts; n++) k->length += place->length[n];
        reader_start(&r, &STORE_FLASH, place);
        for (uint32_t n = 0; n < k->length; n++) bytes[n] = (uint8_t)reader_byte(&r);
        k->holds = place->holds;
        k->sum = check_of(0, bytes, k->length);
        memcpy(k->tells, place->tells, sizeof k->tells);
    }
    return s;
}
static int same_kept(const kept_t *a, const kept_t *b) { return !memcmp(a, b, sizeof *a); }
static int outside_same(void) { return !memcmp(chip.mem, first_chip, PLACES_FROM) && !memcmp(chip.mem + 0xF4000, first_chip + 0xF4000, CHIP_BYTES - 0xF4000); }

static int is_choice(uint32_t job) { return job == J_FAMILY || job == J_SOUND || job == J_KIT; }
static int counts_key(uint32_t key)
{
    uint32_t job = key % JOB_ROOM, slot = key / JOB_ROOM;
    if (key >= KEY_DRUMS) return key < KEY_LOOPS;
    if (!job || job >= J_COUNT) return 0;
    if (job == J_FAMILY) return 0;
    if (job == J_SOUND) return slot < SOUND_DRUMS;
    return JOB[job].scope == PER_SOUND || (JOB[job].scope == OF_ALL && !slot);
}
static int16_t *word_of(const set_t *s, uint32_t key) { return key < KEY_DRUMS ? (int16_t *)&s->value[key / JOB_ROOM][key % JOB_ROOM] : (int16_t *)&s->drum[(key - KEY_DRUMS) / CONTROL_COUNT][(key - KEY_DRUMS) % CONTROL_COUNT]; }
static uint32_t sound_of(uint32_t kind, uint32_t which)
{
    uint32_t there = 0;
    for (uint32_t n = 0; n < SND_SOUNDS; n++) there += SND_SOUND[n].patch.kind == kind;
    which %= there;
    for (uint32_t n = 0; n < SND_SOUNDS; n++) if (SND_SOUND[n].patch.kind == kind && !which--) return SND_SOUND[n].number;
    return 0;
}
static void mixes(set_t *s, uint32_t n)
{
    choice_t37 c = {.kit = (uint16_t)SND_KIT_NUMBER[n % SND_KITS]};
    for (uint32_t sound = 0; sound < SOUND_DRUMS; sound++) c.sound[sound] = (uint16_t)sound_of(sound, n * 5u + sound);
    set_chosen(s, &c);
}
static void touches(set_t *s, uint32_t words, uint32_t from)
{
    uint32_t all = 0, one = 0, given = 0;
    for (uint32_t key = 0; key < KEY_LOOPS; key++) all += counts_key(key) && !(key < KEY_DRUMS && (is_choice(key % JOB_ROOM) || key == J_TEMPO));
    for (uint32_t key = 0; key < KEY_LOOPS && given < words; key++) {
        if (!counts_key(key) || (key < KEY_DRUMS && (is_choice(key % JOB_ROOM) || key == J_TEMPO))) continue;
        if (one++ * words / all < given) continue;
        *word_of(s, key) = (int16_t)((from + given * 7u) % 16000u);
        given++;
    }
}
static loop_t loop_of(uint32_t pad, uint32_t content, uint32_t salt)
{
    loops_t *l = &instrument.loops;
    loop_t p = LOOP_NEW;
    p.content = p.copied = (uint16_t)content;
    p.state = pad % 3u == 2u ? LOOP_MUTED : LOOP_PLAYING;
    p.chain = (uint8_t)chain_new(l);
    p.origin = l->top - pad * 480u;
    p.born = (uint16_t)(l->step - pad - salt);
    if (salt) for (uint32_t own = 0; own < OWN_COUNT; own++) if ((own + pad + salt) % 3u) p.own[own] = (int16_t)((salt * 97u + pad * 331u + own * 577u) % 16384u);
    p.own[OWN_SPEED] = (int16_t)(salt ? place_value(J_LOOP_SPEED, pad % 5u) : VALUE_MIDDLE);
    for (uint32_t own = 0; own < OWN_COUNT; own++) loop_derives(&p, own);
    p.speed = (int8_t)((int32_t)job_place(J_LOOP_SPEED, p.own[OWN_SPEED]) - 2);
    return p;
}
static void line_of(uint32_t key, uint32_t pad, uint32_t points, uint32_t salt, uint32_t shaky)
{
    lines_t *l = &instrument.lines;
    line_t *e = lines_begin(l, key, pad, 2000, 8000, instrument.loops.step);
    int32_t value = (int32_t)(salt * 911u % 9000u) + 2000;
    uint32_t drawn = salt * 7919u + key, begins = salt * 465u % (points * 15u);
    if (!e) return;
    e->steps = JOB[job_of_key(key)].places != 0;
    e->live = (int16_t)value;
    (void)line_moves(l, e, points * 15u, begins, value);
    for (uint32_t p = 1; p < points && line_runs(e); p++) {
        if (salt % 3u == 1u && p > points / 4u && p < points / 2u) continue;
        if (shaky) { drawn = drawn * 1664525u + 1013904223u; value = value_fit(value + (int32_t)((drawn >> 8) % (2u * shaky + 1u)) - (int32_t)shaky); }
        else value = (int32_t)(p % (points / 2u) * 14000u / (points / 2u)) + 1000;
        e->live = (int16_t)value;
        (void)line_goes_on(l, e, begins + p * 15u);
    }
    if (!line_runs(e)) value_to(&instrument, key, e->live);
    e->touched = 0;
}
static void set_of(uint32_t notes, uint32_t moments, uint32_t salt)
{
    instrument_t *i = &instrument;
    i->loops.step = 100;
    for (uint32_t m = 0; m < moments; m++) { mixes(&i->moment[m], m + salt); touches(&i->moment[m], 90, salt * 13u + m); }
    for (uint32_t pad = 0; pad < LOOP_COUNT && notes; pad++) {
        loop_t p = loop_of(pad, LONGEST, salt);
        for (uint32_t n = 0; n < notes; n++) (void)chain_add(&i->loops, p.chain, (note_t){(uint16_t)(n * 470u + salt), 200, NO_NOTE, (uint8_t)((n + salt) % 60u + 30u), 100, (uint8_t)(n % 5u), 0});
        i->loops.loop[pad] = p;
    }
    for (uint32_t m = 0; m < moments; m++) { i->moment[m].sung[m] = (uint8_t)(1u + m % SOUND_DRUMS); i->moment[m].sung_note[m] = (uint8_t)(40u + salt); }
    if (notes) { line_of(own_key(1, OWN_FILTER), 1, 256, salt, 0); line_of(sound_key(SOUND_LEAD, J_FILTER), 3, 300, salt + 1u, 40); }
    memset(&i->phrase, 0, sizeof i->phrase);
    for (uint32_t n = 0; moments && n < 8u + salt; n++) (void)phrase_add(&i->phrase, n * 480u, 200u, 48u + n, 90u + salt);
    i->loops.stopped = 1;
    i->now.level[0] = (uint8_t)(salt % 128u);
}
static int choice_same(const set_t *a, const set_t *b, uint32_t key) { return *word_of(a, key) == *word_of(b, key); }
static const char *sets_differ(const set_t *a, const set_t *b, int sounding_only, int levels)
{
    for (uint32_t key = 0; key < KEY_LOOPS; key++) {
        if (!counts_key(key) || (sounding_only && (key == J_LIGHT || key == J_OUTPUT))) continue;
        if (key < KEY_DRUMS && is_choice(key % JOB_ROOM) ? !choice_same(a, b, key) : *word_of(a, key) != *word_of(b, key)) return key < KEY_DRUMS ? JOB[key % JOB_ROOM].name : "a drum's value";
    }
    if (levels && memcmp(a->level, b->level, sizeof a->level)) return "levels";
    if (a->playing != b->playing || a->root != b->root || a->sound != b->sound || a->used != b->used) return "playing, root, sound or used";
    if (a->arps != b->arps || a->chords != b->chords || a->repeats != b->repeats || a->scales != b->scales) return "arps, chords, repeats or scales";
    if (memcmp(a->chord, b->chord, sizeof a->chord) || memcmp(a->moves, b->moves, sizeof a->moves) || memcmp(a->wave, b->wave, sizeof a->wave)) return "chord, moves or wave";
    for (uint32_t d = 0; d < KIT_DRUMS; d++) if (a->sung[d] != b->sung[d] || (a->sung[d] && a->sung_note[d] != b->sung_note[d])) return "a sung drum";
    return 0;
}
static uint32_t loop_sum(const instrument_t *i, uint32_t pad)
{
    loop_t p = loop_unheld(loop_wanted(&i->loops, pad));
    p.origin = loop_unheld(i->loops.loop[pad]).origin;
    p.state = i->loops.loop[pad].state;
    if (!loop_full(&p) || p.chain == NO_CHAIN) return 0;
    uint32_t age = (uint16_t)(i->loops.step - p.born), period = loop_ticks(&p, loop_period(&p)), sum;
    int64_t from = (int32_t)(p.origin - i->loops.top);
    uint32_t moved_all = 0;
    for (uint32_t n = 0; n < LINE_COUNT; n++) if (i->lines.line[n].state == LINE_ON && of_loop(i->lines.line[n].key) && (i->lines.line[n].key - KEY_LOOPS) / OWN_ROOM == pad) moved_all |= 1u << (i->lines.line[n].key - KEY_LOOPS) % OWN_ROOM;
    const uint32_t about[] = {pad, p.content, p.copied, p.room, moved_all >> OWN_NOTE_LENGTH & 1u ? 0u : p.note_length, p.state, moved_all >> OWN_QUANTISE & 1u ? 0u : p.quantise, moved_all >> OWN_SWING & 1u ? 0u : p.swing, moved_all >> OWN_START & 1u ? 0u : p.start, (uint8_t)p.speed, moved_all >> OWN_PITCH & 1u ? 0u : (uint8_t)p.transpose, age > 4095u ? 4095u : age, (uint32_t)((from % period + period) % period)};
    sum = check_of(1, about, sizeof about);
    for (uint32_t own = 0; own < OWN_COUNT; own++) {
        int moved = moved_all >> own & 1u;
        const int32_t one = moved ? -1 : own == OWN_SPEED ? (int32_t)job_place(J_LOOP_SPEED, p.own[own]) : p.own[own];
        sum = check_of(sum, &one, sizeof one);
    }
    for (uint32_t n = i->loops.chain[p.chain].head; n != NO_NOTE; n = i->loops.note[n].next) {
        const note_t *e = &i->loops.note[n];
        const uint32_t one[] = {e->at, e->length, e->note, e->velocity, e->part};
        sum = check_of(sum, one, sizeof one);
    }
    return sum ? sum : 1u;
}
static const char *loops_differ(const instrument_t *a, const instrument_t *b)
{
    static char said[64];
    for (uint32_t pad = 0; pad < LOOP_COUNT; pad++) if (loop_sum(a, pad) != loop_sum(b, pad)) { snprintf(said, sizeof said, "the loop on pad %u", pad + 1u); return said; }
    return a->loops.any_beat != b->loops.any_beat ? "ANY BEAT" : 0;
}
static uint32_t kept_for(const instrument_t *i, const line_t *e) { const loop_t *p = &i->loops.loop[e->pad]; return line_kept(e) && loop_full(p) && p->born == e->loop_born ? e->kept : 0u; }
static uint32_t lines_asleep(const instrument_t *i) { uint32_t n = 0; for (uint32_t m = 0; m < LINE_COUNT; m++) n += i->lines.line[m].state == LINE_ASLEEP && kept_for(i, &i->lines.line[m]); return n; }
static uint32_t lines_on(const instrument_t *i) { uint32_t on = 0; for (uint32_t n = 0; n < LINE_COUNT; n++) on += i->lines.line[n].state == LINE_ON; return on; }
static const char *lines_differ(const instrument_t *a, const instrument_t *b, int befores)
{
    if (lines_on(a) != lines_on(b)) return "the count of moves";
    if (befores && lines_asleep(a) != lines_asleep(b)) return "the count of sleeping moves";
    for (uint32_t n = 0; n < LINE_COUNT; n++) {
        const line_t *e = &a->lines.line[n], *o = 0;
        uint32_t kept = kept_for(a, e);
        if (e->state != LINE_ON && !(befores && e->state == LINE_ASLEEP && kept)) continue;
        for (uint32_t m = 0; m < LINE_COUNT; m++) if (b->lines.line[m].state == e->state && b->lines.line[m].key == e->key && (!befores || kept_for(b, &b->lines.line[m]) == kept)) o = &b->lines.line[m];
        if (!o || o->pad != e->pad || o->nodes != e->nodes || o->steps != e->steps || (befores && o->before != e->before)) return "a move's key, pad or length";
        if (!line_runs(e)) { if (e->live != o->live) return "a flat move's value"; continue; }
        if (o->span != e->span || o->from != e->from || o->at != e->at || o->full != e->full) return "where a move lies";
        for (uint32_t p = e->head, q = o->head, left = e->nodes; left; left--, p = a->lines.node[p].next, q = b->lines.node[q].next) if (p >= LINE_NODES || q >= LINE_NODES || a->lines.node[p].at != b->lines.node[q].at || a->lines.node[p].value != b->lines.node[q].value) return "a move's course";
    }
    return 0;
}
static const char *differs(const instrument_t *was, const instrument_t *is, uint32_t holds)
{
    const char *what = 0;
    int loops = holds == HOLDS_SET || holds == HOLDS_LOOPS;
    if (loops) what = loops_differ(was, is);
    if (!what && loops) what = lines_differ(was, is, holds == HOLDS_SET);
    if (!what) what = sets_differ(&was->now, &is->now, holds != HOLDS_START, holds == HOLDS_START || holds == HOLDS_SET);
    if (!what && holds == HOLDS_SET && (was->phrase.count != is->phrase.count || (was->phrase.count && memcmp(&was->phrase, &is->phrase, sizeof was->phrase)))) what = "the phrase";
    for (uint32_t m = 0; !what && holds == HOLDS_SET && m < MOMENTS; m++) {
        if (was->moment[m].used != is->moment[m].used) what = "a moment is there or not";
        else if (was->moment[m].used) what = sets_differ(&was->moment[m], &is->moment[m], 0, 1);
    }
    if (!what && (loops || holds == HOLDS_START) && was->beat.bpm != is->beat.bpm) what = "the tempo";
    return what;
}
static instrument_t aside;
static void brings(uint32_t place)
{
    instrument.store.state = STORE_CLOSED;
    instrument.notice = SAYS_NOTHING;
    bring_asks(&instrument, place);
    if (instrument.bring.state == BRING_ASKED) bring_reads(&instrument, &STORE_FLASH);
    for (uint32_t n = 0; n < 20000u && instrument.bring.state != BRING_NONE; n++) bring_run(&instrument);
}
static int loop_kind(uint32_t holds) { return holds == HOLDS_SET || holds == HOLDS_LOOPS; }
static uint32_t loads(uint32_t holds, uint32_t place)
{
    memcpy(&aside, &instrument, sizeof aside);
    if (holds == HOLDS_START) { start_brings(&instrument, &STORE_FLASH); instrument.notice = SAYS_LOADED; }
    else {
        if (holds == HOLDS_SET || holds == HOLDS_LOOPS) { memcpy(&instrument, &clean, sizeof clean); instrument.places = aside.places; if (holds == HOLDS_LOOPS) instrument.now = aside.now; }
        brings(place);
    }
    const char *what = instrument.bring.state != BRING_NONE ? "it never ends" : instrument.notice != SAYS_LOADED ? "it is refused" : differs(&aside, &instrument, holds);
    if (what && told < 12u) {
        printf("  not the same after loading: %s (notice %u, kind %u)\n", what, instrument.notice, holds);
        if (loop_kind(holds)) {
            for (uint32_t n = 0; n < LINE_COUNT; n++) { const line_t *e = &aside.lines.line[n]; if (e->state == LINE_ON) printf("    stored move: key %u, pad %u, loop state %u, taking %u, points %u, found again %u\n", e->key, e->pad + 1u, aside.loops.loop[e->pad].state, e->taking, e->nodes, lines_find(&instrument.lines, e->key) != 0); }
            for (uint32_t p = 0; p < LOOP_COUNT; p++) { const loop_t *x = &aside.loops.loop[p], *y = &instrument.loops.loop[p]; if (x->state != LOOP_EMPTY || y->state != LOOP_EMPTY) printf("    pad %u: state %u then %u, content %u then %u, copied %u then %u, speed %d then %d, waiting %u then %u, speed value %d then %d\n", p + 1u, x->state, y->state, x->content, y->content, x->copied, y->copied, x->speed, y->speed, aside.loops.waits >> p & 1u, instrument.loops.waits >> p & 1u, x->own[OWN_SPEED], y->own[OWN_SPEED]); }
        }
    }
    memcpy(&instrument, &aside, sizeof aside);
    return !what;
}
static uint32_t not_loaded;
static const char *load_check = "S19";
static void stores(uint32_t holds, uint32_t place)
{
    uint32_t what = 0;
    while (STORES[what] != holds) what++;
    instrument.store = (store_t){.state = STORE_WRITES, .what = (uint8_t)what, .place = (uint8_t)place};
    int whole = !chip.cut_at && !chip.power_stays && !wild_now;
    store_turn();
    if (whole && holds != HOLDS_NOTHING && !(holds == HOLDS_START && place) && instrument.store.state == STORE_DONE && !loads(holds, place)) { not_loaded++; expect(0, load_check, "told as stored, and the firmware's own loader refuses it or brings something else"); }
}
static void pairs(uint32_t salt)
{
    mb_saved.valid = 1;
    for (uint32_t n = 0; n < sizeof mb_saved.addr; n++) mb_saved.addr[n] = (uint8_t)(salt * 3u + n);
    for (uint32_t n = 0; n < sizeof mb_saved.bond; n++) mb_saved.bond[n] = (uint8_t)(salt * 5u + n);
    for (uint32_t n = 0; n < sizeof mb_saved.dev; n++) mb_saved.dev[n] = (uint8_t)(salt * 7u + n);
    mb_saved.bond[0] = 0xB5;
    instrument.store.state = STORE_CLOSED;
    instrument.ms += 60000u;
    mb_revision++;
    store_turn();
}
static void old_set(void) { set_of(26, 1, 1); stores(HOLDS_SET, 1); }
static void new_set(void) { set_of(34, 3, 2); stores(HOLDS_SET, 1); }
static void new_pairing(void) { pairs(9); }
static void ours_again(void) { stores(HOLDS_START, 1); }

static void furnished(void)
{
    memcpy(chip.mem, first_chip, sizeof chip.mem);
    power_on();
    set_of(0, 0, 3);
    stores(HOLDS_START, 0);
    expect(instrument.store.state == STORE_DONE, "S0", "our base state is stored");
    pairs(4);
    expect(instrument.places.place[PLACE_PAIRING].holds == HOLDS_PAIRING, "S0", "a pairing is stored");
    power_on();
    old_set();
    expect(instrument.store.state == STORE_DONE && instrument.places.place[1].parts > 1u, "S0", "a set of several sectors is stored");
    power_on();
    set_of(0, 0, 5);
    stores(HOLDS_SOUND, 2);
    expect(instrument.store.state == STORE_DONE, "S0", "a sound is stored");
    power_on();
    set_of(0, 0, 6);
    stores(HOLDS_START, 0);
    expect(instrument.store.state == STORE_DONE, "S0", "our base state again, the older one still lying there");
    expect(outside_same(), "S3", "nothing outside STORE changed");
}

static void judged(const char *check, uint32_t place, const seen_t *old, const seen_t *fresh, uint32_t *olds, uint32_t *news)
{
    seen_t now = seen();
    int is_old = same_kept(&now.place[place], &old->place[place]), is_new = same_kept(&now.place[place], &fresh->place[place]);
    expect(is_old || is_new, check, "neither the old nor the new one");
    for (uint32_t p = 0; p < PLACES; p++) if (p != place) expect(same_kept(&now.place[p], &old->place[p]), check, "another place changed");
    expect(outside_same(), "S3", "a byte outside 0xEB000 to 0xF3FFF changed");
    *olds += (uint32_t)is_old;
    *news += (uint32_t)is_new;
}

static void nothing_more(void) {}
static void (*prepares)(void) = nothing_more;
static void cuts(const char *check, const char *what, uint32_t place, void (*does)(void))
{
    static seen_t old, fresh;
    static volatile uint32_t at, way, again;
    static uint32_t olds, news, tries, acts, most, wrong;
    wrong = bad;
    olds = news = tries = 0;
    furnished();
    prepares();
    memcpy(before, chip.mem, sizeof before);
    power_on();
    old = seen();
    uint32_t from = chip.acts;
    does();
    acts = chip.acts - from;
    power_on();
    fresh = seen();
    expect(acts && !same_kept(&old.place[place], &fresh.place[place]), check, "the uncut run changes the place");
    for (at = 1; at <= acts; at++) {
        most = CUT_WAYS;
        for (way = 0; way < most; way++) {
            for (again = 0; again < 2; again++) {
                if (!again) memcpy(chip.mem, before, sizeof before);
                power_on();
                chip.cut_at = chip.acts + (again ? 1u + chance(acts) : at);
                chip.cut_way = way % CUT_WAYS;
                if (!setjmp(power_lost)) does();
                if (!again) most = chip.last_bytes == SECTOR_BYTES ? 3u * CUT_WAYS : chip.last_from % SECTOR_BYTES == 0u ? 100u * CUT_WAYS : 2u * CUT_WAYS;
                tries++;
                power_on();
                judged(check, place, &old, &fresh, &olds, &news);
            }
            does();
            store_t tells = instrument.store;
            uint32_t parts = instrument.places.place[place].parts, holds = instrument.places.place[place].holds, newest = instrument.places.newest;
            power_on();
            uint32_t was_old = 0, is_new = 0;
            judged(check, place, &old, &fresh, &was_old, &is_new);
            if (!is_new && told < 40u) {
                printf("  %s cut %u, way %u: the next one ends in state %u, full %u, wants %u, frees %u; place holds %u, %u sectors, newest %u, notice %u\n", check, at, way, tells.state, tells.full, tells.wants, tells.frees, holds, parts, newest, instrument.notice);
                for (uint32_t s = 0; s < PLACE_SECTORS; s++) { sector_head_t h; int good = sector_good(&STORE_FLASH, s, &h); printf("    sector %u: %s place %u, serial %u, part %u of %u, holds %u\n", s, good ? "good" : "not good", h.place, h.serial, h.part + 1u, h.parts, h.holds); }
            }
            expect(is_new, check, "after a cut the next one is not stored");
        }
    }
    printf("  the uncut one: state %u, full %u, %u sectors\n", instrument.store.state, instrument.store.full, instrument.places.place[place].parts);
    printf("  %s %s: %u acts, %u cuts, the old one stood after %u, the new one after %u\n", check, what, acts, tries, olds, news);
    expect(olds && news, check, "both ends were seen");
    result(check, what, wrong);
}

static void bad_acts(const char *check, const char *what, uint32_t place, void (*does)(void))
{
    static seen_t old, fresh, now;
    uint32_t wrong = bad, tries = 0, olds = 0, news = 0, from, acts;
    furnished();
    memcpy(before, chip.mem, sizeof before);
    power_on();
    old = seen();
    from = chip.acts;
    does();
    acts = chip.acts - from;
    power_on();
    fresh = seen();
    for (uint32_t at = 1; at <= acts; at++) for (uint32_t way = 0; way < 6u * BAD_WAYS; way++) {
        memcpy(chip.mem, before, sizeof before);
        power_on();
        chip.cut_at = chip.acts + at;
        chip.cut_way = way % BAD_WAYS;
        chip.power_stays = 1;
        does();
        chip.power_stays = 0;
        tries++;
        now = seen();
        int says_done = instrument.store.state == STORE_DONE, is_new = same_kept(&now.place[place], &fresh.place[place]);
        if (place != PLACE_PAIRING) expect(says_done == is_new, check, "the screen says something else than what is kept");
        power_on();
        judged(check, place, &old, &fresh, &olds, &news);
        does();
        power_on();
        now = seen();
        expect(same_kept(&now.place[place], &fresh.place[place]), check, "after a bad page the next one is not stored");
    }
    printf("  %s %s: %u acts, %u of them bad, the old one stood after %u, the new one after %u\n", check, what, acts, tries, olds, news);
    expect(tries && olds, check, "a bad act was seen");
    result(check, what, wrong);
}

static void to_the_brim(void)
{
    uint32_t wrong = bad, kept = 0;
    for (uint32_t moments = 0; moments <= 6; moments++) {
        memcpy(chip.mem, first_chip, sizeof chip.mem);
        for (uint32_t p = 1; p <= PLACE_LAST; p++) {
            power_on();
            set_of(moments * 10u, moments, p);
            stores(HOLDS_SET, p);
            if (instrument.store.state != STORE_DONE) { set_of(0, 0, p); stores(HOLDS_SOUND, p); }
            kept += instrument.store.state == STORE_DONE;
        }
        for (uint32_t n = 0; n < 3; n++) {
            power_on();
            pairs(20u + n);
            expect(!memcmp(&pairing.kept.addr, mb_saved.addr, sizeof mb_saved.addr), "S13", "no room left for a pairing");
            power_on();
            expect(mb_saved.valid && mb_saved.addr[0] == (uint8_t)((20u + n) * 3u), "S13", "the pairing is gone after a start");
        }
        for (uint32_t p = 1; p <= PLACE_LAST; p++) {
            power_on();
            if (!instrument.places.place[p].holds) continue;
            set_of(0, 0, 40u + p);
            stores(HOLDS_SOUND, p);
            expect(instrument.store.state == STORE_DONE, "S13", "a place can no longer be replaced");
        }
    }
    printf("  S13 filled seven times, %u things kept\n", kept);
    result("S13", "a full keyboard still keeps a pairing and lets a place be replaced", wrong);
}

static uint32_t erased[PLACE_SECTORS];
static void counts_from(void) { memset(chip.erases, 0, sizeof chip.erases); }
static uint32_t counts(const char *what, uint32_t *least, uint32_t *most)
{
    uint32_t all = 0;
    *least = ~0u;
    *most = 0;
    printf("  erases, %s:", what);
    for (uint32_t s = 0; s < PLACE_SECTORS; s++) {
        erased[s] = chip.erases[PLACES_FROM / SECTOR_BYTES + s];
        all += erased[s];
        *least = erased[s] < *least ? erased[s] : *least;
        *most = erased[s] > *most ? erased[s] : *most;
        printf(" %u", erased[s]);
    }
    puts("");
    for (uint32_t s = 0; s < CHIP_SECTORS; s++) expect((s >= 0xEB && s < 0xF4) || !chip.erases[s], "S3", "a sector outside was erased");
    return all;
}

static void wear(void)
{
    uint32_t least, most, all, wrong = bad;
    memcpy(chip.mem, first_chip, sizeof chip.mem);
    power_on();
    counts_from();
    for (uint32_t n = 0; n < 1000; n++) { instrument.now.level[0] = (uint8_t)(n % 128u); stores(HOLDS_SET, 1); expect(instrument.store.state == STORE_DONE, "S4", "stored"); }
    all = counts("1,000 stores of one place on an empty keyboard", &least, &most);
    expect(all == 1000u * instrument.places.place[1].parts && most - least <= 2u, "S4", "one place wears the sectors unevenly");
    furnished();
    for (uint32_t p = 1; p <= PLACE_LAST; p++) { set_of(0, 0, p); stores(HOLDS_SOUND, p); expect(instrument.store.state == STORE_DONE, "S4", "every place is taken"); }
    counts_from();
    for (uint32_t n = 0; n < 1000; n++) { instrument.now.level[0] = (uint8_t)(n % 128u); stores(HOLDS_SOUND, 1u + n % PLACE_LAST); expect(instrument.store.state == STORE_DONE, "S4", "stored"); }
    all = counts("1,000 stores through all six places, everything full", &least, &most);
    expect(all == 1000u && most <= 2u * (all / PLACE_SECTORS) + 2u, "S4", "a full keyboard wears a sector more than twice the mean");
    for (uint32_t n = 0; n < 60; n++) {
        uint32_t place = 1u + n % PLACE_LAST;
        seen_t was = seen();
        instrument.now.value[instrument.now.sound][J_FILTER] = (int16_t)(100u + n);
        stores(HOLDS_SOUND, place);
        seen_t is = seen();
        for (uint32_t p = 0; p < PLACES; p++) expect(same_kept(&was.place[p], &is.place[p]) == (p != place), "S16", p == place ? "the place stored is not the new one" : "a store took something else away");
    }
    result("S16", "a store on a full keyboard leaves the seven others", wrong);
    wrong = bad;
    counts_from();
    for (uint32_t n = 0; n < 1000; n++) { instrument.now.level[0] = (uint8_t)(n % 128u); stores(HOLDS_SOUND, 1); }
    all = counts("1,000 stores of one place, the seven others full and left alone", &least, &most);
    expect(all == 1000u, "S4", "one erase a store");
    result("S4", "1,000 stores", wrong);
    wrong = bad;
    counts_from();
    uint32_t acts = chip.acts;
    for (uint32_t n = 0; n < 1000; n++) {
        power_on();
        instrument.ms += 60000u;
        mb_revision++;
        store_turn();
    }
    expect(chip.acts == acts, "S5", "a start or an unchanged pairing writes");
    all = counts("1,000 starts, the pairing announced again without a change", &least, &most);
    expect(!all, "S5", "a start erases");
    result("S5", "1,000 starts", wrong);
    wrong = bad;
    counts_from();
    power_on();
    for (uint32_t n = 0; n < 1000; n++) { fm1_ms += 20000u; pairs(n); }
    all = counts("1,000 changed pairings in one start", &least, &most);
    expect(all && all <= PAIRINGS_A_START, "S6", "more than four pairings are written in one start");
    result("S6", "the pairing is bounded in one start", wrong);
}

static void wild(void)
{
    uint32_t wrong = bad, acts;
    furnished();
    memcpy(before, chip.mem, sizeof before);
    power_on();
    acts = chip.acts;
    expect(!wild_tries(0, 256) && !wild_outside() && chip.acts == acts, "S7", "a wild call is taken while nothing is stored");
    memcpy(chip.mem, before, sizeof before);
    power_on();
    wild_taken = ~0u;
    wild_now = 1;
    new_set();
    expect(!wild_taken, "S7", "a wild call outside STORE is taken while it stores");
    expect(outside_same(), "S7", "a wild call changed something outside");
    acts = chip.acts;
    expect(!wild_tries(0, 256) && chip.acts == acts, "S7", "a wild call is taken after a store");
    memcpy(chip.mem, before, sizeof before);
    power_on();
    acts = chip.acts;
    flash_ok = 0;
    new_set();
    expect(instrument.store.state == STORE_FAILED && chip.acts == acts, "S8", "an unknown chip is written by STORE");
    new_pairing();
    expect(chip.acts == acts, "S8", "an unknown chip is written by the pairing");
    flash_ok = 1;
    result("S7 S8", "wild calls and an unknown chip", wrong);
}

static void silent(void)
{
    uint32_t wrong = bad, acts;
    furnished();
    power_on();
    acts = chip.acts;
    sound_stopped = 1;
    new_set();
    expect(instrument.store.state == STORE_FAILED && chip.acts == acts, "S12", "STORE writes although the sound does not rest");
    new_pairing();
    expect(chip.acts == acts, "S12", "the pairing is written although the sound does not rest");
    sound_stopped = 0;
    power_on();
    new_set();
    expect(instrument.store.state == STORE_DONE, "S12", "STORE does not work afterwards");
    result("S12", "a sound interrupt that has stopped", wrong);
}

static void empty_keyboard(void)
{
    memcpy(chip.mem, first_chip, sizeof chip.mem);
    power_on();
    stores(HOLDS_START, 0);
    pairs(4);
    power_on();
}

static void large(uint32_t loops, uint32_t notes, uint32_t moments, uint32_t words, uint32_t lines, uint32_t bars, uint32_t shaky)
{
    instrument_t *i = &instrument;
    set_of(0, 0, 1);
    for (uint32_t pad = 0; pad < loops; pad++) {
        loop_t p = loop_of(pad, 4u * 4u * TICKS_A_BEAT, 0);
        for (uint32_t n = 0; n < notes; n++) (void)chain_add(&i->loops, p.chain, (note_t){(uint16_t)(n * p.content / notes), 200, NO_NOTE, (uint8_t)(n % 60u + 30u), 100, (uint8_t)(n % 5u), 0});
        i->loops.loop[pad] = p;
    }
    for (uint32_t m = 0; m < moments; m++) { i->moment[m] = i->now; touches(&i->moment[m], words, 5000u + m); }
    for (uint32_t key = 0, n = 0, pass = 0; n < lines && pass < 2u; key = key + 1u < KEY_LIVE ? key + 1u : (pass++, 0u)) {
        uint32_t pad = of_loop(key) ? (key - KEY_LOOPS) / OWN_ROOM : n % loops;
        if (!key_repeats(key) || pad >= loops || (n + key) % 7u != pass || lines_find(&i->lines, key)) continue;
        line_of(key, pad, bars * 256u, n * 3u, shaky);
        n++;
    }
}

static void sleeping(uint32_t count, uint32_t loops)
{
    lines_t *l = &instrument.lines;
    for (uint32_t n = 0, key = KEY_LOOPS; n < count; key = key + 1u < KEY_LIVE ? key + 1u : (uint32_t)KEY_LOOPS) {
        uint32_t pad = (key - KEY_LOOPS) / OWN_ROOM;
        if (!key_repeats(key) || pad >= loops) continue;
        line_t *e = lines_find(l, key);
        if (e) line_sleeps(e, instrument.loops.step);
        line_of(key, pad, 256, n * 3u, 0);
        e = lines_find(l, key);
        if (!e) return;
        e->kept = (uint16_t)(1u << n % MOMENTS);
        e->loop_born = instrument.loops.loop[pad].born;
        line_sleeps(e, instrument.loops.step);
        n++;
    }
}

static void largest(void)
{
    static const struct { uint32_t notes, words, awake, asleep; } SETS[] = {{16, 40, 8, 0}, {16, 40, 8, 24}, {16, 40, 8, 88}, {16, 100, 16, 80}, {32, 100, 16, 80}, {64, 100, 16, 80}, {128, 1000, 16, 80}, {128, 0, 96, 0}};
    uint32_t wrong = bad;
    puts("begins S35");
    for (uint32_t s = 0; s < sizeof SETS / sizeof *SETS; s++) {
        empty_keyboard();
        large(16, SETS[s].notes, SETS[s].words ? MOMENTS : 0u, SETS[s].words, 0, 0, 0);
        sleeping(SETS[s].asleep, 16);
        for (uint32_t key = KEY_LOOPS, n = 0; n < SETS[s].awake && key < KEY_LIVE; key += 2u) if (key_repeats(key) && !lines_find(&instrument.lines, key)) { line_of(key, (key - KEY_LOOPS) / OWN_ROOM, 256, n * 3u, 0); n++; }
        uint32_t flat = 0;
        for (uint32_t n = 0; n < LINE_COUNT; n++) flat += instrument.lines.line[n].state != LINE_FREE && !line_runs(&instrument.lines.line[n]);
        writer_t w;
        instrument.store = (store_t){.state = STORE_OPEN, .what = 0, .place = 1, .weighed = instrument.revision - 1u};
        store_weighs(&instrument, &w);
        uint32_t wants = instrument.store.wants, frees = instrument.store.frees, on = lines_on(&instrument), asleep = lines_asleep(&instrument);
        stores(HOLDS_SET, 1);
        int goes = instrument.store.state == STORE_DONE;
        if (goes) stores(HOLDS_SET, 1);
        printf("  S35 16 loops of %u notes, 10 keys of %u values, %u moves awake, %u asleep, %u flat, %u of %u points: %u sectors, %u free for it, %s, over itself %s\n", SETS[s].notes, SETS[s].words, on, asleep, flat, instrument.lines.used, (uint32_t)LINE_NODES, wants, frees, goes ? "goes" : "TOO BIG", !goes ? "-" : instrument.store.state == STORE_DONE ? "goes" : "is refused");
    }
    result("S35", "sets with sleeping moves come back with them", wrong);
}

static void written_out(void)
{
    static const struct { uint32_t notes, words, awake, asleep, small; } SETS[] = {{16, 100, 16, 80, 1}, {32, 100, 16, 80, 1}, {64, 100, 16, 80, 1}, {80, 100, 16, 80, 0}, {88, 100, 16, 80, 0}, {96, 100, 16, 80, 0}, {104, 100, 16, 80, 0}, {16, 0, 96, 0, 1}, {64, 100, 96, 0, 1}, {80, 100, 96, 0, 0}, {96, 100, 96, 0, 0}, {112, 100, 96, 0, 0}, {128, 100, 96, 0, 0}, {128, 200, 96, 0, 0}};
    const char *folder = getenv("STORE_OUT");
    uint32_t wrong = bad, most = 0, most_moving = 0;
    puts("begins S37");
    for (uint32_t s = 0; s < sizeof SETS / sizeof *SETS; s++) {
        memcpy(chip.mem, first_chip, sizeof chip.mem);
        power_on();
        if (SETS[s].small) { large(4, 16, 0, 0, 0, 0, 0); stores(HOLDS_SET, 2); expect(instrument.store.state == STORE_DONE, "S37", "the small set is not stored"); power_on(); }
        large(16, SETS[s].notes, SETS[s].words ? MOMENTS : 0u, SETS[s].words, 0, 0, 0);
        sleeping(SETS[s].asleep, 16);
        uint32_t all = SETS[s].awake == (uint32_t)LINE_COUNT, moving = 0;
        for (uint32_t key = KEY_LOOPS, n = 0; n < SETS[s].awake && key < KEY_LIVE; key += all ? 1u : 2u) if (key_repeats(key) && !lines_find(&instrument.lines, key)) { line_of(key, (key - KEY_LOOPS) / OWN_ROOM, all ? 30 : 256, n * 3u, 0); n++; }
        for (uint32_t n = 0; n < LINE_COUNT; n++) moving += instrument.lines.line[n].state == LINE_ON && line_runs(&instrument.lines.line[n]);
        if (all) expect(moving == LINE_COUNT, "S37", "not all 96 moves run");
        uint32_t acts = chip.acts;
        stores(HOLDS_SET, 1);
        if (instrument.store.state != STORE_DONE) { printf("  S37 16 loops of %u notes, %u moves running%s: TOO BIG\n", SETS[s].notes, moving, SETS[s].small ? ", a small set beside it" : ""); continue; }
        uint32_t parts = instrument.places.place[1].parts, pages = chip.acts - acts - parts;
        most = parts > most ? parts : most;
        if (all && parts > most_moving) most_moving = parts;
        printf("  S37 16 loops of %u notes, %u moves running%s: %u sectors, %u erases, %u pages: %u ms on a usual chip, %u ms on the slowest\n", SETS[s].notes, moving, SETS[s].small ? ", a small set beside it" : "", parts, parts, pages, (parts * 45000u + pages * 600u) / 1000u, (parts * 300000u + pages * 3000u) / 1000u);
        if (!folder) continue;
        char name[400];
        snprintf(name, sizeof name, "%s/large-%u-%u-%u.bin", folder, parts, moving, SETS[s].small);
        FILE *to = fopen(name, "wb");
        expect(to && fwrite(chip.mem + PLACES_FROM, 1, PLACE_SECTORS * SECTOR_BYTES, to) == PLACE_SECTORS * SECTOR_BYTES, "S37", "the store is not written out");
        if (to) fclose(to);
    }
    expect(most_moving == PLACE_SECTORS - 2u, "S37", "no set of the largest size has 96 moves");
    expect(most == PLACE_SECTORS - 2u, "S37", "the largest set is not the one the reserve leaves room for");
    result("S37", "the largest sets that can be stored", wrong);
}

static void sizes(void)
{
    static const struct { const char *name; uint32_t loops, notes, moments, words, lines, bars, shaky; } SETS[] = {
        {"four loops of 4 bars, 16 notes each", 4, 16, 0, 0, 0, 0, 0},
        {"eight loops of 4 bars, 32 notes each, 4 moments of 40 values, 8 moves of 4 bars", 8, 32, 4, 40, 8, 4, 0},
        {"the same, the hand shaking by 60 steps a point", 8, 32, 4, 40, 8, 4, 60},
        {"sixteen loops of 4 bars, 32 notes each, 10 moments of 40 values, 16 moves of 4 bars", 16, 32, 10, 40, 16, 4, 0},
        {"the same, the hand shaking by 60 steps a point", 16, 32, 10, 40, 16, 4, 60},
        {"sixteen loops of 4 bars, 64 notes each, 10 moments of 100 values, 28 moves of 4 bars", 16, 64, 10, 100, 28, 4, 0},
        {"everything: 2,048 notes, 10 moments with all values, 28 moves of 4 bars", 16, 128, 10, 1000, 28, 4, 0},
        {"one loop, one move of 4 bars, the hand shaking by 200 steps a point", 1, 16, 0, 0, 1, 4, 200},
    };
    uint32_t wrong = bad;
    for (uint32_t s = 0; s < sizeof SETS / sizeof *SETS; s++) {
        empty_keyboard();
        large(SETS[s].loops, SETS[s].notes, SETS[s].moments, SETS[s].words, SETS[s].lines, SETS[s].bars, SETS[s].shaky);
        expect(lines_on(&instrument) == SETS[s].lines, "S20", "the set has not the moves meant");
        uint32_t flat = 0;
        for (uint32_t n = 0; n < LINE_COUNT; n++) flat += instrument.lines.line[n].state == LINE_ON && !line_runs(&instrument.lines.line[n]);
        printf("  S20 %u moves of which %u became flat for want of room, %u of %u points used\n", lines_on(&instrument), flat, instrument.lines.used, (uint32_t)LINE_NODES);
        stores(HOLDS_SET, 1);
        uint32_t parts = instrument.places.place[1].parts, took = 0, fits = 0;
        if (instrument.store.state == STORE_DONE) for (uint32_t n = 0; n < parts; n++) took += instrument.places.place[1].length[n];
        printf("  S20 %s: state %u, full %u, %u bytes in %u sectors", SETS[s].name, instrument.store.state, instrument.store.full, took, parts);
        while (fits < PLACE_LAST && instrument.store.state == STORE_DONE) {
            instrument.now.level[1] = (uint8_t)(fits + 1u);
            stores(HOLDS_SET, 1);
            int again = instrument.store.state == STORE_DONE;
            printf("; %u of them stored, replacing one %s", ++fits, again ? "goes" : "is refused");
            if (fits < PLACE_LAST) stores(HOLDS_SET, fits + 1u);
        }
        puts("");
    }
    result("S20", "sets of several sizes, stored, loaded and replaced", wrong);
}

static uint32_t free_now(void) { uint8_t sector[PLACE_SECTORS]; return places_free(&instrument.places, sector); }

static void way_out(void)
{
    static const struct { uint32_t loops, notes, moments, words, lines, shaky; } SETS[] = {{16, 128, 0, 0, 0, 0}, {16, 128, 10, 1000, 28, 0}, {16, 32, 4, 40, 4, 200}, {16, 32, 4, 40, 7, 200}, {16, 32, 4, 40, 9, 200}, {16, 32, 4, 40, 11, 200}};
    uint32_t wrong = bad, sizes_seen = 0;
    for (uint32_t s = 0; s < sizeof SETS / sizeof *SETS; s++) {
        empty_keyboard();
        large(SETS[s].loops, SETS[s].notes, SETS[s].moments, SETS[s].words, SETS[s].lines, 4, SETS[s].shaky);
        stores(HOLDS_SET, 1);
        uint32_t parts = instrument.places.place[1].parts, before = free_now();
        if (instrument.store.state != STORE_DONE) { printf("  S22 set %u does not fit at all\n", s); continue; }
        sizes_seen |= 1u << parts;
        seen_t was = seen();
        instrument.now.level[1] ^= 1u;
        stores(HOLDS_SET, 1);
        int replaced = instrument.store.state == STORE_DONE;
        seen_t is = seen();
        expect(replaced == (before >= parts), "S22", "replacing goes by another rule than the free sectors");
        expect(replaced || (instrument.store.full && !memcmp(&was, &is, sizeof was)), "S22", "a refused set changed something or is not told as a lack of room");
        uint32_t with_set = free_now();
        stores(HOLDS_SOUND, 1);
        int sound = instrument.store.state == STORE_DONE;
        uint32_t with_sound = free_now();
        expect(sound && with_sound == with_set + parts - 1u, "S22", "a sound over a set does not free its sectors");
        stores(HOLDS_SET, 2);
        int again = instrument.store.state == STORE_DONE;
        expect(again == (with_sound > parts), "S22", "the set goes or not into the room that became free, against the rule of one spare sector");
        printf("  S22 a set of %u sectors, %u free: replacing it %s; a sound over it %s, %u free before and %u after; the set then goes into place 2: %s\n", parts, before, replaced ? "goes" : "is refused", sound ? "goes" : "is refused", with_set, with_sound, again ? "yes" : "no");
    }
    expect(sizes_seen >> 4 & 1u && sizes_seen & (sizes_seen - 1u), "S22", "no set of four sectors, or only one size");
    result("S22", "replacing goes by the free sectors, and a sound over a set frees its own", wrong);
}

static void half_loops(void)
{
    static const uint32_t CONTENT[] = {SHORTEST, TICKS_A_BEAT, 4u * TICKS_A_BEAT, 8u * TICKS_A_BEAT, LONGEST};
    uint32_t wrong = bad;
    load_check = "S23";
    for (uint32_t c = 0; c < 5u; c++) for (uint32_t d = 0; d < 5u; d++) for (uint32_t swing = 0; swing <= 120u; swing += 60u) {
        uint32_t before = not_loaded;
        empty_keyboard();
        large(3, 8, 1, 10, 2, 1, 0);
        loop_t *p = &instrument.loops.loop[1];
        chain_drop(&instrument.loops, p->chain);
        p->chain = (uint8_t)chain_new(&instrument.loops);
        for (uint32_t n = 0; n < 4u; n++) (void)chain_add(&instrument.loops, p->chain, (note_t){(uint16_t)(n * CONTENT[c] / 4u), 60, NO_NOTE, (uint8_t)(50u + n), 100, 1, 0});
        p->content = (uint16_t)CONTENT[c];
        p->copied = (uint16_t)CONTENT[d];
        p->room = (uint16_t)(CONTENT[d] * 2u <= LONGEST ? CONTENT[d] : LONGEST - CONTENT[d]);
        p->own[OWN_SWING] = (int16_t)(swing * VALUE_TOP / 120u);
        loop_derives(p, OWN_SWING);
        stores(HOLDS_SET, 1);
        if (not_loaded != before) printf("  S23 a loop of %u ticks of which %u count, swing %u: stored without a word, not loaded\n", CONTENT[c], CONTENT[d], swing);
    }
    load_check = "S19";
    result("S23", "half a loop, a doubled one and every swing come back", wrong);
}

static void speeds(void)
{
    uint32_t wrong = bad;
    load_check = "S21";
    for (uint32_t place = 0; place < 5u; place++) for (int32_t held = -1; held <= 1; held++) for (int32_t higher = 0; higher <= 48; higher += 24) {
        uint32_t before = not_loaded;
        empty_keyboard();
        large(3, 8, 1, 10, 2, 1, 0);
        loop_t *p = &instrument.loops.loop[1];
        p->own[OWN_SPEED] = (int16_t)place_value(J_LOOP_SPEED, place);
        p->own[OWN_PITCH] = (int16_t)place_value(J_TRANSPOSE, (uint32_t)higher);
        loop_derives(p, OWN_PITCH);
        p->speed = (int8_t)((int32_t)place - 2);
        if (held) speed_all(&instrument, held);
        expect(p->speed == (int32_t)place - 2 + held, "S21", "the held key does not change the speed");
        stores(HOLDS_SET, 1);
        if (not_loaded != before) printf("  S21 a loop at speed %d, a held key %d, pitch %d: stored without a word, not loaded\n", (int32_t)place - 2, held, higher - 24);
    }
    load_check = "S19";
    result("S21", "what is told as stored can be loaded, whatever a loop's speed and pitch", wrong);
}

static void hands_off(void)
{
    uint32_t wrong = bad, acts;
    furnished();
    power_on();
    acts = chip.acts;
    instrument.ms = 60000u;
    mb_saved.valid = 1;
    memset(mb_saved.addr, 77, sizeof mb_saved.addr);
    mb_saved.bond[0] = 0xB5;
    instrument.store.state = STORE_CLOSED;
    mb_revision++;
    for (uint32_t since = 0; since < 5000u; since += 71u) { instrument.touched_ms = instrument.ms - since; store_turn(); }
    instrument.touched_ms = instrument.ms - 4999u;
    store_turn();
    expect(chip.acts == acts, "S17", "a pairing is written less than 5 s after a touch");
    instrument.touched_ms = instrument.ms - 5001u;
    store_turn();
    expect(chip.acts > acts, "S17", "a pairing is not written 5 s after the last touch");
    expect(interrupts == 0x100u, "S17", "the interrupts stay closed afterwards");
    power_on();
    expect(mb_saved.addr[0] == 77, "S17", "the pairing kept is not the new one");
    result("S17", "a pairing waits for 5 s without a touch", wrong);
}

enum { HEARD = 24000, SEEN_TURNS = 9000, SEEN_KEYS = 4 * OWN_COUNT + 3 };
typedef struct { uint32_t notes, turns; struct { int32_t at; uint8_t part, note, velocity, pad, found; } note[HEARD]; int16_t value[SEEN_TURNS][SEEN_KEYS]; } heard_t;
static heard_t heard[2], *listens_to;
static uint32_t frames, play_from;
static void listens(void *self, uint32_t tick, uint32_t part, uint32_t note, uint32_t velocity, uint32_t pad)
{
    if (listens_to && listens_to->notes < HEARD) { listens_to->note[listens_to->notes].at = (int32_t)(tick - play_from); listens_to->note[listens_to->notes].part = (uint8_t)part; listens_to->note[listens_to->notes].note = (uint8_t)note; listens_to->note[listens_to->notes].velocity = (uint8_t)velocity; listens_to->note[listens_to->notes].found = 0; listens_to->note[listens_to->notes++].pad = (uint8_t)pad; }
    loop_plays(self, tick, part, note, velocity, pad);
}
static uint32_t seen_key(uint32_t n)
{
    if (n < 4u * OWN_COUNT) return own_key(n / OWN_COUNT, n % OWN_COUNT);
    return n == 4u * OWN_COUNT ? sound_key(SOUND_LEAD, J_FILTER) : n == 4u * OWN_COUNT + 1u ? sound_key(SOUND_BASS, J_PITCH) : KEY_DRUMS + 2u * CONTROL_COUNT + K4;
}
static void block_runs(void)
{
    if (instrument.bring.state == BRING_ASKED) bring_reads(&instrument, &STORE_FLASH);
    instrument_run(&instrument, (uint32_t)((uint64_t)frames * 17u / 750u), SND_BLOCK);
    frames += SND_BLOCK;
    if (listens_to && listens_to->turns < SEEN_TURNS) { for (uint32_t n = 0; n < SEEN_KEYS; n++) listens_to->value[listens_to->turns][n] = (int16_t)value_at(&instrument, seen_key(n)); listens_to->turns++; }
}
static void runs(uint32_t ms) { for (uint32_t until = instrument.ms + ms; instrument.ms < until;) block_runs(); }
static void runs_to_a_whole_tick(void) { while (frames % 750u) block_runs(); instrument.beat.at &= ~(uint64_t)UINT32_MAX; }
static void presses(uint32_t button) { instrument_button(&instrument, button, 1); runs(40); instrument_button(&instrument, button, 0); runs(20); }
static void starts_run(void) { empty_keyboard(); instrument.loops.play = listens; frames = 0; runs(600); }
static void plays_into(heard_t *to)
{
    memset(to, 0, sizeof *to);
    instrument.loops.play = listens;
    play_from = instrument_tick(&instrument);
    listens_to = to;
    instrument_button(&instrument, PLAY, 1);
    runs(40);
    instrument_button(&instrument, PLAY, 0);
    runs(12000);
    listens_to = 0;
}
static void same_heard(const char *what)
{
    heard_t *a = &heard[0], *b = &heard[1];
    uint32_t of_pad[LOOP_COUNT] = {0};
    int32_t last = 0;
    uint32_t lost = 0, extra = 0, values = 0, apart = 0, first = ~0u, first_turn = 0, sounded = 0;
    for (uint32_t n = 0; n < a->notes; n++) {
        uint32_t m = 0;
        while (m < b->notes && (b->note[m].found || b->note[m].part != a->note[n].part || b->note[m].note != a->note[n].note || b->note[m].velocity != a->note[n].velocity || b->note[m].pad != a->note[n].pad || abs(b->note[m].at - a->note[n].at) > 30)) m++;
        if (m == b->notes && !a->note[n].velocity) {
            m = 0;
            while (m < b->notes && (b->note[m].found || b->note[m].part != a->note[n].part || b->note[m].note != a->note[n].note || b->note[m].velocity != a->note[n].velocity || abs(b->note[m].at - a->note[n].at) > 30)) m++;
        }
        if (m == b->notes) { of_pad[a->note[n].pad % LOOP_COUNT]++; last = a->note[n].at; if (!lost++) printf("  S24 %s: missing after loading: tick %d, pad %u, part %u, note %u, velocity %u\n", what, a->note[n].at, a->note[n].pad + 1u, a->note[n].part, a->note[n].note, a->note[n].velocity); }
        else { uint32_t by = (uint32_t)abs(b->note[m].at - a->note[n].at); b->note[m].found = 1; if (by > apart) apart = by; }
        sounded += a->note[n].velocity != 0;
    }
    for (uint32_t n = 0; n < b->notes; n++) extra += !b->note[n].found;
    uint32_t turns = a->turns < b->turns ? a->turns : b->turns;
    for (uint32_t k = 0; k < SEEN_KEYS; k++) for (uint32_t n = 60; n + 60u < turns; n++) {
        int32_t low = 32767, high = -32768, is = a->value[n][k];
        for (uint32_t m = n - 12u; m <= n + 12u; m++) { low = b->value[m][k] < low ? b->value[m][k] : low; high = b->value[m][k] > high ? b->value[m][k] : high; }
        if (is >= low - 30 && is <= high + 30) continue;
        if (first == ~0u) { first = k; first_turn = n; printf("  S24 %s: key %u of pad %u is %d, after loading %d, turn %u\n", what, k % OWN_COUNT, k / OWN_COUNT + 1u, is, b->value[n][k], n); }
        values++;
    }
    if (lost || extra) for (uint32_t which = 0; which < 2u; which++) {
        const heard_t *h = which ? b : a;
        printf("  S24 %s, %s:", what, which ? "after loading" : "before");
        for (uint32_t n = 0, said = 0; n < h->notes && said < 9u; n++) if (h->note[n].velocity && h->note[n].pad == (of_pad[0] ? 0u : a->notes ? a->note[0].pad : 0u)) { printf(" %d:%u", h->note[n].at, h->note[n].note); said++; }
        puts("");
    }
    if (lost) printf("  S24 %s: missing by pad %u %u %u %u, the last at tick %d\n", what, of_pad[0], of_pad[1], of_pad[2], of_pad[3], last);
    printf("  S24 %s: %u notes on, %u events; %u missing, %u too many, at most %u ticks apart, %u of %u values apart\n", what, sounded, a->notes, lost, extra, apart, values, turns * SEEN_KEYS);
    expect(sounded > 40u && turns > 7000u, "S24", "too little was played");
    expect(!lost && !extra, "S24", "other notes play after loading");
    expect(!values, "S24", "a value runs otherwise after loading");
}
static void four_loops(void)
{
    loops_t *l = &instrument.loops;
    l->step = 100;
    for (uint32_t pad = 0; pad < 4u; pad++) {
        loop_t p = loop_of(pad, 8u * TICKS_A_BEAT, 0);
        p.origin = l->top;
        p.state = LOOP_PLAYING;
        if (pad == 1u) { p.own[OWN_PITCH] = 11000; p.own[OWN_NOTE_LENGTH] = 5000; }
        if (pad == 2u) { p.own[OWN_QUANTISE] = 14000; p.own[OWN_SWING] = 9000; p.own[OWN_START] = 4000; }
        for (uint32_t own = 0; own < OWN_PITCH; own++) p.own[own] = (int16_t)(9000u + 300u * own + 100u * pad);
        for (uint32_t own = 0; own < OWN_COUNT; own++) loop_derives(&p, own);
        for (uint32_t n = 0; n < 16u; n++) (void)chain_add(l, p.chain, (note_t){(uint16_t)(n * 480u + n * 37u % 90u), 200, NO_NOTE, (uint8_t)(n % 5u == 4u ? n % 8u : 36u + n), (uint8_t)(60u + n), (uint8_t)(n % 5u), 0});
        loop_put(l, pad, p, instrument_tick(&instrument));
        chain_drop(l, p.chain);
    }
}
static void hand(uint32_t key, int32_t value) { if (key_repeats(key)) hand_turns(&instrument, key, value); else value_to(&instrument, key, value); }
static void moves_one(uint32_t key, uint32_t way)
{
    static const int32_t GOES[3][6] = {{2000, 5000, 9000, 14000, 11000, 6000}, {8192, 8300, 8420, 8540, 8650, 8192}, {0, 16383, 0, 16383, 4000, 4100}};
    for (uint32_t n = 0; n < 24u; n++) { hand(key, GOES[way][n / 4u] + (int32_t)(n % 4u) * (way == 1u ? 25 : GOES[way][n / 4u] < 16000 ? 130 : -130)); runs(35); }
    runs(600);
}
static void stops_and_compares(const char *what, uint32_t rest)
{
    static instrument_t held;
    static uint32_t held_frames;
    if (rest) runs(rest);
    if (plays(&instrument)) presses(PLAY);
    expect(!plays(&instrument), "S24", "PLAY does not stop it");
    levels_out(&instrument, &instrument.now);
    for (uint32_t pad = 0; pad < LOOP_COUNT; pad++) if (instrument.loops.changes >> pad & 1u) {
        loop_t to = instrument.loops.coming[pad];
        to.origin = instrument.loops.loop[pad].origin;
        to.state = instrument.loops.loop[pad].state;
        instrument.loops.loop[pad] = to;
        instrument.loops.changes &= (uint16_t)~(1u << pad);
        instrument.loops.cursor[pad].ready = 0;
        loop_paces(&instrument.loops, pad, to.own[OWN_SPEED]);
        instrument.loops.loop[pad] = loop_unheld(instrument.loops.loop[pad]);
        for (uint32_t own = 0; own < OWN_COUNT; own++) loop_derives(&instrument.loops.loop[pad], own);
    }
    moves_wake(&instrument);
    runs(700);
    uint32_t moved = lines_on(&instrument), full;
    stores(HOLDS_SET, 1);
    full = instrument.store.full;
    expect(instrument.store.state == STORE_DONE, "S24", "the played set is not stored");
    instrument.store.state = STORE_CLOSED;
    printf("  S24 %s: %u moves, %u sectors, full %u\n", what, moved, instrument.places.place[1].parts, full);
    memcpy(&held, &instrument, sizeof held);
    held_frames = frames;
    runs(600);
    runs_to_a_whole_tick();
    plays_into(&heard[0]);
    power_on();
    frames = 0;
    instrument.loops.play = listens;
    runs(600);
    bring_asks(&instrument, 1);
    runs(700);
    expect(instrument.bring.state == BRING_NONE && instrument.notice == SAYS_LOADED, "S24", "the played set is not loaded");
    for (uint32_t n = 0; n < LINE_COUNT; n++) {
        const line_t *e = &instrument.lines.line[n];
        uint32_t own = of_loop(e->key) ? ((uint32_t)e->key - KEY_LOOPS) % OWN_ROOM : (uint32_t)OWN_COUNT;
        if (e->state == LINE_ON && line_runs(e) && own < OWN_COUNT && !line_of_notes(own)) expect(value_at(&instrument, e->key) == e->before, "S24", "before PLAY a moved value does not stand where it stood before the move");
    }
    runs_to_a_whole_tick();
    plays_into(&heard[1]);
    same_heard(what);
    memcpy(&instrument, &held, sizeof held);
    frames = held_frames;
}
static void what_plays(void)
{
    puts("begins S24");
    static const char *const WAYS[] = {"a wide move on every value of a loop", "a move in small steps", "a move from end to end"};
    static char said[80];
    uint32_t wrong = bad;
    load_check = "S24";
    for (uint32_t way = 0; way < 3u; way++) {
        starts_run();
        four_loops();
        runs(100);
        for (uint32_t own = 0; own < OWN_COUNT; own++) moves_one(own_key(own % 4u, own), way);
        moves_one(sound_key(SOUND_LEAD, J_FILTER), way);
        moves_one(sound_key(SOUND_BASS, J_PITCH), way);
        moves_one(KEY_DRUMS + 2u * CONTROL_COUNT + K4, way);
        stops_and_compares(WAYS[way], 1000);
    }
    for (uint32_t own = 0; own < OWN_COUNT; own++) for (uint32_t way = 0; way < 2u; way++) {
        if (!key_repeats(own_key(0, own))) continue;
        starts_run();
        four_loops();
        runs(100);
        for (uint32_t n = 0; n < 12u; n++) { hand(own_key(0, own), 3000 + (int32_t)n * 700); runs(30); }
        if (way) { hand_moves(&instrument, own_key(0, own), 5000, 1, 0); runs(700); }
        snprintf(said, sizeof said, "%s %u", way ? "a loop set flat, value" : "PLAY while the hand moves value", own);
        stops_and_compares(said, way ? 1000 : 0);
    }
    starts_run();
    four_loops();
    runs(100);
    instrument_pad(&instrument, 6, 100);
    runs(30);
    instrument_pad(&instrument, 6, 0);
    for (uint32_t n = 0; n < 30u; n++) { instrument_key(&instrument, 20, n % 2u ? 0 : 100); hand(sound_key(instrument.now.sound, J_FILTER), 3000 + (int32_t)n * 300); runs(40); }
    int taken = 0;
    for (uint32_t n = 0; n < LINE_COUNT; n++) taken |= instrument.lines.line[n].taking;
    printf("  S24 the move is being taken: %d, a loop is recorded: %d\n", taken, instrument.loops.take != NO_PAD);
    instrument.store.state = STORE_OPEN;
    instrument.store.place = 1;
    expect(!store_offers(&instrument), "S24", "STORE is offered while a loop is recorded");
    instrument.store.state = STORE_CLOSED;
    presses(PLAY);
    for (uint32_t n = 0; n < LINE_COUNT; n++) if (instrument.lines.line[n].state == LINE_ON) printf("  S24 after PLAY: move of key %u on pad %u, being taken %u, %u nodes, span %u; its loop's state %u, length %u\n", instrument.lines.line[n].key, instrument.lines.line[n].pad + 1u, instrument.lines.line[n].taking, instrument.lines.line[n].nodes, instrument.lines.line[n].span, instrument.loops.loop[instrument.lines.line[n].pad].state, instrument.loops.loop[instrument.lines.line[n].pad].content);
    stops_and_compares("PLAY while a loop and a move are taken", 100);
    load_check = "S19";
    result("S24", "after storing, a power cut and loading the same plays: every value of a loop moved, set flat, stopped under the hand", wrong);
}

static void over_itself(void)
{
    uint32_t most = 0, least_refused = ~0u;
    for (uint32_t notes = 16; notes <= 128u; notes += 16u) {
        empty_keyboard();
        large(16, notes, 0, 0, 0, 0, 0);
        stores(HOLDS_SET, 1);
        if (instrument.store.state != STORE_DONE) continue;
        brings(1);
        if (instrument.notice == SAYS_LOADED) most = 16u * notes;
        else if (least_refused == ~0u) least_refused = 16u * notes;
    }
    printf("  S29 a set loaded over itself: goes with %u notes, says FULL with %u\n", most, least_refused == ~0u ? 0u : least_refused);
}

static void kinds(void)
{
    uint32_t wrong = bad;
    load_check = "S28";
    for (uint32_t n = 0; n < sizeof STORES; n++) for (uint32_t s = 0; STORES[n] != HOLDS_NOTHING && s < SOUND_DRUMS; s++) {
        empty_keyboard();
        set_of(20, 3, 4);
        mixes(&instrument.now, n * 3u + s);
        touches(&instrument.now, 120, 900);
        instrument.now.sound = (uint8_t)s;
        instrument.now.sung[2] = 2;
        instrument.now.sung_note[2] = 61;
        instrument.now.chord[s] = 3;
        tempo_set(&instrument, 133500);
        stores(STORES[n], STORES[n] == HOLDS_START ? 0 : 3);
        expect(instrument.store.state == STORE_DONE, "S28", "one of the five kinds is not stored");
    }
    load_check = "S19";
    result("S28", "a set, loops, a sound, a kit and the start state each come back", wrong);
}

static void seals(uint32_t sector, uint32_t layout)
{
    uint8_t *at = chip.mem + PLACES_FROM + sector * SECTOR_BYTES;
    sector_head_t h;
    memcpy(&h, at, sizeof h);
    if (h.magic != PLACE_MAGIC) return;
    h.layout = (uint8_t)layout;
    h.check = check_of(0, at + SECTOR_HEAD, h.length);
    h.head_check = check_of(0, &h, sizeof h - 4u);
    memcpy(at, &h, sizeof h);
}
static void old_layouts(void)
{
    uint32_t wrong = bad;
    for (uint32_t layout = 0; layout < 256u; layout++) {
        if (layout == PLACE_LAYOUT) continue;
        furnished();
        for (uint32_t s = 0; s < PLACE_SECTORS; s++) seals(s, layout);
        memcpy(before, chip.mem, sizeof before);
        power_on();
        uint32_t there = 0;
        for (uint32_t p = 0; p < PLACES; p++) there += instrument.places.place[p].holds != 0;
        expect(!there && !mb_saved.valid && free_now() == PLACE_SECTORS, "S25", "something of another layout is taken");
        expect(!memcmp(before, chip.mem, sizeof before), "S25", "a start changes what lies there in another layout");
        brings(1);
        expect(instrument.notice == SAYS_NOT_THERE, "S25", "a set of another layout is brought");
        new_set();
        expect(instrument.store.state == STORE_DONE && loads(HOLDS_SET, 1), "S25", "a new set over another layout does not come back");
    }
    result("S25", "whatever lies there in one of 255 other layouts is an empty place, and storing goes on", wrong);
}

static void small_rich(void)
{
    empty_keyboard();
    set_of(0, 0, 1);
    mixes(&instrument.now, 7);
    touches(&instrument.now, 6, 900);
    for (uint32_t m = 0; m < 3u; m++) { mixes(&instrument.moment[m], m + 2u); touches(&instrument.moment[m], 5, 100u * m); instrument.moment[m].sung[m] = 1; }
    for (uint32_t m = 3; m < MOMENTS; m++) instrument.moment[m].used = 0;
    instrument.loops.step = 100;
    for (uint32_t pad = 0; pad < 2u; pad++) {
        loop_t p = loop_of(pad, 4u * TICKS_A_BEAT, 3);
        for (uint32_t n = 0; n < 3u; n++) (void)chain_add(&instrument.loops, p.chain, (note_t){(uint16_t)(n * 480u), 200, NO_NOTE, (uint8_t)(50u + n), 100, (uint8_t)(n % 5u), 0});
        instrument.loops.loop[pad] = p;
    }
    line_of(own_key(0, OWN_FILTER), 0, 256, 2, 0);
    line_of(own_key(1, OWN_START), 1, 130, 4, 0);
    line_flat(&instrument.lines, lines_begin(&instrument.lines, sound_key(SOUND_LEAD, J_FILTER), 0, 7000, 8000, 100));
    value_to(&instrument, sound_key(SOUND_LEAD, J_FILTER), 7000);
    for (uint32_t n = 0; n < 3u; n++) (void)phrase_add(&instrument.phrase, n * 480u, 200u, 48u + n, 90u);
    for (uint32_t n = 0; n < LINE_COUNT; n++) instrument.lines.line[n].touched = 0;
}
static uint8_t *data_of(uint32_t place) { return chip.mem + PLACES_FROM + instrument.places.place[place].sector[0] * SECTOR_BYTES + SECTOR_HEAD; }
static void number_put(uint8_t *at, uint32_t number) { at[0] = (uint8_t)number; at[1] = (uint8_t)(number >> 8); }
static uint32_t choices_apart(const set_t *a, const set_t *b)
{
    uint32_t apart = !choice_same(a, b, J_KIT);
    for (uint32_t s = 0; s < SOUND_DRUMS; s++) apart |= (uint32_t)!choice_same(a, b, s * JOB_ROOM + J_SOUND) << (s + 1u);
    return apart;
}
static void unknown_numbers(void)
{
    static const uint32_t NUMBERS[] = {0, 999, 32768, 65535};
    static instrument_t was;
    uint32_t wrong = bad, tries = 0;
    small_rich();
    stores(HOLDS_SET, 1);
    expect(instrument.store.state == STORE_DONE && instrument.places.place[1].parts == 1u, "S26", "the small set is not one sector");
    memcpy(before, chip.mem, sizeof before);
    memcpy(&was, &instrument, sizeof was);
    for (uint32_t which = 0; which < 4u; which++) for (uint32_t field = 0; field < 5u; field++) for (uint32_t n = 0; n < 5u; n++) {
        memcpy(chip.mem, before, sizeof before);
        memcpy(&instrument, &was, sizeof was);
        uint8_t *data = data_of(1), wanted[13] = {0};
        const set_t *s = which ? &was.moment[which - 1u] : &was.now;
        uint32_t length = instrument.places.place[1].length[0], at = 0, found = 0, first = which ? 2u : 1u;
        wanted[0] = which ? PART_MOMENT : PART_NOW;
        if (which) wanted[1] = (uint8_t)(which - 1u);
        number_put(wanted + first, (uint32_t)s->value[0][J_KIT]);
        for (uint32_t k = 0; k < SOUND_DRUMS; k++) number_put(wanted + first + 2u + 2u * k, (uint32_t)s->value[k][J_SOUND]);
        for (uint32_t b = 0; b + 12u < length; b++) if (!memcmp(data + b, wanted, first + 10u)) { at = b; found++; }
        expect(found == 1u, "S26", "the place of the numbers is not found");
        number_put(data + at + first + 2u * field, n < 4u ? NUMBERS[n] : field ? sound_of(field % SOUND_DRUMS, 0) : 777u);
        seals(instrument.places.place[1].sector[0], PLACE_LAYOUT);
        power_on();
        brings(1);
        tries++;
        expect(instrument.bring.state == BRING_NONE && instrument.notice == SAYS_SOUND_GONE, "S26", "an unknown number is not told");
        expect(!loops_differ(&was, &instrument) && !lines_differ(&was, &instrument, 1), "S26", "an unknown number takes loops or moves with it");
        expect(!memcmp(&was.phrase, &instrument.phrase, sizeof was.phrase), "S26", "an unknown number takes the phrase with it");
        for (uint32_t one = 0; one < 4u; one++) {
            const set_t *a = one ? &was.moment[one - 1u] : &was.now, *b = one ? &instrument.moment[one - 1u] : &instrument.now;
            uint32_t apart = choices_apart(a, b);
            if (one != which) expect(!sets_differ(a, b, !one, 1), "S26", "an unknown number changes another set");
            else expect(!(apart & ~(1u << field)) && b->used == a->used && b->root == a->root && !memcmp(a->level, b->level, sizeof a->level) && !memcmp(a->sung, b->sung, sizeof a->sung), "S26", "an unknown number changes more than its own sound or kit");
            if (one == which && field) expect(snd_sound_numbered((uint32_t)b->value[field - 1u][J_SOUND]) && snd_sound_numbered((uint32_t)b->value[field - 1u][J_SOUND])->patch.kind == field - 1u, "S26", "an unknown sound becomes one of another kind");
        }
    }
    printf("  S26 %u sets with a number that is not there\n", tries);
    result("S26", "a number that is not there falls back alone and is told", wrong);
}

static void in_range(void)
{
    const instrument_t *i = &instrument;
    uint32_t notes = 0, sets = 1u + MOMENTS;
    for (uint32_t m = 0; m < sets; m++) {
        const set_t *s = m ? &i->moment[m - 1u] : &i->now;
        if (m && !s->used) continue;
        for (uint32_t key = 0; key < KEY_LOOPS; key++) if (counts_key(key)) expect(*word_of(s, key) >= 0 && *word_of(s, key) <= VALUE_TOP, "S27", "a value of a set is out of range");
        expect(s->sound < SOUND_DRUMS && s->root < 12u, "S27", "the sound or root is out of range");
        for (uint32_t n = 0; n < LEVELS; n++) expect(s->level[n] < 128u, "S27", "a level is out of range");
        for (uint32_t n = 0; n < SOUND_COUNT; n++) expect(s->chord[n] < CHORDS && s->moves[n] <= SND_MOVED && s->wave[n] <= SND_WAVES, "S27", "chord, moves or wave out of range");
        for (uint32_t d = 0; d < KIT_DRUMS; d++) expect(s->sung[d] <= SOUND_DRUMS && s->sung_note[d] < 128u, "S27", "a sung drum is out of range");
    }
    for (uint32_t c = 0; c < CHAIN_COUNT; c++) {
        uint32_t count = 0;
        if (!i->loops.chain[c].owners) continue;
        for (uint32_t n = i->loops.chain[c].head; n != NO_NOTE && count <= NOTE_COUNT; n = i->loops.note[n].next) {
            count++;
            expect(i->loops.note[n].note < 128u && i->loops.note[n].velocity && i->loops.note[n].velocity < 128u && i->loops.note[n].part <= KO_PART && i->loops.note[n].length, "S27", "a note is out of range");
        }
        expect(count == i->loops.chain[c].count, "S27", "the notes of a loop are miscounted");
        notes += count;
    }
    expect(notes == i->loops.notes_used, "S27", "notes are lost for good");
    for (uint32_t pad = 0; pad < LOOP_COUNT; pad++) {
        const loop_t *p = &i->loops.loop[pad];
        if (!loop_full(p)) continue;
        expect(p->content >= SHORTEST && p->content <= LONGEST && p->copied >= SHORTEST && p->copied <= LONGEST && p->room <= LONGEST && p->speed >= -3 && p->speed <= 3 && p->start < loop_period(p), "S27", "a loop is out of range");
        for (uint32_t own = 0; own < OWN_COUNT; own++) expect(p->own[own] >= 0 && p->own[own] <= VALUE_TOP, "S27", "a loop's value is out of range");
        for (uint32_t n = i->loops.chain[p->chain].head; n != NO_NOTE; n = i->loops.note[n].next) expect(i->loops.note[n].at < p->content, "S27", "a note lies behind the end of its loop");
    }
    uint32_t nodes = 0;
    for (uint32_t n = 0; n < LINE_COUNT; n++) {
        const line_t *e = &i->lines.line[n];
        uint32_t count = 0;
        if (e->state == LINE_FREE) continue;
        nodes += e->nodes;
        expect(e->state != LINE_COMING || i->bring.state != BRING_NONE, "S27", "a move stays half brought");
        if (e->state != LINE_ON) continue;
        expect(e->pad < LOOP_COUNT && (e->nodes ? key_repeats(e->key) : key_known(e->key)) && e->live >= 0 && e->live <= VALUE_TOP && e->before >= 0 && e->before <= VALUE_TOP, "S27", "a move is out of range");
        for (uint32_t p = e->nodes ? e->head : (uint32_t)NO_NODE; p != NO_NODE && count <= LINE_NODES; p = i->lines.node[p].next) { count++; expect(p < LINE_NODES && i->lines.node[p].at < e->span && i->lines.node[p].value >= 0 && i->lines.node[p].value <= VALUE_TOP, "S27", "a point of a move is out of range"); }
        expect(count == e->nodes && (!count || (e->span <= LONGEST && e->from < e->span && e->at < e->span)), "S27", "a move's points are miscounted");
    }
    expect(nodes == i->lines.used, "S27", "room for moves is lost for good");
    expect(i->beat.bpm >= BPM_LOWEST && i->beat.bpm <= BPM_HIGHEST, "S27", "the tempo is out of range");
}
static void early_hits(void)
{
    static const uint32_t EARLY[] = {0, 15, 40, 55, 90};
    static char said[80];
    uint32_t wrong = bad;
    puts("begins S36");
    load_check = "S36";
    for (uint32_t others = 0; others < 2u; others++) for (uint32_t held = 0; held < 2u; held++) for (uint32_t e = 0; e < sizeof EARLY / sizeof *EARLY; e++) {
        starts_run();
        if (others) { four_loops(); runs(900); }
        instrument_key(&instrument, 20, 101);
        if (EARLY[e] > 10u && !held) { runs(10); instrument_key(&instrument, 20, 0); runs(EARLY[e] - 10u); } else runs(EARLY[e]);
        instrument_pad(&instrument, 6, 100);
        runs(30);
        instrument_pad(&instrument, 6, 0);
        runs(40);
        instrument_key(&instrument, 20, 0);
        runs(80);
        for (uint32_t n = 0; n < 12u; n++) { instrument_key(&instrument, 21u + n % 9u, 100); runs(70); instrument_key(&instrument, 21u + n % 9u, 0); runs(80); }
        instrument_pad(&instrument, 6, 100);
        runs(30);
        instrument_pad(&instrument, 6, 0);
        runs(600);
        const loop_t *p = &instrument.loops.loop[6];
        uint32_t notes = loop_full(p) && p->chain != NO_CHAIN ? instrument.loops.chain[p->chain].count : 0u;
        snprintf(said, sizeof said, "a hit %u ms before the pad, %s, %s", EARLY[e], held ? "held over it" : "let go before", others ? "beside four loops" : "the first take");
        printf("  S36 %s: %u notes in a loop of %u\n", said, notes, p->content);
        expect(notes == (EARLY[e] <= 60u ? 13u : 12u), "S36", "the early hit is lost, doubled, or taken although it was too early");
        stops_and_compares(said, 100);
    }
    load_check = "S19";
    result("S36", "a take begun by a hit just before the pad sounds the same after storing, a power cut and loading", wrong);
}

static void out_of_range(void)
{
    puts("begins S27");
    static const uint8_t VALUES[] = {0, 1, 2, 0x40, 0x7F, 0x80, 0xBF, 0xFF};
    static instrument_t was, fresh;
    static snd_rig_t fresh_rig;
    uint32_t wrong = bad, loaded = 0, refused = 0;
    for (uint32_t kind = 0; kind < sizeof STORES; kind++) {
        uint32_t holds = STORES[kind], place = holds == HOLDS_START ? 0u : 1u;
        if (holds == HOLDS_NOTHING) continue;
        small_rich();
        instrument.now.sung[1] = 2;
        stores(holds, place);
        expect(instrument.store.state == STORE_DONE && instrument.places.place[place].parts == 1u, "S27", "the small one is not one sector");
        memcpy(before, chip.mem, sizeof before);
        uint32_t length = instrument.places.place[place].length[0];
        power_on();
        four_loops();
        memcpy(&fresh, &instrument, sizeof fresh);
        memcpy(&fresh_rig, &rig, sizeof rig);
        for (uint32_t at = 0; at < length; at++) for (uint32_t n = 0; n < sizeof VALUES + 9u; n++) {
            memcpy(chip.mem + PLACES_FROM, before + PLACES_FROM, PLACE_SECTORS * SECTOR_BYTES);
            memcpy(&instrument, &fresh, sizeof fresh);
            memcpy(&rig, &fresh_rig, sizeof rig);
            uint8_t *data = data_of(place);
            if (n < sizeof VALUES) data[at] = VALUES[n];
            else if (n < sizeof VALUES + 8u) data[at] ^= (uint8_t)(1u << (n - sizeof VALUES));
            else for (uint32_t b = at; b < length; b++) data[b] = (uint8_t)chance(256);
            seals(instrument.places.place[place].sector[0], PLACE_LAYOUT);
            memcpy(&was, &instrument, sizeof was);
            if (place) brings(place); else start_brings(&instrument, &STORE_FLASH);
            expect(instrument.bring.state == BRING_NONE, "S27", "loading never ends");
            if (instrument.notice == SAYS_FULL) { refused++; expect(!loops_differ(&was, &instrument) && !sets_differ(&was.now, &instrument.now, 0, 1), "S27", "a refused set changes what was there"); }
            else loaded++;
            in_range();
            frames = 0;
            instrument.loops.stopped = 0;
            for (uint32_t turns = 0; turns < 24u; turns++) { instrument_run(&instrument, (uint32_t)((uint64_t)frames * 17u / 750u), SND_BLOCK); frames += SND_BLOCK * (turns % 8u ? 1u : 40u); }
            in_range();
        }
        printf("  S27 kind %u: %u bytes, each with %u other values\n", holds, length, (uint32_t)sizeof VALUES + 9u);
    }
    printf("  S27 %u loaded, %u refused\n", loaded, refused);
    expect(loaded && refused, "S27", "both were not seen");
    result("S27", "any byte of a stored thing changed under a good check: nothing out of range, nothing lost, it runs on", wrong);
}

static void old_twice(void) { power_on(); set_of(28, 1, 7); stores(HOLDS_SET, 1); power_on(); set_of(26, 1, 8); stores(HOLDS_SET, 1); }
static void fills_up(void) { for (uint32_t p = 1; p <= PLACE_LAST; p++) if (!instrument.places.place[p].holds) { power_on(); set_of(0, 0, p); stores(HOLDS_SOUND, p); } }
static void empties_one(void) { stores(HOLDS_NOTHING, 1); }
static void emptied(void) { old_twice(); fills_up(); power_on(); empties_one(); expect(instrument.store.state == STORE_DONE && !instrument.places.place[1].holds, "S30", "a place is not emptied"); }
static void small_over(void) { set_of(0, 0, 9); stores(HOLDS_SOUND, 1); }
static void over_itself_again(void) { brings(1); instrument.now.level[2] = 77u; stores(HOLDS_SET, 1); }
static void emptying(void)
{
    puts("begins S30");
    prepares = old_twice;
    cuts("S30", "a place emptied by hand", 1, empties_one);
    cuts("S30", "a sound over a large set", 1, small_over);
    cuts("S30", "a set over itself", 1, over_itself_again);
    prepares = emptied;
    cuts("S30", "a set into the sectors that were emptied", 1, new_set);
    prepares = nothing_more;
}

static void sized(uint32_t parts)
{
    if (parts < 2u) set_of(0, 0, 1); else large(16, parts * 32u - 24u, parts > 3u ? 8u : 0u, 100, 0, 0, 0);
}
static screen_live_t live;
static screen_view_t view;
static void screen_reads(uint32_t what, uint32_t place, const char *word, const char *where)
{
    scr_player_store(&live, &instrument, &view);
    int right = !strcmp(SCR_STORE_WORD[view.store % SCR_STORE_STATES], word) && !strcmp(view.store_where, where);
    if (!right) printf("  the screen says %s, %s instead of %s, %s (kind %u, place %u, state %u)\n", SCR_STORE_WORD[view.store % SCR_STORE_STATES], view.store_where, word, where, what, place, instrument.store.state);
    expect(right, "S34", "the screen says something else than what is there");
}
static void bad_emptying(void)
{
    static const char *const WAYS[] = {"the chip takes no erase", "the second erase is not taken", "the erase takes 600 ms, told as an error, and is done"};
    uint32_t wrong = bad;
    puts("begins S34");
    for (uint32_t start = 0; start < 2u; start++) for (uint32_t way = 0; way < 3u; way++) {
        memcpy(chip.mem, first_chip, sizeof chip.mem);
        power_on();
        pairs(4);
        set_of(0, 0, 6);
        stores(HOLDS_SOUND, 2);
        if (start) { stores(HOLDS_START, 0); if (way == 1u) { instrument.now.root = 3; stores(HOLDS_START, 0); } }
        else { power_on(); set_of(34, 3, 2); stores(HOLDS_SET, 1); expect(instrument.places.place[1].parts > 1u, "S34", "the set has only one sector"); }
        uint32_t place = start ? 0u : 1u, what = start ? 4u : 5u;
        power_on();
        seen_t was = seen();
        if (way < 2u) { chip.wants_write = 0; chip.deaf_from = way + 1u; } else chip.slow = 1;
        instrument.store = (store_t){.state = STORE_WRITES, .what = (uint8_t)what, .place = 1};
        store_turn();
        chip.deaf_from = chip.slow = 0;
        int there = instrument.places.place[place].holds != 0;
        expect(there == (way == 0u || (start && way == 1u)), "S34", "the memory knows another state than the chip");
        expect(instrument.store.state == STORE_FAILED, "S34", "a reported error is told as done");
        if (way == 0u || (start && way == 1u)) screen_reads(what, place, "NOT EMPTIED", start ? "MY START" : "1 WHOLE SET");
        else screen_reads(what, place, "WRITE FAILED", start ? "START IS GONE" : "1 IS GONE");
        printf("  S34 %s, %s: state %u, %s, %s\n", start ? "the start state" : "a set of several sectors", WAYS[way], instrument.store.state, SCR_STORE_WORD[view.store % SCR_STORE_STATES], view.store_where);
        places_t knew = instrument.places;
        power_on();
        seen_t is = seen();
        for (uint32_t p = 0; p < PLACES; p++) {
            expect(knew.place[p].holds == instrument.places.place[p].holds && knew.place[p].serial == instrument.places.place[p].serial, "S34", "a restart finds something else than was shown");
            expect(p == place && !there ? !is.place[p].holds : same_kept(&was.place[p], &is.place[p]), "S34", "a failed emptying changes another place or half a set comes back");
        }
        if (!start) { brings(1); expect(instrument.notice == (there ? SAYS_LOADED : SAYS_NOT_THERE), "S34", "the set left loads or not, against what is shown"); }
        power_on();
        stores(start ? HOLDS_START : HOLDS_NOTHING, 1);
        expect(instrument.store.state == STORE_DONE && !instrument.places.place[place].holds, "S34", "emptying once more does not go");
        screen_reads(what, place, "EMPTIED", start ? "START IS EMPTY" : "1 IS EMPTY");
    }
    result("S34", "an erase that is refused, stops half way or reports an error although it was done: what the screen says is what a restart finds", wrong);
}
static void every_fill(void)
{
    uint32_t wrong = bad, tries = 0, refused = 0, seen_parts = 0, half_seen = 0, none_seen = 0;
    puts("begins S33");
    for (uint32_t paired = 0; paired < 2u; paired++) for (uint32_t started = 0; started < 2u; started++) for (uint32_t others = 0; others < PLACE_LAST; others++) for (uint32_t old = 0; old < 4u; old++) for (uint32_t want = 1; want <= 4u; want++) {
        memcpy(chip.mem, first_chip, sizeof chip.mem);
        power_on();
        if (paired) pairs(4);
        if (started) stores(HOLDS_START, 0);
        for (uint32_t p = 0; p < others; p++) if (p || want == 1u) stores(HOLDS_SOUND, 2u + p); else { power_on(); sized(2); stores(HOLDS_SET, 2); }
        if (old) { power_on(); sized(old); stores(old > 1u ? HOLDS_SET : HOLDS_SOUND, 1); if (instrument.store.state != STORE_DONE) continue; }
        power_on();
        sized(want);
        writer_t w;
        uint32_t what = want > 1u ? 0u : 2u, had = instrument.places.place[1].holds ? instrument.places.place[1].parts : 0u, frees = free_now(), spare = instrument.places.place[PLACE_PAIRING].holds ? 1u : 2u, acts = chip.acts;
        instrument.store = (store_t){.state = STORE_OPEN, .what = (uint8_t)what, .place = 1, .weighed = instrument.revision - 1u};
        store_weighs(&instrument, &w);
        uint32_t told_parts = instrument.store.wants, told_frees = instrument.store.frees, told_full = instrument.store.full;
        expect(chip.acts == acts, "S33", "weighing writes");
        scr_player_store(&live, &instrument, &view);
        uint32_t less = told_frees && told_parts > told_frees ? ((told_parts - told_frees) * 100u + told_parts - 1u) / told_parts : 0u;
        expect(!strcmp(SCR_STORE_WORD[view.store % SCR_STORE_STATES], "TOO BIG") == (told_parts > told_frees), "S33", "TOO BIG is said or not, against the rule");
        if (told_parts > told_frees) {
            expect(view.too_big == less && view.fewer == (what == 0u && told_frees), "S33", "TOO BIG names another part, or the wrong way out");
            if (told_parts == 2u && told_frees == 1u) { half_seen++; expect(view.too_big == 50u && view.fewer, "S33", "two sectors with one free is not 50 % less"); }
            if (!told_frees) { none_seen++; expect(!view.too_big && !view.fewer, "S33", "with nothing free the screen does not say EMPTY A PLACE"); }
        }
        seen_t was = seen();
        stores(STORES[what], 1);
        int goes = instrument.store.state == STORE_DONE;
        uint32_t parts = told_parts, room = frees + had > spare ? frees + had - spare : 0u;
        if (room > frees) room = frees;
        if (goes) expect(instrument.places.place[1].parts == told_parts, "S33", "STORE weighs another size than it writes");
        expect(goes == (parts <= room), "S33", "a set goes or not against the rule of the free sectors");
        expect(told_full == !goes && told_frees == room, "S33", "the screen is told another room than there is");
        power_on();
        seen_t is = seen();
        for (uint32_t p = 0; p < PLACES; p++) if (!goes || p != 1u) expect(same_kept(&was.place[p], &is.place[p]), "S33", "after the start another place or the refused one has changed");
        if (goes) expect(is.place[1].holds == STORES[what], "S33", "after the start the stored one is not there");
        tries++;
        refused += !goes;
        seen_parts |= 1u << parts;
    }
    printf("  S33 %u fills tried, %u refused, sizes seen 0x%x\n", tries, refused, seen_parts);
    printf("  S33 two to write with one free: %u times, none free: %u times\n", half_seen, none_seen);
    expect(tries > 200u && refused > 20u && seen_parts >> 4 && half_seen && none_seen, "S33", "too few fills were seen");
    result("S33", "every fill, with and without a pairing and a start state: weighed, refused and written by one rule, and the start after it", wrong);
}

static void runs_whole(uint32_t ms)
{
    for (uint32_t until = instrument.ms + ms; instrument.ms < until;) {
        instrument_run(&instrument, (uint32_t)((uint64_t)frames * 17u / 750u), SND_BLOCK);
        frames += SND_BLOCK;
        store_turn();
    }
}
static void store_page(int32_t what, uint32_t place)
{
    instrument_button(&instrument, OCTAVE_DOWN, 1);
    instrument_button(&instrument, OCTAVE_UP, 1);
    runs_whole(1100);
    instrument_button(&instrument, OCTAVE_DOWN, 0);
    instrument_button(&instrument, OCTAVE_UP, 0);
    runs_whole(50);
    expect(instrument.store.state == STORE_OPEN, "S32", "STORE does not open");
    instrument_turn(&instrument, K1, what * STORE_KNOB_STEP);
    runs_whole(20);
    for (uint32_t n = 0; n < 12u && instrument.store.place != place; n++) { instrument_turn(&instrument, K8, instrument.store.place < place ? STORE_KNOB_STEP : -STORE_KNOB_STEP); runs_whole(20); }
    expect(STORES[instrument.store.what] == HOLDS_NOTHING && instrument.store.place == place, "S32", "EMPTY is not reached by the knobs");
}
static void held_button(void)
{
    static const char *const WAYS[] = {"held for a second", "let go after 900 ms", "K1 turned during the hold", "K8 turned during the hold", "a key during the hold", "a loop starts during the hold", "power cut during the hold", "held for 12 s with a key held from 500 ms on", "OCTAVE- during the hold", "pressed 9.5 s after the last touch"};
    uint32_t wrong = bad;
    puts("begins S32");
    for (uint32_t way = 0; way < sizeof WAYS / sizeof *WAYS; way++) {
        furnished();
        power_on();
        frames = 0;
        runs_whole(700);
        if (way == 5u) { four_loops(); instrument.loops.stopped = 1; }
        seen_t was = seen();
        store_page(5, 1);
        if (way == 9u) runs_whole(9500);
        expect(instrument.store.state == STORE_OPEN, "S32", "STORE closed too early");
        uint32_t acts = chip.acts;
        instrument_button(&instrument, OCTAVE_UP, 1);
        runs_whole(way == 7u ? 500 : 900);
        expect(chip.acts == acts, "S32", "something is written before a second of holding");
        if (way == 1u) instrument_button(&instrument, OCTAVE_UP, 0);
        if (way == 2u) instrument_turn(&instrument, K1, -40);
        if (way == 3u) instrument_turn(&instrument, K8, 40);
        if (way == 4u || way == 7u) instrument_key(&instrument, 20, 100);
        if (way == 5u) instrument_button(&instrument, PLAY, 1);
        if (way == 8u) instrument_button(&instrument, OCTAVE_DOWN, 1);
        if (way == 6u) power_on();
        else runs_whole(300);
        if (way == 4u) instrument_key(&instrument, 20, 0);
        if (way != 6u) runs_whole(way == 7u ? 12000 : 2000);
        int gone = !instrument.places.place[1].holds, wanted = way == 0u || way == 9u;
        expect(gone == wanted, "S32", WAYS[way]);
        if (!wanted) expect(chip.acts == acts, "S32", "a hold called off still writes");
        if (way == 7u) expect(instrument.store.state == STORE_CLOSED, "S32", "STORE does not close by itself while the button stays held");
        power_on();
        seen_t is = seen();
        for (uint32_t p = 0; p < PLACES; p++) if (p != 1u || !wanted) expect(same_kept(&was.place[p], &is.place[p]), "S32", "after the start something else is gone");
        if (wanted) expect(!is.place[1].holds, "S32", "after the start the emptied place is back");
        printf("  S32 %s: %s\n", WAYS[way], gone ? "emptied" : "nothing written");
    }
    result("S32", "EMPTY by hand: only a whole second of holding writes", wrong);
}

enum { EVENTS = 6, STEPS_MOST = 4000000 };
static struct { uint32_t at, kind, with; } event[EVENTS];
static volatile uint32_t steps, next_event, endless;
static sigjmp_buf out_of_walk;
static void happens(uint32_t kind, uint32_t with)
{
    uint32_t pad = with % 8u;
    switch (kind) {
    case 0: instrument_pad(&instrument, pad, 100); break;
    case 1: instrument_pad(&instrument, pad, 0); break;
    case 2: instrument_key(&instrument, 10u + with % 20u, with & 64u ? 100 : 0); break;
    case 3: loops_erase(&instrument.loops, pad, instrument_tick(&instrument)); break;
    case 4: (void)loops_undo(&instrument.loops, NO_PAD, instrument_tick(&instrument)); break;
    case 5: if (loop_full(&instrument.loops.loop[pad])) hand(own_key(pad, with % OWN_COUNT), (int32_t)(with * 37u % 16000u)); break;
    case 6: instrument_button(&instrument, PLAY, (int)(with & 1u)); break;
    case 7: if (with % 3u == 1u || !instrument.half_double) speed_all(&instrument, (int32_t)(with % 3u) - 1); break;
    case 8: { loops_t *l = &instrument.loops; loops_erase(l, pad, instrument_tick(&instrument)); loop_t p = loop_of(pad, 4u * TICKS_A_BEAT, with); for (uint32_t n = 0; n < 40u; n++) (void)chain_add(l, p.chain, (note_t){(uint16_t)(n * 90u), 60, NO_NOTE, (uint8_t)(40u + n), 90, 1, 0}); loop_put(l, pad, p, instrument_tick(&instrument)); chain_drop(l, p.chain); break; }
    case 9: for (uint32_t n = with % LINE_COUNT; n < LINE_COUNT; n += 3u) line_drop(&instrument.lines, &instrument.lines.line[n]); break;
    default: if (loop_full(&instrument.loops.loop[pad]) && !lines_find(&instrument.lines, own_key(pad, OWN_FILTER))) line_of(own_key(pad, OWN_FILTER), pad, 30, with % 50u, 90); break;
    }
    for (uint32_t n = 0; n < 1u + with % 3u; n++) { instrument_run(&instrument, (uint32_t)((uint64_t)frames * 17u / 750u), SND_BLOCK); frames += SND_BLOCK; }
}
extern void (*cover_hook)(void);
static void step_seen(void)
{
    if (++steps > STEPS_MOST) { endless = 1; siglongjmp(out_of_walk, 1); }
    while (next_event < EVENTS && event[next_event].at <= steps) { uint32_t n = next_event++; happens(event[n].kind, event[n].with); }
}
static void stepped(int number, siginfo_t *about, void *context)
{
    (void)number;
    (void)about;
    (void)context;
    step_seen();
}
#define STEPS_ON() __asm__ volatile("subq $256, %%rsp; pushfq; orq $0x100, (%%rsp); popfq; addq $256, %%rsp" ::: "cc", "memory")
#define STEPS_OFF() __asm__ volatile("subq $256, %%rsp; pushfq; andq $-257, (%%rsp); popfq; addq $256, %%rsp" ::: "cc", "memory")
static __attribute__((noinline)) void walks(writer_t *w, uint32_t fine)
{
    steps = 0;
    if (sigsetjmp(out_of_walk, 1)) { cover_hook = 0; return; }
    if (!fine) {
        cover_hook = step_seen;
        store_weighs(&instrument, w);
        cover_hook = 0;
        return;
    }
    STEPS_ON();
    store_weighs(&instrument, w);
    STEPS_OFF();
}
static void weighing(void)
{
    static instrument_t begins, twin;
    static snd_rig_t begins_rig;
    static uint8_t begins_tape[sizeof tape];
    static int16_t begins_room[SND_REVERB_WORDS];
    static struct { uint32_t before; writer_t w; uint32_t after; } kept;
    uint32_t wrong = bad, all_steps = 0, fired = 0, torn = 0, longest = 0;
    puts("begins S31");
    struct sigaction act = {.sa_sigaction = stepped, .sa_flags = SA_SIGINFO}, old;
    sigaction(SIGTRAP, &act, &old);
    starts_run();
    set_of(0, 0, 1);
    instrument.loops.step = 100;
    for (uint32_t pad = 0; pad < 6u; pad++) {
        loop_t p = loop_of(pad, 4u * TICKS_A_BEAT, 3);
        for (uint32_t n = 0; n < 12u; n++) (void)chain_add(&instrument.loops, p.chain, (note_t){(uint16_t)(n * 300u), 200, NO_NOTE, (uint8_t)(50u + n), 100, (uint8_t)(n % 5u), 0});
        loop_put(&instrument.loops, pad, p, instrument_tick(&instrument));
        chain_drop(&instrument.loops, p.chain);
        line_of(own_key(pad, OWN_DECAY), pad, 20, pad, 90);
    }
    instrument.loops.stopped = 1;
    for (uint32_t m = 1; m < MOMENTS; m++) instrument.moment[m].used = 0;
    stores(HOLDS_SOUND, 2);
    instrument.store = (store_t){.state = STORE_OPEN, .what = 0, .place = 1, .weighed = instrument.revision - 1u};
    memcpy(&begins, &instrument, sizeof begins);
    memcpy(&begins_rig, &rig, sizeof rig);
    memcpy(begins_tape, tape, sizeof tape);
    memcpy(begins_room, room, sizeof room);
    uint32_t begins_frames = frames, right = 0;
    for (uint32_t fine = 0; fine < 2u; fine++) {
    time_t since = time(0);
    uint32_t tries = 0;
    fired = torn = all_steps = 0;
    for (uint32_t try = 0; try < 400u && (!fine || time(0) - since < 40); try++, tries++) {
        for (uint32_t n = 0; n < EVENTS; n++) { event[n].at = !try ? ~0u : 1u + chance(longest); event[n].kind = chance(11); event[n].with = chance(1000); }
        for (uint32_t n = 1; n < EVENTS; n++) for (uint32_t m = n; m && event[m].at < event[m - 1u].at; m--) { uint32_t at = event[m].at; event[m].at = event[m - 1u].at; event[m - 1u].at = at; }
        memcpy(&instrument, &begins, sizeof begins);
        memcpy(&rig, &begins_rig, sizeof rig);
        memcpy(tape, begins_tape, sizeof tape);
        memcpy(room, begins_room, sizeof room);
        frames = begins_frames;
        if (try) for (uint32_t n = 0; n < EVENTS; n++) happens(event[n].kind, event[n].with);
        memcpy(&twin, &instrument, sizeof twin);
        memcpy(&instrument, &begins, sizeof begins);
        memcpy(&rig, &begins_rig, sizeof rig);
        memcpy(tape, begins_tape, sizeof tape);
        memcpy(room, begins_room, sizeof room);
        frames = begins_frames;
        next_event = try ? 0 : EVENTS;
        endless = 0;
        kept.before = kept.after = 0x5A5A1234u;
        uint32_t acts = chip.acts;
        walks(&kept.w, fine);
        if (endless) printf("  S31 events %u %u %u %u %u %u\n", event[0].kind, event[1].kind, event[2].kind, event[3].kind, event[4].kind, event[5].kind);
        expect(!endless, "S31", "the walk does not end");
        expect(steps > (fine ? 2000u : 300u), "S31", "the steps were not seen");
        expect(kept.before == 0x5A5A1234u && kept.after == 0x5A5A1234u && chip.acts == acts, "S31", "weighing writes outside");
        fired += try ? next_event : 0u;
        all_steps += steps;
        if (!try) { right = instrument.store.wants; longest = steps; }
        else torn += instrument.store.wants != right;
        while (next_event < EVENTS) { uint32_t n = next_event++; happens(event[n].kind, event[n].with); }
        instrument.store = twin.store;
        memcpy(&instrument.coming, &twin.coming, sizeof twin.coming);
        expect(!memcmp(&instrument, &twin, sizeof twin), "S31", "weighing changes what plays");
        in_range();
        speed_all(&instrument, 0);
        if (plays(&instrument)) presses(PLAY);
        runs(700);
        if (something_sounds(&instrument)) { for (uint32_t k = 0; k < KEY_COUNT; k++) instrument_key(&instrument, k, 0); for (uint32_t p = 0; p < PAD_COUNT; p++) instrument_pad(&instrument, p, 0); runs(3500); }
        instrument.store = (store_t){.state = STORE_OPEN, .what = 0, .place = 1, .weighed = instrument.revision - 1u};
        if (something_sounds(&instrument)) continue;
        store_weighs(&instrument, &kept.w);
        uint32_t shown = instrument.store.wants;
        stores(HOLDS_SET, 1);
        expect(instrument.store.state == STORE_DONE && instrument.places.place[1].parts == shown, "S31", "after the changes STORE weighs otherwise than it writes");
    }
    printf("  S31 between %s: %u walks, %u steps in the quiet one, %u in all, %u events during the walk, another size in %u\n", fine ? "machine steps" : "branches", tries, longest, all_steps, fired, torn);
    expect(fired > (fine ? 4u : 500u), "S31", "too few events came during the walk");
    }
    sigaction(SIGTRAP, &old, 0);
    result("S31", "loops and moves change between any two machine steps of the weighing: it ends, writes nothing else, and is right afterwards", wrong);
}

static void cut_set(void) { cuts("S1", "a full set over an older one", 1, new_set); }
static void cut_pairing(void) { cuts("S2", "a pairing over an older one", PLACE_PAIRING, new_pairing); }
static void cut_start(void) { cuts("S9", "our base state taken away", PLACE_START, ours_again); }

int main(int count, char **given)
{
    int whole = count < 2 || strcmp(given[1], "short");
    setvbuf(stdout, 0, _IOLBF, 0);
    store_may_at_power_on = store_may;
    for (uint32_t n = 0; n < sizeof first_chip; n++) first_chip[n] = (uint8_t)(n * 37u >> 3 ^ n >> 12);
    memset(first_chip + PLACES_FROM, 0xFF, PLACE_SECTORS * SECTOR_BYTES);
    static const struct { const char *name; void (*does)(void); } ALONE[] = {{"S1", cut_set}, {"S2", cut_pairing}, {"S9", cut_start}, {"S37", written_out}, {"S35", largest}, {"S30", emptying}, {"S31", weighing}, {"S33", every_fill}, {"S34", bad_emptying}, {"S28", kinds}, {"S36", early_hits}, {"S24", what_plays}};
    int alone = 0;
    for (int n = 1; n < count; n++) for (uint32_t k = 0; k < sizeof ALONE / sizeof *ALONE; k++) if (!strcmp(given[n], ALONE[k].name)) { ALONE[k].does(); alone = 1; }
    if (alone) { printf("STORE on the chip model: %u checks, %u wrong\n", checks, bad); return bad != 0; }
    wild();
    if (whole) {
        wear();
        cut_set();
        cut_pairing();
        cut_start();
        bad_acts("S14", "a bad page or erase under a full set", 1, new_set);
        bad_acts("S15", "a bad page or erase under a pairing", PLACE_PAIRING, new_pairing);
        to_the_brim();
    }
    silent();
    hands_off();
    sizes();
    largest();
    written_out();
    speeds();
    way_out();
    half_loops();
    over_itself();
    if (whole) emptying();
    every_fill();
    bad_emptying();
    held_button();
    weighing();
    kinds();
    old_layouts();
    unknown_numbers();
    early_hits();
    what_plays();
    out_of_range();
    printf("STORE on the chip model: %u checks, %u wrong\n", checks, bad);
    return bad != 0;
}

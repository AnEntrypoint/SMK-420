#include "instrument.h"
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

static void set_of(uint32_t notes, uint32_t moments, uint32_t salt)
{
    instrument_t *i = &instrument;
    for (uint32_t m = 0; m < moments; m++) i->moment[m].used = 1;
    for (uint32_t m = 0; m < moments; m++) for (uint32_t d = 0; d < SET_WORDS; d += 2u) *set_word(&i->moment[m], d) = (int16_t)((d * 7u + salt * 13u + m) % 16000u);
    for (uint32_t pad = 0; pad < LOOP_COUNT && notes; pad++) {
        loop_t p = {.speed = (int8_t)(pad % 5u - 2u), .content = LONGEST, .copied = LONGEST, .state = LOOP_PLAYING, .quantise = NATURAL, .note_length = LENGTH_ONE, .chain = (uint8_t)chain_new(&i->loops)};
        for (uint32_t n = 0; n < notes; n++) (void)chain_add(&i->loops, p.chain, (note_t){(uint16_t)(n * 470u + salt), 200, NO_NOTE, (uint8_t)((n + salt) % 60u + 30u), 100, (uint8_t)(n % 5u)});
        i->loops.loop[pad] = p;
    }
    for (uint32_t m = 0; m < moments; m++) { i->moment[m].sung[m] = (uint8_t)(1u + m % SOUND_DRUMS); i->moment[m].sung_note[m] = (uint8_t)(40u + salt); }
    memset(&i->phrase, 0, sizeof i->phrase);
    for (uint32_t n = 0; moments && n < 8u + salt; n++) (void)phrase_add(&i->phrase, n * 480u, 200u, 48u + n, 90u + salt);
    i->loops.stopped = 1;
    i->now.level[0] = (uint8_t)(salt % 128u);
}
typedef struct { uint32_t loops, notes, sum, lines, moments; } brought_t;
static brought_t what_stands(void)
{
    const instrument_t *i = &instrument;
    brought_t b = {0};
    for (uint32_t pad = 0; pad < LOOP_COUNT; pad++) {
        const loop_t p = loop_unheld(i->loops.loop[pad]);
        if (!loop_full(&p) || p.chain == NO_CHAIN) continue;
        const uint32_t about[] = {pad, p.content, p.copied, p.room, p.note_length, p.state, p.quantise, p.swing, (uint8_t)p.speed, (uint8_t)p.transpose};
        b.loops++;
        b.sum = check_of(b.sum, about, sizeof about);
        for (uint32_t n = i->loops.chain[p.chain].head; n != NO_NOTE; n = i->loops.note[n].next) {
            const note_t *e = &i->loops.note[n];
            const uint32_t one[] = {e->at, e->length, e->note, e->velocity, e->part};
            b.notes++;
            b.sum = check_of(b.sum, one, sizeof one);
        }
    }
    for (uint32_t n = 0; n < LINE_COUNT; n++) if (line_on(&i->lines.line[n])) b.lines++;
    for (uint32_t m = 0; m < MOMENTS; m++) if (i->moment[m].used) b.moments = check_of(b.moments, &i->moment[m], sizeof i->moment[m]);
    return b;
}
static uint32_t loads(uint32_t holds, uint32_t place)
{
    static instrument_t aside;
    memcpy(&aside, &instrument, sizeof aside);
    brought_t was = what_stands(), is;
    instrument.store.state = STORE_CLOSED;
    instrument.notice = SAYS_NOTHING;
    bring_asks(&instrument, place);
    bring_reads(&instrument, &STORE_FLASH);
    for (uint32_t n = 0; n < 4000u && instrument.bring.state != BRING_NONE; n++) bring_run(&instrument);
    is = what_stands();
    uint32_t comes = instrument.bring.state == BRING_NONE && instrument.notice == SAYS_LOADED && (holds != HOLDS_SET || !memcmp(&was, &is, sizeof was));
    if (!comes && told < 12u) printf("  not loaded: notice %u, state %u; loops %u %u, notes %u %u, lines %u %u, contents %s, moments %s\n", instrument.notice, instrument.bring.state, was.loops, is.loops, was.notes, is.notes, was.lines, is.lines, was.sum == is.sum ? "same" : "differ", was.moments == is.moments ? "same" : "differ");
    memcpy(&instrument, &aside, sizeof aside);
    return comes;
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
    if (whole && holds != HOLDS_START && instrument.store.state == STORE_DONE && !loads(holds, place)) { not_loaded++; expect(0, load_check, "told as stored, and the firmware's own loader refuses it or brings something else"); }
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

static void cuts(const char *check, const char *what, uint32_t place, void (*does)(void))
{
    static seen_t old, fresh;
    static volatile uint32_t at, way, again;
    static uint32_t olds, news, tries, acts, most, wrong;
    wrong = bad;
    olds = news = tries = 0;
    furnished();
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
            power_on();
            uint32_t was_old = 0, is_new = 0;
            judged(check, place, &old, &fresh, &was_old, &is_new);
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

static void large(uint32_t loops, uint32_t notes, uint32_t moments, uint32_t words, uint32_t lines, uint32_t bars)
{
    instrument_t *i = &instrument;
    set_of(0, 0, 1);
    for (uint32_t pad = 0; pad < loops; pad++) {
        loop_t p = {.content = 4u * 4u * TICKS_A_BEAT, .copied = 4u * 4u * TICKS_A_BEAT, .state = LOOP_PLAYING, .quantise = NATURAL, .note_length = LENGTH_ONE, .chain = (uint8_t)chain_new(&i->loops)};
        for (uint32_t n = 0; n < notes; n++) (void)chain_add(&i->loops, p.chain, (note_t){(uint16_t)(n * p.content / notes), 200, NO_NOTE, (uint8_t)(n % 60u + 30u), 100, (uint8_t)(n % 5u)});
        i->loops.loop[pad] = p;
    }
    for (uint32_t m = 0; m < moments; m++) { i->moment[m] = i->now; for (uint32_t d = 0; d < words; d++) *set_word(&i->moment[m], d * SET_WORDS / words) = (int16_t)(5000u + d + m); i->moment[m].used = 1; }
    for (uint32_t n = 0, c = 0; n < lines; n++) {
        line_t *e = &i->lines.line[n];
        *e = (line_t){.key = (uint8_t)n, .bars = (uint8_t)bars, .age = LINE_KEPT};
        memset(e->chunk, NO_CHUNK, sizeof e->chunk);
        for (uint32_t b = 0; b < bars; b++, c++) { e->chunk[b] = (uint8_t)c; i->lines.taken[c] = 1; i->lines.used++; i->lines.chunk[c].recorded = ~0ull; memset(i->lines.chunk[c].value, (int)(n + b), POINTS_A_BAR); }
    }
}

static void sizes(void)
{
    static const struct { const char *name; uint32_t loops, notes, moments, words, lines, bars; } SETS[] = {
        {"four loops of 4 bars, 16 notes each", 4, 16, 0, 0, 0, 0},
        {"eight loops of 4 bars, 32 notes each, 4 moments of 40 values, 8 moves of 4 bars", 8, 32, 4, 40, 8, 4},
        {"sixteen loops of 4 bars, 32 notes each, 10 moments of 40 values, 16 moves of 4 bars", 16, 32, 10, 40, 16, 4},
        {"sixteen loops of 4 bars, 64 notes each, 10 moments of 100 values, 28 moves of 4 bars", 16, 64, 10, 100, 28, 4},
        {"everything there is: 2,048 notes, 10 moments with all values, 28 moves of 4 bars", 16, 128, 10, SET_WORDS, 28, 4},
    };
    uint32_t wrong = bad;
    for (uint32_t s = 0; s < sizeof SETS / sizeof *SETS; s++) {
        empty_keyboard();
        large(SETS[s].loops, SETS[s].notes, SETS[s].moments, SETS[s].words, SETS[s].lines, SETS[s].bars);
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
    static const struct { uint32_t loops, notes, moments, words, lines, sectors; } SETS[] = {{16, 32, 10, 40, 16, 3}, {16, 48, 10, 80, 24, 4}, {16, 64, 10, 100, 28, 5}};
    uint32_t wrong = bad;
    for (uint32_t s = 0; s < sizeof SETS / sizeof *SETS; s++) {
        empty_keyboard();
        large(SETS[s].loops, SETS[s].notes, SETS[s].moments, SETS[s].words, SETS[s].lines, 4);
        stores(HOLDS_SET, 1);
        uint32_t parts = instrument.places.place[1].parts, before = free_now();
        expect(instrument.store.state == STORE_DONE && parts == SETS[s].sectors, "S22", "the set has not the size meant");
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
        expect(again, "S22", "the set does not fit into the room that became free");
        printf("  S22 a set of %u sectors, %u free: replacing it %s; a sound over it %s, %u free before and %u after; the set then goes into place 2: %s\n", parts, before, replaced ? "goes" : "is refused", sound ? "goes" : "is refused", with_set, with_sound, again ? "yes" : "no");
    }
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
        large(3, 8, 1, 10, 2, 1);
        loop_t *p = &instrument.loops.loop[1];
        chain_drop(&instrument.loops, p->chain);
        p->chain = (uint8_t)chain_new(&instrument.loops);
        for (uint32_t n = 0; n < 4u; n++) (void)chain_add(&instrument.loops, p->chain, (note_t){(uint16_t)(n * CONTENT[c] / 4u), 60, NO_NOTE, (uint8_t)(50u + n), 100, 1});
        p->content = (uint16_t)CONTENT[c];
        p->copied = (uint16_t)CONTENT[d];
        p->room = (uint16_t)CONTENT[d];
        p->swing = (uint8_t)swing;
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
    for (int32_t speed = -3; speed <= 3; speed++) for (int32_t higher = -24; higher <= 24; higher += 24) {
        uint32_t before = not_loaded;
        empty_keyboard();
        set_of(0, 0, 1);
        large(3, 8, 1, 10, 2, 1);
        instrument.loops.loop[1].speed = (int8_t)speed;
        instrument.loops.loop[1].transpose = (int8_t)higher;
        stores(HOLDS_SET, 1);
        if (not_loaded != before) printf("  S21 a loop at speed %d, %d half tones: stored without a word, not loaded\n", speed, higher);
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

int main(void)
{
    setvbuf(stdout, 0, _IOLBF, 0);
    store_may_at_power_on = store_may;
    for (uint32_t n = 0; n < sizeof first_chip; n++) first_chip[n] = (uint8_t)(n * 37u >> 3 ^ n >> 12);
    memset(first_chip + PLACES_FROM, 0xFF, PLACE_SECTORS * SECTOR_BYTES);
    wild();
    wear();
    cuts("S1", "a full set over an older one", 1, new_set);
    cuts("S2", "a pairing over an older one", PLACE_PAIRING, new_pairing);
    cuts("S9", "our base state taken away", PLACE_START, ours_again);
    bad_acts("S14", "a bad page or erase under a full set", 1, new_set);
    bad_acts("S15", "a bad page or erase under a pairing", PLACE_PAIRING, new_pairing);
    to_the_brim();
    silent();
    hands_off();
    sizes();
    speeds();
    way_out();
    half_loops();
    printf("STORE on the chip model: %u checks, %u wrong\n", checks, bad);
    return bad != 0;
}

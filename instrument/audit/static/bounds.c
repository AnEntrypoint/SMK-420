enum { EVENTS = 9 };
static const char *const EVENT[EVENTS] = {"nothing", "another knob turns", "the same knob turns", "BACK and the same knob", "another sound picked", "BACK with SEQ", "a moment called", "undo", "the same knob, 40 turns after"};
static uint32_t knob, other, inside_job;
static line_t *made(uint32_t key, uint32_t bars)
{
    line_t *e = lines_slot(&in.lines);
    *e = (line_t){.key = (uint8_t)key, .bars = (uint8_t)bars, .moved = 64, .last = 5000, .live = 5000, .first = 5000};
    memset(e->chunk, NO_CHUNK, sizeof e->chunk);
    for (uint32_t b = 0; b < bars; b++) { uint32_t c = lines_chunk(&in.lines); e->chunk[b] = (uint8_t)c; in.lines.chunk[c].recorded = ~0ull; memset(in.lines.chunk[c].value, 40, 64); }
    return e;
}
static uint32_t key_of(uint32_t k) { what_t w = what_at(&in, NO_HOLD, k); return line_key(&in, w.sound, w.job); }
static void happens(uint32_t what)
{
    switch (what) {
    case 1: instrument_turn(&in, other, 700); break;
    case 2: case 8: instrument_turn(&in, knob, 700); break;
    case 3: instrument_button(&in, BACK, 1); instrument_turn(&in, knob, 700); instrument_button(&in, BACK, 0); break;
    case 4: value_put(&in, 0, J_SOUND, in.now.value[0][J_SOUND] > 8000 ? 1000 : 15000); break;
    case 5: instrument_button(&in, BACK, 1); instrument_button(&in, SEQ, 1); instrument_button(&in, SEQ, 0); instrument_button(&in, BACK, 0); break;
    case 6: moment_call(&in, &in.moment[3]); break;
    case 7: instrument_button(&in, BACK, 1); instrument_button(&in, BACK, 0); break;
    default: break;
    }
}
static uint32_t wrong_table(void)
{
    uint32_t wrong = 0, owner[LINE_CHUNKS] = {0};
    for (uint32_t n = 0; n < LINE_COUNT; n++) {
        const line_t *e = &in.lines.line[n];
        if (!e->bars) continue;
        wrong += e->bars > LINE_BARS || (e->bars & (e->bars - 1u)) != 0;
        for (uint32_t b = 0; b < LINE_BARS; b++) if (e->chunk[b] != NO_CHUNK) { if (e->chunk[b] >= LINE_CHUNKS) wrong++; else { wrong += owner[e->chunk[b]]++ != 0; wrong += b >= e->bars; } }
    }
    return wrong;
}
static uint32_t wrote_outside;
static void loads(uint32_t what, uint32_t block, uint32_t runs, uint32_t bars)
{
    memset(chip, 0xFF, sizeof chip);
    power_on();
    uint32_t job = inside_job;
    made(key_of(knob), bars);
    made(line_key(&in, 0, job), bars);
    made(key_of(K6), 4);
    stored_what = 0; stored_place = 1;
    if (!stores_set()) { printf("not stored\n"); exit(2); }
    power_on();
    if (runs) { two_loops(); wait(300); }
    bring_asks(&in, 1);
    for (uint32_t n = 0; n < 4000 && in.bring.state != BRING_LINES; n++) turn();
    if (in.bring.state != BRING_LINES) { printf("no lines state\n"); exit(2); }
    outside = 0; elsewhere = 0;
    for (uint32_t n = 0; n < 60 && (in.bring.state == BRING_LINES || n <= block); n++) {
        if (n == block || (what == 8 && n > block)) happens(what);
        turn();
    }
}
static void indexes(void)
{
    knob = K2;
    power_on();
    for (uint32_t k = K1; k <= K8; k++) printf("K%u is job %u%s\n", k - K1 + 1u, what_at(&in, NO_HOLD, k).job, in.caught_at[what_at(&in, NO_HOLD, k).job] ? ", caught" : "");
    other = K5;
    for (uint32_t n = 0; n < sizeof INSIDE; n++) if (in.caught_at[INSIDE[n]] && line_key(&in, 0, INSIDE[n]) != key_of(knob)) { inside_job = INSIDE[n]; break; }
    for (uint32_t what = 0; what < EVENTS; what++) for (uint32_t runs = 0; runs < 2; runs++) {
        uint32_t cases = 0, hits = 0, first = 99, tables = 0, worst = 0, stale = 0;
        for (uint32_t bars = 4; bars <= 16; bars *= 2u) for (uint32_t block = 0; block < 14; block++) {
            loads(what, block, runs, bars);
            cases++;
            hits += outside != 0; wrote_outside += outside != 0; stale += elsewhere != 0;
            if (outside && block < first) first = block;
            if (outside > worst) worst = outside;
            tables += wrong_table() != 0;
        }
        printf("%-30s %s: %u of %u loads write outside the movement's 16 places (first in block %d, up to %u writes; first index of the last %d), %u write into a movement of another knob or a dropped one, %u leave a wrong table\n", EVENT[what], runs ? "playing" : "stopped", hits, cases, first == 99 ? -1 : (int)first, worst, (int)last_bar, stale, tables);
        last_bar = 0;
    }
}
static uint32_t heard(uint32_t at)
{
    memset(chip, 0xFF, sizeof chip);
    power_on();
    in.agains = (uint16_t)at;
    instrument_button(&in, FX, 1); wait(20);
    if (at) { again_keep(&in, instrument_tick(&in), 0, 50, 100); in.agains = (uint16_t)at; }
    for (uint32_t n = 0; n < 4; n++) { played(&in, instrument_tick(&in), 0, 40 + n, 100); wait(40); played(&in, instrument_tick(&in), 0, 40 + n, 0); wait(60); if (!n) { instrument_key(&in, LOW_CS, 100); wait(10); } }
    int on = in.again_on;
    struck = 0;
    wait(4000);
    uint32_t was = struck;
    instrument_key(&in, LOW_CS, 0);
    return on ? was : 9999;
}
static uint32_t kept_notes(uint32_t at)
{
    memset(chip, 0xFF, sizeof chip);
    power_on();
    in.recents = (uint16_t)at;
    for (uint32_t n = 0; n < 8; n++) { key(3 + n, 60); wait(60); }
    just_played(&in, 3);
    uint32_t c = in.loops.loop[3].chain;
    return c == NO_CHAIN ? 0 : in.loops.chain[c].count;
}
static uint32_t remembered(uint32_t from)
{
    power_on();
    in.recents = (uint16_t)from;
    uint32_t t = instrument_tick(&in);
    for (uint32_t n = 0; n < 6; n++) recent_keep(&in, t + n, 0, 40 + n, 100);
    for (uint32_t n = 0; n < 6; n++) recent_keep(&in, t + 50 + n, 0, 40 + n, 0);
    uint32_t closed = 0;
    for (uint32_t n = 0; n < RECENT_COUNT; n++) closed += in.recent[n].length != 0;
    return closed;
}
#ifdef HAS_PHRASE
static void phrase_over(uint32_t at)
{
    memset(chip, 0xFF, sizeof chip);
    power_on();
    in.recents = (uint16_t)at;
    phrase_opens(&in);
    uint32_t taken = in.takes_phrase, part = taken - 1u;
    for (uint32_t n = 0; n < 8; n++) { played(&in, instrument_tick(&in), part, 40 + n, 100); wait(60); played(&in, instrument_tick(&in), part, 40 + n, 0); wait(60); }
    in.takes_phrase = (uint8_t)taken;
    phrase_closes(&in);
    uint32_t longest = 0;
    for (uint32_t n = 0; n < in.phrase.count; n++) if (in.phrase.note[n].length > longest) longest = in.phrase.note[n].length;
    printf("a phrase of 8 notes of 60 ms, counter at %u: %u notes, the longest lasts %u ticks\n", at, in.phrase.count, longest);
}
#endif
int main(void)
{
    printf("pointer %u bytes, line_t %u bytes, places at %u\n", (unsigned)sizeof(void *), (unsigned)sizeof(line_t), (unsigned)offsetof(line_t, chunk));
    indexes();
    printf("releases that find their strike, counter at 100: %u of 6; at 65533: %u of 6\n", remembered(100), remembered(65533));
    static const uint32_t at[] = {100, 65500, 65532, 65533, 65534, 65535};
    for (uint32_t n = 0; n < 6; n++) printf("counter at %u: AGAIN held over 4 strikes repeats %u strikes in 4 s; keep-what-I-played of 8 notes takes %u\n", at[n], heard(at[n]), kept_notes(at[n]));
#ifdef HAS_PHRASE
    phrase_over(100); phrase_over(65528); phrase_over(65532); phrase_over(65535);
#endif
    return wrote_outside != 0;
}

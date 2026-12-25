#include <csetjmp>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#include <unordered_map>
#include <vector>
#include <algorithm>
using namespace std;
typedef struct { volatile uint32_t word, seal; } snd_mark_t;
typedef struct { snd_mark_t claimed, owned, done; uint32_t apart[2]; } snd_hand_t;
typedef struct { snd_hand_t hand[2]; snd_mark_t go; } snd_jobs_t;
struct snd_rig_t { int x; };
#define SND_JOB_SEAL 0x5A3C96E1u
#if SHAPE == 4
enum { SND_JOBS = 4, SND_JOB_EFFECTS = 3 };
static const uint32_t NEEDS[SND_JOBS] = {0, 1u << 0 | 1u << 2, 1u << 0, 0};
#elif SHAPE == 5
enum { SND_JOBS = 5, SND_JOB_EFFECTS = 4 };
static const uint32_t NEEDS[SND_JOBS] = {0, 1u << 2 | 1u << 3, 1u << 0, 1u << 0, 0};
#elif SHAPE == 55
enum { SND_JOBS = 5, SND_JOB_EFFECTS = 1 };
static const uint32_t NEEDS[SND_JOBS] = {0, 0, 1u << 3, 1u << 0, 1u << 1};
#else
enum { SND_JOBS = 6, SND_JOB_EFFECTS = 1 };
static const uint32_t NEEDS[SND_JOBS] = {0, 0, 1u << 3 | 1u << 4, 1u << 0, 1u << 0, 1u << 1};
#endif
#define SND_JOB_BIT(job) (1u << (job))
#define SND_JOB_ALL ((1u << SND_JOBS) - 1u)
static uint32_t snd_jobs_pick(uint32_t taken, uint32_t done, uint32_t core = 0)
{
    (void)core;
    for (uint32_t j = 0; j < SND_JOBS; j++) if (!(taken >> j & 1u) && !(NEEDS[j] & ~done)) return j;
    return SND_JOBS;
}
static uint32_t snd_job_tracks(uint32_t job) { return 1u << job; }
enum { GO_PLACE = 12, START = 14, DATA = 15, CONTROLS = SND_JOBS };
enum { OP_LOAD, OP_STORE, OP_FENCE, OP_RUN };
static snd_jobs_t MODEL;
static jmp_buf out;
static struct { const uint8_t *log; uint32_t logs, used, at, stop; int op; uint32_t place, value; } go;
static uint32_t wide(uint8_t v) { return v & 0x80u ? (v & 0x7Fu) ^ SND_JOB_SEAL : v; }
static uint8_t thin(uint32_t v) { if (v < 128u) return (uint8_t)v; if ((v ^ SND_JOB_SEAL) < 128u) return (uint8_t)((v ^ SND_JOB_SEAL) | 0x80u); printf("a value outside the model\n"); exit(3); }
static uint32_t place_of(const volatile uint32_t *p)
{
    uint32_t n = (uint32_t)(p - (volatile uint32_t *)&MODEL), size = (uint32_t)(sizeof(snd_hand_t) / 4), hand = n / size;
    return hand == 2 ? GO_PLACE + n - 2 * size : hand * 6 + n % size;
}
static void step(int op, uint32_t place, uint32_t value)
{
    if (go.at++ < go.stop) return;
    go.op = op; go.place = place; go.value = value;
    longjmp(out, 1);
}
static uint32_t load(const volatile uint32_t *p) { step(OP_LOAD, place_of(p), 0); return wide(go.log[go.used++]); }
static void store(volatile uint32_t *p, uint32_t v) { step(OP_STORE, place_of(p), thin(v)); }
#define SND_FENCE() step(OP_FENCE, 0, 0)
#define SND_LOAD(at) load(at)
#define SND_STORE(at, value) store(at, value)
#define SND_ARRIVE() SND_FENCE()
#define SND_JOB_RUN(rig, job, core) step(OP_RUN, job, core)
BODY
enum { TAKE, BEGIN, WRITE, DID, FIN, REST, OVER, DEAD, GAVE, EARLY, SUBMIT, HANDS, GO, ASLEEP };
static const char *const PHASE[] = {"take", "begin", "write", "did", "finished", "rest", "over", "stopped", "gave up", "early", "submits", "controls", "go", "asleep"};
struct Core { uint8_t phase, job, claimed, owned, done, at, logs, stores; uint8_t log[24]; uint8_t place[24], value[24]; };
struct State { uint8_t mem[DATA], data, ran, whole, misread; Core c[2]; };
static bool PSO = true, CRASH, GIVES;
static int MISREADS;
static uint32_t FINITE = 1;
static string pack(const State &s)
{
    string k((const char *)s.mem, DATA);
    k += (char)s.data; k += (char)s.ran; k += (char)s.whole; k += (char)s.misread;
    for (const Core &c : s.c) { k += (char)(c.phase | c.job << 4); k += (char)c.claimed; k += (char)c.owned; k += (char)c.done; k += (char)c.at; k += (char)c.logs; k += (char)c.stores; k.append((const char *)c.log, c.logs); for (int i = 0; i < c.stores; i++) k += (char)c.place[i], k += (char)c.value[i]; }
    return k;
}
static State unpack(const string &k)
{
    State s; memset((void *)&s, 0, sizeof s);
    size_t n = DATA; memcpy(s.mem, k.data(), DATA);
    auto b = [&] { return (uint8_t)k[n++]; };
    s.data = b(); s.ran = b(); s.whole = b(); s.misread = b();
    for (Core &c : s.c) { uint8_t x = b(); c.phase = x & 15; c.job = x >> 4; c.claimed = b(); c.owned = b(); c.done = b(); c.at = b(); c.logs = b(); c.stores = b(); for (int i = 0; i < c.logs; i++) c.log[i] = b(); for (int i = 0; i < c.stores; i++) c.place[i] = b(), c.value[i] = b(); }
    return s;
}
static void put(State &s, int who, uint32_t place, uint32_t value)
{
    Core &c = s.c[who];
    if (c.stores == 23) { printf("store buffer of the model too small\n"); exit(3); }
    int at = c.stores;
    if (PSO) while (at && c.place[at - 1] > place) { c.place[at] = c.place[at - 1]; c.value[at] = c.value[at - 1]; at--; }
    c.place[at] = (uint8_t)place; c.value[at] = (uint8_t)value; c.stores++;
}
static uint8_t get(const State &s, int who, uint32_t place)
{
    const Core &c = s.c[who];
    for (int i = c.stores; i--;) if (c.place[i] == place) return c.value[i];
    return s.mem[place];
}
static uint8_t data_seen(const State &s, int who) { uint8_t d = s.data; for (int i = 0; i < s.c[who].stores; i++) if (s.c[who].place[i] >= DATA) d |= (uint8_t)(1u << (s.c[who].place[i] - DATA)); return d; }
static bool runs(Core &c, int who, uint32_t &result, snd_own_t &own)
{
    own.claimed = c.claimed; own.owned = c.owned; own.done = c.done;
    go.log = c.log; go.logs = c.logs; go.used = go.at = 0; go.stop = c.at; go.op = -1;
    if (setjmp(out)) return true;
    if (c.phase == TAKE) result = snd_jobs_take(&MODEL, &own, (uint32_t)who);
    else if (c.phase == DID) snd_jobs_did(&MODEL, &own, (uint32_t)who, c.job);
#if STARTS
    else if (c.phase == EARLY) snd_jobs_early(&MODEL);
    else if (c.phase == GO) snd_jobs_go(&MODEL);
#endif
    else snd_jobs_rest(0, &MODEL);
    return false;
}
static map<uint32_t, vector<uint8_t>> CHOSEN;
static bool runs_code(int phase) { return phase == TAKE || phase == DID || phase == REST || phase == EARLY || phase == GO; }
static void settle(State &s, int who)
{
    Core &c = s.c[who];
    const int more = STARTS && who ? 2 : 0;
    for (;;) {
        if (!runs_code(c.phase)) return;
        uint32_t result = 0; snd_own_t own;
        if (runs(c, who, result, own)) {
            if (c.phase == TAKE && go.op == OP_STORE && c.logs == 4 + more && c.at == 5 + more) {
                uint32_t key = (uint32_t)c.claimed | (uint32_t)c.done << 7 | go.value << 14 | (uint32_t)who << 22;
                auto it = CHOSEN.find(key);
                if (it == CHOSEN.end()) CHOSEN[key] = vector<uint8_t>(c.log, c.log + 4 + more);
                else memcpy(c.log, it->second.data(), 4 + more);
            }
            if (c.phase == TAKE && !who && go.op == OP_FENCE && c.logs == 6) { c.log[4] = c.log[5] = 0x7F; }
            if (c.phase == TAKE && !who && go.op == OP_FENCE && c.logs >= 6 + LOOKS && (c.logs - 6) % LOOKS == 0 && c.at == 10 + (c.logs - 6) / LOOKS * (LOOKS + 1)) {
                if (FINITE) memset(c.log + 4, 0x7F, (size_t)(c.logs - 4));
                else { c.logs = 6; c.log[4] = c.log[5] = 0x7F; memset(c.log + 6, 0, sizeof c.log - 6); c.at = (uint8_t)(c.at - LOOKS - 1); }
            }
            return;
        }
        uint8_t was = c.phase;
        c.at = c.logs = 0; memset(c.log, 0, sizeof c.log);
        if (was == REST) { c.phase = OVER; return; }
        if (was == EARLY) { c.phase = SUBMIT; return; }
        if (was == GO) { c.phase = TAKE; continue; }
        c.claimed = (uint8_t)own.claimed; c.owned = (uint8_t)own.owned; c.done = (uint8_t)own.done;
        if (was == DID) { c.phase = TAKE; c.job = 0; continue; }
        if (result == SND_TAKE_NONE) { c.phase = FIN; return; }
        if (result < SND_JOBS) { c.phase = BEGIN; c.job = (uint8_t)result; }
        else return;
    }
}
static const char *fault;
static void begins(State &s, int who, uint32_t job)
{
    if (s.ran >> job & 1) fault = "a piece is begun twice";
    if (NEEDS[job] & ~data_seen(s, who)) fault = "a piece is begun before what it needs is visible";
    if (STARTS && job != SND_JOB_EFFECTS) {
        if (!(data_seen(s, who) >> CONTROLS & 1)) fault = "a piece is begun before the controls are visible";
        if (s.c[0].phase == EARLY || s.c[0].phase == SUBMIT || s.c[0].phase == HANDS) fault = "a piece other than the effects is begun before go";
    }
    s.ran |= (uint8_t)(1u << job);
}
struct Next { State s; int who; char what[40]; };
static void follow(const State &from, vector<Next> &all)
{
    all.clear(); fault = 0;
    auto add = [&](State &s, int who, const char *what, uint32_t a, uint32_t b) { Next n; n.s = s; n.who = who; snprintf(n.what, sizeof n.what, "%d %s %u %x", who, what, a, b); all.push_back(n); };
    for (int who = 0; who < 2; who++) {
        const Core &c = from.c[who];
        for (int i = 0; i < c.stores; i++) {
            if (PSO ? i && c.place[i - 1] == c.place[i] : i) continue;
            State s = from; Core &d = s.c[who];
            if (d.place[i] >= DATA) s.data |= (uint8_t)(1u << (d.place[i] - DATA)); else s.mem[d.place[i]] = d.value[i];
            for (int k = i; k + 1 < d.stores; k++) d.place[k] = d.place[k + 1], d.value[k] = d.value[k + 1];
            d.stores--; d.place[d.stores] = d.value[d.stores] = 0;
            add(s, who + 2, "leaves the buffer", c.place[i], c.value[i]);
        }
        if (CRASH && who && c.phase != FIN && c.phase != DEAD) { State s = from; Core &d = s.c[1]; d.phase = DEAD; d.at = d.logs = d.job = 0; d.claimed = d.owned = d.done = 0; memset(d.log, 0, sizeof d.log); add(s, 1, "stops", 0, 0); }
        if (!who && ((from.c[1].phase == DEAD && ((c.phase == TAKE && !c.at) || c.phase == FIN)) || (c.phase == GAVE && (from.c[1].phase == DEAD || (from.c[1].phase == FIN && !from.c[1].stores))))) { State s = from; s.c[0].phase = REST; s.c[0].at = s.c[0].logs = 0; s.c[0].claimed = s.c[0].owned = s.c[0].done = 0; settle(s, 0); add(s, 0, "rest begins", 0, 0); }
        if (GIVES && !who && c.phase == TAKE && !c.at) { State s = from; s.c[0].phase = GAVE; add(s, 0, "gives up", 0, 0); }
        if (c.phase == BEGIN) { State s = from; begins(s, who, c.job); s.c[who].phase = WRITE; add(s, who, "begins", c.job, 0); if (fault) return; continue; }
        if (c.phase == WRITE) { State s = from; put(s, who, DATA + c.job, 1); s.c[who].phase = DID; settle(s, who); add(s, who, "writes the sound of", c.job, 0); continue; }
        if (c.phase == SUBMIT) { State s = from; put(s, 0, START, 1); s.c[0].phase = HANDS; add(s, 0, "starts core 1", 0, 0); continue; }
        if (c.phase == HANDS) { State s = from; put(s, 0, DATA + CONTROLS, 1); s.c[0].phase = GO; settle(s, 0); add(s, 0, "writes the controls", 0, 0); continue; }
        if (c.phase == ASLEEP && from.mem[START]) { State s = from; s.c[1].phase = TAKE; settle(s, 1); add(s, 1, "wakes", 0, 0); continue; }
        if (!runs_code(c.phase)) continue;
        uint32_t result; snd_own_t own; Core copy = c;
        if (!runs(copy, who, result, own)) { printf("a step without an operation\n"); exit(3); }
        int op = go.op; uint32_t place = go.place, value = go.value;
        if (op == OP_FENCE && c.stores) continue;
        State s = from; Core &d = s.c[who];
        d.at++;
        if (op == OP_STORE) put(s, who, place, value);
        if (op == OP_RUN) { begins(s, 0, place); put(s, 0, DATA + place, 1); if (fault) { add(s, who, "rest runs", place, 0); return; } }
        if (op == OP_LOAD) {
            if (d.logs >= 23) { printf("log too small\n"); exit(3); }
            uint8_t seen = get(from, who, place);
            d.log[d.logs++] = seen;
            if (MISREADS && !from.misread && (who == 1 || MISREADS == 2)) for (uint32_t bit = 0; bit <= SND_JOBS; bit++) {
                State t = from; Core &e = t.c[who]; e.at++; e.log[e.logs++] = (uint8_t)(seen ^ (1u << bit)); t.misread = 1; settle(t, who); add(t, who, "misreads", place, seen ^ (1u << bit));
            }
        }
        settle(s, who);
        static const char *const NAME[] = {"loads", "stores", "fence", "rest runs"};
        add(s, who, NAME[op], place, op == OP_LOAD ? s.c[who].logs ? get(from, who, place) : 0 : value);
    }
}
static uint32_t lost_now(const State &s)
{
    uint32_t done[2], lost = 0;
    for (int h = 0; h < 2; h++) { uint32_t w = wide(get(s, 0, (uint32_t)h * 6 + 4)), x = wide(get(s, 0, (uint32_t)h * 6 + 5)); done[h] = (w ^ x) == SND_JOB_SEAL && !(w & ~SND_JOB_ALL) ? w : 0; }
    for (uint32_t j = 0; j < SND_JOBS; j++) if (!((done[0] | done[1]) >> j & 1)) lost |= 1u << j;
    return lost;
}
int main(int argc, char **argv)
{
    const char *name = argv[1]; bool graph = strchr(argv[2], 'g');
    PSO = !strchr(argv[2], 't'); CRASH = strchr(argv[2], 'c'); GIVES = strchr(argv[2], 'u'); MISREADS = strchr(argv[2], 'M') ? 2 : strchr(argv[2], 'm') ? 1 : 0; FINITE = ENDS;
    size_t most = argc > 3 ? strtoull(argv[3], 0, 10) : 60000000;
    vector<string> states; vector<uint32_t> parent; vector<string> how; unordered_map<string, uint32_t> seen; vector<vector<pair<uint32_t, uint8_t>>> to;
    State s; memset(&s, 0, sizeof s);
    for (int h = 0; h < 12; h++) s.mem[h] = h & 1 ? 0x80 : 0;
    if (STARTS) {
        for (int h = 0; h < 12; h++) s.mem[h] = (uint8_t)(SND_JOB_ALL | (h & 1 ? 0x80 : 0));
        s.mem[GO_PLACE] = 1; s.mem[GO_PLACE + 1] = 0x81;
        s.c[0].phase = EARLY; s.c[1].phase = ASLEEP;
    }
    settle(s, 0); settle(s, 1);
    auto id = [&](const State &x, uint32_t from, const char *) { string k = pack(x); auto r = seen.emplace(k, (uint32_t)states.size()); if (r.second) { states.push_back(k); parent.push_back(from); } return r.first->second; };
    id(s, 0, "");
    vector<Next> next; const char *bad = 0; uint32_t bad_at = 0, ends = 0, lost_most = 0, handed = 0; string last;
    vector<uint8_t> final;
    for (uint32_t n = 0; n < states.size() && !bad; n++) {
        if (states.size() > most) { printf("%-46s gave up at %zu states\n", name, states.size()); return 4; }
        State x = unpack(states[n]);
        if (x.c[0].phase == FIN && x.c[1].phase == FIN) { ends++; handed |= (x.c[0].done ? 1u : 0u) | (x.c[1].done ? 2u : 0u) | (x.c[0].done && x.c[1].done ? 4u : 0u); final.push_back(1); if (x.ran != SND_JOB_ALL) { bad = "finished with a piece left out"; bad_at = n; break; } }
        else if (x.c[0].phase == OVER) { ends++; final.push_back(1); uint32_t lost = lost_now(x), seen_data = data_seen(x, 0); if (SND_JOB_ALL & ~seen_data & ~lost) { bad = "a lost piece is not named as lost"; bad_at = n; break; } if (GIVES && !CRASH && !MISREADS && lost) { bad = "a piece is lost although core 1 finished"; bad_at = n; break; } lost_most = max(lost_most, (uint32_t)__builtin_popcount(lost)); }
        else final.push_back(0);
        follow(x, next);
        if (fault) { bad = fault; bad_at = n; last = next.back().what; break; }
        if (next.empty() && !final[n]) { bad = "nothing can go on"; bad_at = n; break; }
        if (graph) to.emplace_back();
        for (auto &e : next) { uint32_t t = id(e.s, n, e.what); if (graph) to[n].push_back({t, (uint8_t)e.who}); }
    }
    if (bad) {
        vector<uint32_t> way; for (uint32_t n = bad_at; n; n = parent[n]) way.push_back(n); way.push_back(0); reverse(way.begin(), way.end());
        printf("%-46s RED: %s, %zu states, %zu steps:\n   ", name, bad, states.size(), way.size() - 1 + !last.empty());
        for (size_t i = 0; i + 1 < way.size(); i++) { follow(unpack(states[way[i]]), next); for (auto &e : next) if (pack(e.s) == states[way[i + 1]]) { printf(" %s;", e.what); break; } }
        printf(" %s\n", last.c_str()); return 1;
    }
    printf("%-46s ok: %zu states, %u ends", name, states.size(), ends);
    if (CRASH || GIVES) printf(", at most %u of %u pieces named lost", lost_most, SND_JOBS); else printf(", shares seen %x", handed);
    if (graph) {
        size_t N = states.size(); vector<vector<uint32_t>> back(N); for (uint32_t n = 0; n < N; n++) for (auto &e : to[n]) back[e.first].push_back(n);
        vector<uint8_t> can(N); vector<uint32_t> q; for (uint32_t n = 0; n < N; n++) if (final[n]) can[n] = 1, q.push_back(n);
        while (!q.empty()) { uint32_t n = q.back(); q.pop_back(); for (uint32_t b : back[n]) if (!can[b]) can[b] = 1, q.push_back(b); }
        uint32_t stuck = 0; for (uint32_t n = 0; n < N; n++) stuck += !can[n];
        vector<int> low(N, -1), num(N, -1), comp(N, -1); vector<uint32_t> st; int count = 0, comps = 0; vector<pair<uint32_t, size_t>> call;
        uint32_t livelocks = 0; string sample;
        call.push_back({0, 0});
        while (!call.empty()) {
            uint32_t n = call.back().first; size_t &i = call.back().second;
            if (!i) { num[n] = low[n] = count++; st.push_back(n); }
            bool deeper = false;
            while (i < to[n].size()) { uint32_t t = to[n][i++].first; if (num[t] < 0) { call.push_back({t, 0}); deeper = true; break; } if (comp[t] < 0) low[n] = min(low[n], num[t]); }
            if (deeper) continue;
            if (low[n] == num[n]) {
                vector<uint32_t> in; uint32_t t; do { t = st.back(); st.pop_back(); comp[t] = comps; in.push_back(t); } while (t != n);
                uint32_t acts = 0, idle[2] = {0, 0}, resting = 0;
                for (uint32_t m : in) { State x = unpack(states[m]); for (int w = 0; w < 2; w++) { idle[w] |= !x.c[w].stores; resting |= (x.c[w].phase >= FIN) ? 1u << w : 0u; } for (auto &e : to[m]) if (comp[e.first] == comps) { acts |= 1u << e.second; if (e.second >= 2) idle[e.second - 2] = 1; } }
                if ((acts & 3u) == 3u && idle[0] && idle[1]) {
                    livelocks++;
                    if (sample.empty()) { State x = unpack(states[in[0]]); char t2[160]; snprintf(t2, sizeof t2, "; one of %zu states: claimed in memory %x and %x, owned %x, done %x and %x, begun %x", in.size(), x.mem[0], x.mem[6], x.mem[8], x.mem[4], x.mem[10], x.ran); sample = t2; }
                }
                comps++;
            }
            uint32_t l = (uint32_t)low[n]; call.pop_back(); if (!call.empty()) low[call.back().first] = min(low[call.back().first], (int)l);
        }
        printf("; %u states from which no end can be reached, %u groups in which both cores keep stepping for ever%s", stuck, livelocks, sample.c_str());
        printf("\n");
        return stuck || (!FINITE && livelocks);
    }
    printf("\n");
    return 0;
}

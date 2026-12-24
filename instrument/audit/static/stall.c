#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ways.h"
#include "link.h"
enum { BLE_LINKS = 2, WAY_USB = 1, WAY_RADIO = 2, PORTS = 3, ROOM = 64 };
static struct { link_t link; } instrument;
typedef struct { uint32_t q[ROOM], w, r, frames, half, on, off, step, last, hellos, skipped; int stalled; uint8_t down[128]; } port_t;
static port_t ports[PORTS];
static uint32_t fm1_icfg(void) { return 0; }
static void fm1_irq_off(void) {}
static void fm1_icfg_set(uint32_t x) { (void)x; }
static int yes(void *s) { (void)s; return 1; }
static uint32_t p_room(void *s) { port_t *p = s; return ROOM - (p->w - p->r); }
static int p_put(void *s, uint32_t x) { port_t *p = s; if (!p_room(p)) { printf("OVERRUN\n"); exit(2); } p->q[p->w++ % ROOM] = x; return 1; }
static const way_out_t WAY_OUT[] = {{yes, p_room, p_put, &ports[0]}, {yes, p_room, p_put, &ports[0]}, {yes, p_room, p_put, &ports[1]}, {yes, p_room, p_put, &ports[2]}};
PAYS
static uint32_t turns;
static void one_turn(void) { link_flush(&instrument.link, turns++); link_pays(); }
static void (*pays)(void);
static uint32_t hung, number, sent_hello[PORTS], sent_on, sent_off, lost_off, lost_hello[PORTS];
static void hears(port_t *p, uint32_t x)
{
    uint32_t kind = x & 15u, first = x >> 8 & 255u;
    if (kind == 4u || kind == 6u) {
        static const uint32_t want[4] = {4, 4, 4, 6};
        if (first == 0xF0u) { if (p->step) p->half++; p->step = 0; }
        else if (!p->step) { p->half++; return; }
        if (kind != want[p->step]) { p->half++; p->step = 0; return; }
        if (p->step == 2) p->last = first | (x >> 16 & 127u) << 7 | (x >> 24 & 127u) << 14;
        if (++p->step == 4) { p->step = 0; p->frames++; }
        return;
    }
    if (p->step) { p->half++; p->step = 0; }
    uint32_t note = x >> 16 & 127u;
    if (kind == 9u) { p->on++; p->down[note]++; }
    if (kind == 8u) { p->off++; p->down[note] = 0; }
}
static void reads(port_t *p, uint32_t most) { while (!p->stalled && most-- && p->r != p->w) hears(p, p->q[p->r++ % ROOM]); }
static void begins(uint32_t own)
{
    memset(ports, 0, sizeof ports);
    memset(sent_hello, 0, sizeof sent_hello);
    memset(lost_hello, 0, sizeof lost_hello);
    number = sent_on = sent_off = lost_off = 0;
    link_start(&instrument.link);
    instrument.link.port = (uint8_t)own;
}
static void hello(uint32_t port)
{
    uint8_t p[4] = {number & 127u, number >> 7 & 127u, number >> 14 & 127u, 0};
    uint32_t was = instrument.link.lost;
    number++;
    link_frame(&instrument.link, port, LINK_HELLO, p);
    sent_hello[port]++;
    lost_hello[port] += instrument.link.lost - was;
}
static uint32_t hanging(const port_t *p) { uint32_t n = 0; for (uint32_t i = 0; i < 128; i++) n += p->down[i] != 0; return n; }
static void strike_or_release(uint32_t note, uint32_t velocity)
{
    uint32_t was = instrument.link.lost;
    link_note(&instrument.link, 1, note, velocity);
    if (velocity) sent_on += instrument.link.lost == was;
    else { sent_off++; lost_off += instrument.link.lost - was; }
}
static void plays_for(uint32_t ms, uint32_t every, uint32_t held, uint32_t up, uint32_t from, uint32_t to, uint32_t stalls)
{
    for (uint32_t now = 0; now < ms + 2000u; now++) {
        for (uint32_t n = 0; n < PORTS; n++) if (stalls >> n & 1u) ports[n].stalled = now >= from && now < to;
        if (now < ms && now % 1000u == 0) for (uint32_t n = 0; n < PORTS; n++) if (up >> n & 1u) hello(n);
        if (every && now < ms && now % every == 0) strike_or_release(now / every % 100u, 100);
        if (every && now >= held && (now - held) % every == 0 && now - held < ms) strike_or_release((now - held) / every % 100u, 0);
        pays();
        reads(&ports[0], 16);
        if (now % 15u == 0) { reads(&ports[1], 8); reads(&ports[2], 8); }
    }
}
static int tells(const char *what, uint32_t own)
{
    const port_t *p = &ports[own];
    uint32_t half = 0;
    for (uint32_t n = 0; n < PORTS; n++) half += ports[n].half;
    int good = p->frames + lost_hello[own] == sent_hello[own] && p->off == sent_off && !hanging(p) && !half;
    printf("%-4s %s: hello %u of %u, strikes %u of %u taken, releases %u of %u, still sounding %u, half messages %u, refused by the queue: hello %u, releases %u, waiting %u\n", good ? "ok" : "RED", what, p->frames, sent_hello[own], p->on, sent_on, p->off, sent_off, hanging(p), half, lost_hello[own], lost_off, instrument.link.w - instrument.link.r);
    return good;
}
static uint32_t fuzz(void)
{
    uint32_t bad = 0;
    for (uint32_t seed = 1; seed <= 2000; seed++) {
        srand(seed);
        begins(rand() % 3);
        for (uint32_t now = 0; now < 3000; now++) {
            for (uint32_t n = 0; n < PORTS; n++) if (rand() % 200 == 0) ports[n].stalled ^= 1;
            if (rand() % 20 == 0) hello(rand() % 3);
            if (rand() % 10 == 0) link_note(&instrument.link, 1, rand() % 100, rand() % 2 ? 100 : 0);
            if (rand() % 700 == 0) instrument.link.port = (uint8_t)(rand() % 4 == 3 ? LINK_NOWHERE : rand() % 3);
            pays();
            for (uint32_t n = 0; n < PORTS; n++) reads(&ports[n], rand() % 4);
        }
        for (uint32_t n = 0; n < PORTS; n++) ports[n].stalled = 0;
        for (uint32_t k = 0; k < 100; k++) { pays(); for (uint32_t n = 0; n < PORTS; n++) reads(&ports[n], 16); }
        uint32_t half = 0;
        for (uint32_t n = 0; n < PORTS; n++) half += ports[n].half + (ports[n].step != 0);
        bad += half != 0;
    }
    return bad;
}

static void held_case(uint32_t every, uint32_t held_ms, uint32_t early)
{
    begins(1);
    for (uint32_t now = 0; now < 14000; now++) {
        ports[1].stalled = now >= 3000 && now < 8000;
        if (now < 12000 && now % 1000u == 0) { hello(0); hello(1); }
        if (now == 2900) for (uint32_t n = 0; n < early; n++) strike_or_release(110 + n, 100);
        if (now == 2900 + held_ms) for (uint32_t n = 0; n < early; n++) strike_or_release(110 + n, 0);
        if (every && now < 12000 && now % every == 0) strike_or_release(now / every % 100u, 100);
        if (every && now >= 100 && (now - 100) % every == 0 && now < 12100) strike_or_release((now - 100) / every % 100u, 0);
        pays(); reads(&ports[0], 16); if (now % 15u == 0) reads(&ports[1], 8);
    }
    uint32_t chord = 0; for (uint32_t n = 0; n < early; n++) chord += ports[1].down[110 + n] != 0;
    hung += chord != 0;
    printf("%s a note each %u ms and a chord of %u held over the start of a 5 s stall, released %u ms in: %u of the chord hang for good, %u of %u releases refused, half %u\n", chord ? "RED " : "ok  ", every, early, held_ms - 100, chord, lost_off, sent_off, ports[1].half);
}

int main(void)
{
    pays = one_turn;
    int good = 1;
    begins(1); plays_for(60000, 125, 100, 3, 0, 1u << 30, 1); good &= tells("cable never read, MC-420 on radio, 60 s, 8 notes/s", 1);
    begins(1); plays_for(60000, 125, 100, 7, 0, 1u << 30, 5); good &= tells("the same, the other radio port stalled as well", 1);
    begins(0); plays_for(60000, 125, 100, 3, 0, 1u << 30, 2); good &= tells("MC-420 on the cable, radio stalled, 60 s", 0);
    for (uint32_t own = 0; own < 2; own++) for (uint32_t every = 62; every <= 1000; every *= 2u) { begins(own); plays_for(12000, every, 100, 3, 3000, 8000, 1u << own); printf("%u ms a note: ", every); good &= tells(own ? "own port (radio) stalled 5 s" : "own port (cable) stalled 5 s", own); }
    for (uint32_t every = 44; every <= 124; every += 8u) held_case(every, 5000, 4);
    uint32_t half = fuzz();
    printf("random stalls, rooms and changes of port: %u of 2000 runs with a half message\n", half);
    return !good || half || hung;
}

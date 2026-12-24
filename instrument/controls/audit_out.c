#include <stdio.h>
#include <stdlib.h>
#include "out.h"

static int bad;
#define EXPECT(ok) do { if (!(ok)) { bad = 1; printf("FAIL line %d: %s\n", __LINE__, #ok); } } while (0)

static uint32_t starts, stops, start_at;
static void heard(void *self, uint32_t ports, uint32_t tick, uint8_t byte)
{
    (void)self;
    (void)ports;
    if (byte == 0xFA) { starts++; start_at = tick; }
    if (byte == 0xFC) stops++;
}

static int jack(const out_t *o) { return (out_ports(o) & PORT_JACK) != 0; }

static void the_jack_is_held_back_only_after_a_clocking_link(void)
{
    out_t o;
    out_start(&o, heard, 0, 0);
    out_link(&o, 1, 0, 1000);
    out_link(&o, 0, 0, 2000);
    EXPECT(jack(&o));
    out_link(&o, 1, 1, 50000);
    out_link(&o, 0, 0, 100000);
    EXPECT(!jack(&o));
    out_link(&o, 0, 0, 110000);
    out_play_pressed(&o, 129999);
    EXPECT(!jack(&o));
    out_play_pressed(&o, 130000);
    EXPECT(jack(&o));
    out_link(&o, 1, 1, 200000);
    out_link(&o, 0, 0, 210000);
    out_link(&o, 1, 0, 220000);
    EXPECT(jack(&o));
}

static void start_and_stop(void)
{
    out_t o;
    out_start(&o, heard, 0, 0);
    starts = stops = 0;
    out_first_loop(&o, 100);
    EXPECT(o.runs == 1 && o.starts == 1);
    out_run(&o, 0, 200);
    EXPECT(starts == 1 && start_at == 100);
    out_stop(&o, 210);
    out_stop(&o, 220);
    EXPECT(stops == 1 && !o.runs && !o.starts);
    out_run(&o, 200, 400);
    EXPECT(starts == 1 && stops == 1);
    out_first_loop(&o, 500);
    out_run(&o, 400, 600);
    EXPECT(starts == 2 && start_at == 500);
}

static void a_start_already_past_goes_with_the_next_pulse(void)
{
    out_t o;
    out_start(&o, heard, 0, 0);
    starts = 0;
    out_first_loop(&o, 900);
    out_run(&o, 1000, 1040);
    EXPECT(starts == 1 && start_at == 1000);
}

static void the_top_follows(uint32_t top)
{
    out_t o;
    uint32_t from = top + (1u << 22) + 123u;
    out_start(&o, heard, 0, top);
    out_run(&o, from, from);
    EXPECT(from - o.top < PULSE_TICKS);
    EXPECT((o.top - top) % PULSE_TICKS == 0);
}

int main(void)
{
    the_jack_is_held_back_only_after_a_clocking_link();
    start_and_stop();
    a_start_already_past_goes_with_the_next_pulse();
    the_top_follows(1000);
    the_top_follows(0x40000000u);
    return bad;
}

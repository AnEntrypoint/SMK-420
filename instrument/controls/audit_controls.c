#include <stdio.h>
#include <stdlib.h>
#include "controls.h"

static int bad;
#define EXPECT(ok) do { if (!(ok)) { bad = 1; printf("FAIL line %d: %s\n", __LINE__, #ok); } } while (0)

enum { BACK_LIKE = 3, ONE = 5, TWO = 7, LEVEL = CONTROL_KNOBS + 2 };
typedef struct { int32_t value[BUTTON_COUNT + 1][CONTROL_COUNT]; int on[BUTTON_COUNT]; uint32_t taps[BUTTON_COUNT]; } hand_t;
static hand_t own, other;
static provider_t both[2];
static controls_t c;

static uint32_t row(uint32_t hold) { return hold == NO_HOLD ? BUTTON_COUNT : hold; }
static int32_t get(void *self, uint32_t hold, uint32_t control) { return ((hand_t *)self)->value[row(hold)][control]; }
static void set(void *self, uint32_t hold, uint32_t control, int32_t value) { ((hand_t *)self)->value[row(hold)][control] = value; }
static void held(void *self, uint32_t button, int on) { ((hand_t *)self)->on[button] = on; }
static void tapped(void *self, uint32_t button) { ((hand_t *)self)->taps[button]++; }

static void begin(void)
{
    own = (hand_t){0};
    other = (hand_t){0};
    both[0] = (provider_t){&own, get, set, held, tapped};
    both[1] = (provider_t){&other, get, set, held, tapped};
    controls_start(&c, &both[0], &both[1], 0);
}

static void a_tap_is_shorter_than_350_ms(void)
{
    begin();
    controls_button(&c, ONE, 1, 1000);
    EXPECT(own.on[ONE] == 1);
    controls_button(&c, ONE, 0, 1349);
    EXPECT(own.on[ONE] == 0 && own.taps[ONE] == 1);
    controls_button(&c, ONE, 1, 2000);
    controls_button(&c, ONE, 0, 2350);
    EXPECT(own.taps[ONE] == 1);
}

static void under_a_modifier_neither_is_a_tap(void)
{
    begin();
    c.modifiers = 1u << BACK_LIKE;
    controls_button(&c, BACK_LIKE, 1, 0);
    controls_button(&c, ONE, 1, 10);
    controls_button(&c, ONE, 0, 20);
    controls_button(&c, BACK_LIKE, 0, 30);
    EXPECT(!own.taps[ONE] && !own.taps[BACK_LIKE]);
    controls_button(&c, ONE, 1, 1000);
    controls_button(&c, BACK_LIKE, 1, 1010);
    controls_button(&c, BACK_LIKE, 0, 1020);
    controls_button(&c, ONE, 0, 1030);
    EXPECT(!own.taps[ONE] && !own.taps[BACK_LIKE]);
    controls_button(&c, ONE, 1, 2000);
    controls_button(&c, TWO, 1, 2010);
    controls_button(&c, ONE, 0, 2020);
    controls_button(&c, TWO, 0, 2030);
    EXPECT(own.taps[ONE] == 1 && own.taps[TWO] == 1);
}

static void a_hold_moves_to_the_other_side(void)
{
    begin();
    controls_button(&c, ONE, 1, 0);
    controls_side(&c, 1);
    EXPECT(own.on[ONE] == 0 && other.on[ONE] == 1);
}

static void a_slow_fader(void)
{
    begin();
    own.value[BUTTON_COUNT][LEVEL] = 100;
    for (int32_t place = 8000; place >= 7990; place--) controls_fader_to(&c, 2, place, 0);
    EXPECT(own.value[BUTTON_COUNT][LEVEL] == 99);
}

static void a_fader_goes_on_from_the_value_it_finds(void)
{
    begin();
    own.value[BUTTON_COUNT][LEVEL] = 1000;
    controls_fader_to(&c, 2, 8000, 0);
    EXPECT(own.value[BUTTON_COUNT][LEVEL] == 1000);
    controls_fader_to(&c, 2, 4000, 0);
    EXPECT(own.value[BUTTON_COUNT][LEVEL] == 500);
    own.value[BUTTON_COUNT][LEVEL] = 12000;
    controls_fader_to(&c, 2, 2000, 0);
    EXPECT(own.value[BUTTON_COUNT][LEVEL] == 6000);
    a_slow_fader();
    other.value[BUTTON_COUNT][LEVEL] = 99;
    controls_fader_to(&c, 2, 7989, 1);
    EXPECT(other.value[BUTTON_COUNT][LEVEL] == 98);
    EXPECT(own.value[BUTTON_COUNT][LEVEL] == 99);
    a_slow_fader();
    own.value[BACK_LIKE][LEVEL] = 99;
    controls_button(&c, BACK_LIKE, 1, 0);
    controls_fader_to(&c, 2, 7989, 0);
    EXPECT(own.value[BACK_LIKE][LEVEL] == 98);
    EXPECT(own.value[BUTTON_COUNT][LEVEL] == 99);
}

int main(void)
{
    a_tap_is_shorter_than_350_ms();
    under_a_modifier_neither_is_a_tap();
    a_hold_moves_to_the_other_side();
    a_fader_goes_on_from_the_value_it_finds();
    return bad;
}

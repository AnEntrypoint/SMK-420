#include <stdio.h>
#include <stdlib.h>
#define INSTRUMENT_ON_KEYBOARD
#define memset keyboard_set
#define memcpy keyboard_copy
#define memcmp keyboard_compare
#define memmove keyboard_move
#include "memory.h"

static int bad;
#define EXPECT(ok) do { if (!(ok)) { bad = 1; printf("FAIL line %d: %s\n", __LINE__, #ok); } } while (0)

static int holds(const uint8_t *got, uint64_t want)
{
    for (uint32_t n = 0; n < 8u; n++) if (got[n] != (uint8_t)(want >> (8u * (7u - n)) & 15u)) return 0;
    return 1;
}

int main(void)
{
    uint8_t down[8] = {1, 2, 3, 4, 5, 6, 7, 8}, up[8] = {1, 2, 3, 4, 5, 6, 7, 8};
    EXPECT(keyboard_move(down, down + 2, 5) == down);
    EXPECT(holds(down, 0x0304050607060708u));
    EXPECT(keyboard_move(up + 2, up, 5) == up + 2);
    EXPECT(holds(up, 0x0102010203040508u));
    keyboard_move(up, up + 1, 0);
    keyboard_move(up + 1, up, 0);
    EXPECT(holds(up, 0x0102010203040508u));
    return bad;
}

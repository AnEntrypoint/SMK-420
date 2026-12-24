#include <stddef.h>
#include <stdio.h>
#include "instrument.h"
int main(void)
{
    printf("%zu %zu %zu %zu %zu %d %d\n", offsetof(instrument_t, bring.state), offsetof(instrument_t, store.state), offsetof(instrument_t, store.full), offsetof(instrument_t, loops.notes_used), offsetof(instrument_t, now.value) + 2u * (size_t)J_SET, (int)place_value(J_SET, 0), (int)place_value(J_SET, 1));
}

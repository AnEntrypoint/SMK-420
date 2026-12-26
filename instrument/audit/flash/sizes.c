#include <stddef.h>
#include <stdio.h>
#include "instrument.h"
int main(void)
{
    printf("%zu %zu %zu %zu %d %d %d\n", sizeof(set_t), offsetof(set_t, value), offsetof(set_t, used), offsetof(set_t, sung), (int)KIT_DRUMS, (int)(SOUND_COUNT * J_IN_SET + KIT_DRUMS * CONTROL_COUNT), (int)MOMENTS);
}

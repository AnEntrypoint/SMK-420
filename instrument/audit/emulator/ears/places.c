#include <stddef.h>
#include "../../instrument/controls/lights.h"
#include "../../instrument/controls/ways.h"
#include "../../instrument/controls/heard.h"
const unsigned places[] = {
    offsetof(instrument_t, loops),
    offsetof(loops_t, loop) + offsetof(loop_t, state),
    offsetof(loops_t, soundings),
    offsetof(loops_t, sounding),
    sizeof(sounding_t),
    offsetof(snd_rig_t, drums) + offsetof(snd_drums_t, voice),
    offsetof(snd_drum_voice_t, sounds),
    offsetof(snd_drum_voice_t, loud),
    offsetof(snd_drum_voice_t, velocity),
    offsetof(snd_rig_t, level_heard) + 4u * SND_TRACK_DRUMS,
    offsetof(snd_rig_t, duck) + offsetof(snd_duck_t, gain),
    offsetof(snd_rig_t, healed),
};

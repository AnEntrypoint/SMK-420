export const JOB_SAYS = {
  REVERB: 'How much of this sound goes to the reverb.',
  DELAY: 'How much of this sound goes to the delay.',
  TIME: 'Time between two echoes, in note lengths. It glides to the new time.',
  FILTER: 'Back from the middle: low-pass, the sound gets darker. Forward: high-pass, it gets thinner.',
  RESONANCE: 'Peak at the filter\'s edge.',
  DRIVE: 'Overdrive. The loudness stays about the same.',
  PITCH: 'Transposes the sound by semitones. With SCALE on, it moves by notes of the scale.',
  SHAPE: 'The main character of the sound. It does something different in each sound.',
  KEYS: 'Level of what you play now. Loops are not changed.',
  LOOPS: 'Level of all loops except drums.',
  DRUMS: 'Level of the drums, played and looped.',
  LENGTH: 'Makes decay and release of the sound shorter or longer.',
  FAR_TIME: 'Delay time of the MC-420, in milliseconds.',
  FAR_HIGHPASS: 'High-pass of the MC-420.',
  FAR_LOWPASS: 'Low-pass of the MC-420.',
  FAR_PITCH: 'Pitch of the MC-420.',
  FAR_FORMANT: 'Formant of the MC-420.',
  CLOUD: 'Grains of what plays, as a cloud over it. The bass stays out of it.',
  ROLL: 'Repeats the last notes, starting on the beat.',
  RATE: 'Speed of GATE and PUMP.',
  ALL_FILTER: 'One filter over everything. Back: low-pass. Forward: high-pass.',
  NOISE: 'Noise over everything. It follows ALL FILTER.',
  SCATTER: 'Moves the grains of the cloud apart.',
  SHIMMER: 'The cloud an octave higher.',
  GATE_PUMP: 'Back: GATE cuts everything in rhythm. Forward: PUMP, more ducking under the kick than the kit already has.',
  LEVEL_1: 'Level of the first loop in the picked group of four.',
  LEVEL_2: 'Level of the second loop in the group.',
  LEVEL_3: 'Level of the third loop in the group.',
  LEVEL_4: 'Level of the fourth loop in the group.',
  FAMILY: 'The group of sounds to choose from.',
  SOUND: 'The sound within the family.',
  KIT: 'The drum kit.',
  WIDTH: 'More voices, spread left and right.',
  MOTION: 'How far the sound\'s own movement goes.',
  SPEED: 'Speed of that movement, in time with the beat.',
  ENVELOPE: 'How far the envelope moves the filter. Back: it closes. Forward: it opens.',
  BITE: 'Sync or FM, depending on the sound.',
  SUB_NOISE: 'Back: adds a sub. Forward: adds noise.',
  INTERVAL: 'Distance of the second oscillator, in semitones.',
  GLIDE: 'Back: several notes at once. Forward: one note, gliding to the next.',
  ATTACK: 'Time until a note is at full level.',
  DECAY: 'Time until it has fallen to the sustain level.',
  SUSTAIN: 'Level while the key is down.',
  RELEASE: 'Time until it is silent after the key is let go.',
  TAIL: 'Length of the reverb.',
  FEEDBACK: 'How long the echoes go on. Above 100 only while FX is held; when you let go it falls to 95.',
  MOD_RATE: 'Speed of phaser, flanger and warble.',
  TONE: 'Reverb and delay darker or brighter.',
  PHASER: 'Back: phaser. Forward: flanger. On the sound in hand.',
  CRUSH: 'Fewer bits and a lower sample rate.',
  FAR_DRIVE: 'Drive of the MC-420.',
  FAR_INPUT: 'Level of the MC-420\'s input 1 or input 2, only while low G# or A# is held too. With both held, it sets both.',
  WARBLE: 'The echoes waver in pitch, like tape.',
  SPREAD: 'Echoes from the middle, or left and right in turn.',
  COPY: 'Repeats the loop\'s content up to this many bars.',
  ROOM: 'Adds empty bars after the loop.',
  LOOP_SPEED: 'Speed of the picked loop.',
  NOTE_LENGTH: 'Notes of the loop shorter or longer.',
  QUANTISE: 'Pulls the notes to the sixteenths. It can be turned back later.',
  SWING: 'Swing of this loop.',
  TRANSPOSE: 'Transposes the loop. Drums stay as they are.',
  MOVES: 'Length of the knob movements that are repeated.',
  ARP_LATCH: 'Forward: the arpeggio goes on after you let go. Back: it stops.',
  ARP_OCTAVES: 'Number of octaves.',
  ARP_RATE: 'Speed. ROLL plays the three sixteenths between two beats, the rolling bass.',
  ARP_GATE: 'Length of the notes.',
  ARP_ACCENT: 'Louder and softer notes.',
  ARP_SWING: 'Swing of the arpeggio.',
  ARP_TRANSPOSE: 'Transposes the arpeggio.',
  ARP_DIRECTION: 'Order of the notes.',
  REPEAT_LATCH: 'Forward: the repeats go on after you let go. Back: they stop.',
  REPEAT_RATE: 'Speed of the repeats.',
  REPEAT_GATE: 'Length of repeated notes.',
  REPEAT_ACCENT: 'Louder and softer repeats.',
  REPEAT_SWING: 'Swing of the repeats.',
  SCALE_KIND: 'The scale.',
  STRUM: 'Time from the first to the last note of a chord.',
  INVERSION: 'Turns the lowest notes up by an octave.',
  CHORD_SPREAD: 'Spreads the chord over more octaves.',
  TEMPO: 'The tempo.',
  LIGHT: 'Brightness of the pads.',
  GROOVE: 'Swing of arpeggio and repeats.',
  SET: 'The place that LOAD takes.',
  OUTPUT: 'Level of the audio output.',
};
export const JOB_LATER = { SCATTER: 'The scattering itself. Turning it only brings in CLOUD, if that is at zero.' };

export const LOW_SAYS = {
  PATCH: { says: 'Empty place: a press stores the sound, the effects and which loops play. Full place: a short press brings it back, held for a second it is emptied. From switch-on, the first places hold {kits}. The places are kept over switch-off only as part of a stored set. A# makes a drum from the sound in hand: hold A# and play a note, let go of A#, then press a drum key. Hold &lt; and press that drum key: the old drum is back. B puts a phrase on the keys: hold B, play up to 64 notes, let go. Each key then plays the phrase from its own note, with that sound, as long as the key is down. Hold B again and play nothing: the keys are single notes again.' },
  PARA: { says: 'White keys choose what the movement changes: FILTER, SHAPE, PITCH, LEVEL, PAN, BITE, WIDTH. Black keys choose its wave: SINE, SAW, SAW UP, SQUARE, RANDOM.' },
  FX: { says: 'Each lasts as long as the key is down. C throws the sound in hand to the reverb, D to the delay. E freezes the reverb. F cuts the bass, G sweeps the bass and the middle away, A cuts in sixteenths, B stops like a tape. The black keys repeat what was just played: a beat, a half, a quarter, an eighth, a sixteenth.' },
  SCALE: { says: 'The root note.' },
  CHORD: { says: 'The chord that one key plays.' },
  GLOBE: { says: 'C starts all loops from the top on the next beat. C# lets a loop end on any beat instead of 1, 2, 4, 8 beats. D is silence while the key is down, echoes ring on. D# steps through the gates: off, half beat, eighth, duck, swell. E is half speed and F double speed while the key is down. While G is down, the keys above the drums move the notes of all loops up: at octave 0 the first one not at all, each next key by a semitone. Drums do not move. Let go of G: the loops are back. A loads what is stored in the place chosen with K8. B, held for 1.6 seconds, clears all loops; &lt; brings them back.', later: [6, 8, 10], empty: [9] },
  'FADER BANK': { says: 'Picks a drum. K1, K2 and K4 to K8 then change this drum alone, K3 is the rumble of the kick, FADER3 is the drum\'s level and FADER4 its length.' },
};
export const LOW_PLAIN = {
  PATCH: ['A1', 'A2', 'A3', 'A4', 'A5', 'A6', 'A7', 'A8', 'A9', 'A10', 'sound to drum', 'record a phrase'],
  GLOBE: ['from the top', 'any length', 'silence', 'gates', 'half speed', 'double speed', 'resample', 'move loops', 'input 1', 'load', 'input 2', 'clear all'],
};

export const CONTROLS = [
  { id: 'screen', name: 'Screen', at: 'screen', rows: [
    { how: 'At rest, above', says: 'One box for each loop. The letter tells the sound: D drums, B BASS, L LEAD, S STAB, P PAD. Green plays, yellow is muted, red records. The box fills as the loop runs. A red frame with a dot: SEQ REC takes this pad next. The second row of boxes comes when it is needed.' },
    { how: 'At rest, middle', says: 'The bar with its four beats, the sound in hand and the tempo. The colour of the bar tells where the keys go: amber for this keyboard, blue-green for the KO. The first beat stands for the 12 lowest keys, the others for the upper keys.' },
    { how: 'At rest, below', says: 'A small picture for each button. Filled with colour: this button is on, as its own light shows. Hold a button: its page has the same colour.' },
    { how: 'While you turn or move', says: 'One large picture of what changes: the curve of a filter, echoes getting quieter, a level. The white dash tells which of the eight knobs or four faders it is. A number or a name stands there only where it helps. If the loops hold a recorded movement of it, that movement runs below.' },
    { how: 'While a button is held', says: 'The whole screen is for that button. The eight dots are K1 to K8 from left to right. K1, K3, K5 and K7 have their picture above the dots, K2, K4, K6 and K8 below. Dim pictures: these knobs keep their usual work. With some buttons, the 12 lowest keys are drawn at the bottom, each with what it does.' },
    { how: 'While a loop records', says: 'Red, with the number of the pad and the length so far in bars and beats.' }] },
  { id: 'pads', name: 'Pads', at: 'pad', rows: [
    { how: 'Press an empty pad', says: 'Records a loop. It begins with your first note. With other loops playing, it begins with the press.', covers: ['pad,-empty'] },
    { how: 'Press it again', says: 'The loop is closed at the nearest 1, 2, 4, 8, 16, 32 or 64 beats and plays. The first loop sets the tempo if none was set.', covers: ['pad,-recording'] },
    { how: 'Press a playing pad', says: 'Mutes it at once. Press again: it plays again, in place.', covers: ['pad,-playing-/-muted'] },
    { how: 'Hold a pad', says: 'Held alone for a second it is erased. The light fades out while you hold. &lt; brings it back.', covers: ['pad'] },
    { how: 'Light', says: 'Red: records. Green: plays. Yellow: muted. Faint red: the pad that SEQ REC takes next.' }] },
  { id: 'low-keys', name: 'The 12 lowest keys', at: 'low', rows: [
    { how: 'Play', says: 'Drums, from low C: {drums}.', covers: ['lowest-12-keys:s'] },
    { how: 'Play with FADER BANK dark', says: 'They play the sound in hand, like the other keys.' },
    { how: 'Play with > lit', setup: 'ko', says: 'They play the pads of the KO: notes 36 to 47, channel 1.' },
    { how: 'Play with BT lit', setup: 'mc', says: 'The MC-420\'s first twelve drums.', covers: ['lowest-12-keys:m'] },
    { how: 'With a button held', says: 'With PATCH, PARA, FX, SCALE, CHORD or GLOBE held they choose something. The screen shows what each one does. See these buttons.' }] },
  { id: 'upper-keys', name: 'The 25 upper keys', at: 'key', rows: [
    { how: 'Play', says: 'The sound in hand. How hard you play is heard. {notes}', covers: ['upper-25-keys'] }] },
  { id: 'pitch', name: 'PITCH', at: 'pitch', rows: [
    { how: 'Move', says: 'Bends the sound in hand by up to two semitones.', covers: ['pitch-wheel'] }] },
  { id: 'mod', name: 'MOD', at: 'mod', rows: [
    { how: 'Move', says: 'Adds more of the sound\'s own movement.', covers: ['mod-wheel'] }] },
  { id: 'pedal', name: 'SUSTAIN', at: '', rows: [
    { how: 'Press', says: 'Holds the notes of the sound in hand until you let go. Not the drums. Never tried with a real pedal.', covers: ['pedal'] }] },
  { id: 'knob-bank', name: 'KNOB BANK', at: 'b0', page: 1, rows: [
    { how: 'Tap', says: 'The drop: all eight effects of this button go back at once. Pressed a little early, it waits for the beat. &lt; brings them back.', covers: ['knob-bank@tap'] }],
    holds: 'Eight effects over everything that plays.' },
  { id: 'fader-bank', name: 'FADER BANK', at: 'b1', page: 2, rows: [
    { how: 'Tap', says: 'Lit: the 12 lowest keys are drums. Dark: all 37 keys play the sound in hand.', covers: ['fader-bank@tap'] },
    { how: 'Hold and press a pad', says: 'Picks this loop without muting it. The knobs then change the sound with the most notes in it.', covers: ['pad-or-drum-key@fader-bank', 'k1-k8@fader-bank:s'] },
    { how: 'Hold, press a kick key, turn K3', says: 'RUMBLE: the low room behind the kick, one for both kicks. Each style starts with its own amount.', covers: ['k3@fader-bank-+-kick:s'] }],
    holds: 'The faders are the levels of the picked loop and its three neighbours.' },
  { id: 'back', name: '&lt;', at: 'b2', plain: '< (back)', rows: [
    { how: 'Tap', says: 'Undo, up to {undo} steps. While a loop records: throws it away.', covers: ['<@tap'] },
    { how: 'Hold and press a pad', says: 'Takes back the last change of this pad. The pads that can go back are lit.', covers: ['<@held-+-pad'] },
    { how: 'Hold and turn a knob', says: 'Puts this knob back to where the sound starts.', covers: ['<@held-+-touch'] },
    { how: 'Hold and press a button', says: 'PATCH: the whole sound back. PARA: its inside back. FX: sends and effects back. KNOB BANK: the drop. SEQ: knob movements off. OCTAVE: octave 0. GLOBE: 120 BPM.' },
    { how: 'Hold and press SEQ PLAY', says: 'All notes off, here and on the KO. Use it when a note hangs.' }] },
  { id: 'out', name: '&gt;', at: 'b3', plain: '> (out)', rows: [
    { how: 'Tap', setup: 'ko', says: 'The keys play the KO instead of the inner sounds. Tap again: back.', covers: ['>@tap-/-hold'] },
    { how: 'Hold', setup: 'ko', says: 'The same, only while it is held.' },
    { how: 'With FADER BANK dark', setup: 'ko', says: 'All 37 keys and the pitch wheel go to the KO.' },
    { how: 'Alone', setup: 'alone', says: 'The keys you switch over are silent, because nothing is connected. Tap again to come back.' }] },
  { id: 'octave', name: 'OCTAVE −, OCTAVE +', at: 'b4 b5', rows: [
    { how: 'Tap', says: 'The upper keys an octave lower or higher, up to three. With FADER BANK dark: all keys.', covers: ['octave--,-+@tap'] },
    { how: 'Hold both for a second', says: 'Opens the STORE page. K1 chooses what: the whole set, the loops, the sound in hand, the kit, or the state at switch-on. K8 chooses the place, 1 to 6. OCTAVE + stores, OCTAVE − leaves. It stores only in silence, up to 3 seconds after the last drum.', covers: ['octave---and-+@held-1-s'] }] },
  { id: 'play', name: 'SEQ PLAY', at: 'b16', rows: [
    { how: 'Press', says: 'Stops all loops. Press again: the same loops come back from the top.', covers: ['play@tap'] }] },
  { id: 'rec', name: 'SEQ REC', at: 'b17', rows: [
    { how: 'Press', says: 'Records into the next empty pad, the one with the faint red light. Press again: the loop is closed and plays. It works while any other button is held.', covers: ['rec@tap'] }] },
  { id: 'patch', name: 'PATCH', at: 'b12', page: 3, rows: [
    { how: 'Tap', says: 'The next sound for the upper keys: BASS, LEAD, STAB, PAD.', covers: ['patch@tap'] }],
    holds: 'Choose the sound and the drum kit. You hear it at once.' },
  { id: 'para', name: 'PARA', at: 'b13', page: 4, rows: [
    { how: 'Tap', says: 'K1 to K8 change the inside of the sound in hand, as with PARA held, until you tap again. The faders keep their work.', covers: ['para@tap:s'] }],
    holds: 'The inside of the sound in hand.' },
  { id: 'fx', name: 'FX', at: 'b14', page: 5, rows: [
    { how: 'Tap', says: 'All sends and effects of all sounds back to zero. &lt; brings them back.', covers: ['fx@tap'] }],
    holds: 'Reverb and delay, and effects that last as long as a key is down.' },
  { id: 'seq', name: 'SEQ', at: 'b15', page: 6, rows: [
    { how: 'Tap', says: 'All loops out on the next bar. Tap again: in on the next bar.', covers: ['seq@tap'] },
    { how: 'Hold and press an empty pad', says: 'Keeps what you just played as a loop of 1, 2 or 4 bars, without having recorded.', covers: ['pad@seq'] },
    { how: 'Hold and press a full pad', says: 'Picks this loop. If you turn and play nothing before letting go, it is muted on the next bar.' },
    { how: 'Hold and play', says: 'Adds the notes to the picked loop.', covers: ['upper-and-low-keys@seq'] }],
    holds: 'The picked loop.' },
  { id: 'arp', name: 'ARP', at: 'b6', page: 7, rows: [
    { how: 'Tap', says: 'Arpeggio on or off for the sound in hand.', covers: ['arp@tap'] },
    { how: 'Tap twice', says: 'On, and it goes on when you let go of the keys. One tap ends it.', covers: ['arp@twice'] }], holds: 'The arpeggio of the sound in hand.' },
  { id: 'repeat', name: 'NOTE REPEAT', at: 'b7', page: 8, rows: [
    { how: 'Tap', says: 'Repeats a held drum key in time. With FADER BANK dark: a held note. Tap again: off.', covers: ['note-repeat@tap'] },
    { how: 'Tap twice', says: 'On, and it goes on when you let go. One tap ends it.', covers: ['note-repeat@twice'] }], holds: 'The repeats.' },
  { id: 'scale', name: 'SCALE', at: 'b8', page: 9, rows: [
    { how: 'Tap', says: 'On: the upper keys play only notes of the scale. Off: all notes.', covers: ['scale@tap'] },
    { how: 'Tap twice', says: 'On, in the next of the eight scales.', covers: ['scale@twice'] }], holds: 'Root and scale.' },
  { id: 'chord', name: 'CHORD', at: 'b9', page: 10, rows: [
    { how: 'Tap', says: 'On: one key plays a chord with the sound in hand.', covers: ['chord@tap'] }], holds: 'Which chord, and how it is played.' },
  { id: 'globe', name: 'GLOBE', at: 'b10', page: 11, rows: [
    { how: 'Tap four times', says: 'Sets the tempo. The light then shows the beat, brighter on the first beat of a bar.', covers: ['globe@tap'] }], holds: 'Tempo, light and output, and moves that change all loops.' },
  { id: 'bt', name: 'BT', at: 'b11', rows: [
    { how: 'Tap', setup: 'alone', says: 'Says ALONE on the screen: no MC-420 is connected.' },
    { how: 'Tap', setup: 'mc', says: 'Turns the knobs and keys over to the MC-420. Hold: only while it is held.', covers: ['bt@tap-/-hold'] }] },
];
export const DECIDED_NOT_BUILT = [];
export const PLANNED = ['k1-k8@pad-held,-or-touched-under-fader-bank:s', 'k4-k8,-f4@knob-bank-+-fader-bank:s', 'k1-k8@fader-bank-+-pad-held', 'k1-k8@after-a-fader-bank-tap', 'k2-k7-k8@note-repeat:s', 'k1-k6-k8@scale:s', 'k1-k2-k4-k6@chord:s', 'k1-k2-k5-k7@globe:s', 'pad@patch', 'k2-k8@patch:s', 'f1-f4@any-of-arp,-note-repeat,-scale,-chord,-patch,-fx,-seq,-knob-bank:s', 'f1-f3@globe:s'];
export const LEAVING = ['k1-k8@fader-bank:s'];
export const MC_ROWS = ['k4@patch:m', 'para@tap:m', 'k1-k8@after-a-para-tap:m', 'k1-k8@para:m', 'k1-k8@fader-bank:m', 'k1@globe-+-low-g#,-a#:m'];

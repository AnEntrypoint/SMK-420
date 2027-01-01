const B = { KNOB_BANK: 0, FADER_BANK: 1, BACK: 2, OUT: 3, OCTAVE_DOWN: 4, OCTAVE_UP: 5, ARP: 6, REPEAT: 7, SCALE: 8, CHORD: 9, GLOBE: 10, BT: 11, PATCH: 12, PARA: 13, FX: 14, SEQ: 15, PLAY: 16, REC: 17 };
const BUTTON = 0, PAD = 1, KEY = 2, KNOB = 3, KICK = 0, HAT = 6;

function script(write) {
  const events = [], says = [];
  let now = 0;
  const put = (at, what, which, value) => events.push([Math.round(at), what, which, value]);
  const s = {
    wait(ms) { now += ms; return s; },
    say(text) { says.push([Math.round(now), text]); return s; },
    down(b) { put(now, BUTTON, b, 1); return s; },
    up(b) { put(now, BUTTON, b, 0); return s; },
    tap(b) { put(now, BUTTON, b, 1); put(now + 120, BUTTON, b, 0); now += 420; return s; },
    pad(p) { put(now, PAD, p, 110); put(now + 110, PAD, p, 0); return s; },
    hold(p, ms) { put(now, PAD, p, 110); put(now + ms, PAD, p, 0); return s; },
    key(k, ms, velocity = 104) { put(now, KEY, k, velocity); put(now + ms, KEY, k, 0); return s; },
    bar(beat, notes) { for (const [at, k, length, velocity] of notes) { put(now + at * beat, KEY, k, velocity ?? 104); put(now + (at + length) * beat, KEY, k, 0); } return s; },
    turn(knob, whole, ms) { const steps = Math.max(1, Math.round(ms / 30)); for (let i = 0; i < steps; i++) put(now + i * 30, KNOB, knob, Math.round(whole * (i + 1) / steps) - Math.round(whole * i / steps)); now += ms; return s; },
  };
  write(s);
  events.sort((a, b) => a[0] - b[0]);
  return { events, says, length: Math.max(now, events.at(-1)[0]) };
}

const BEAT = 500, DUB_BEAT = 492;
const four = [0, 1, 2, 3].map(b => [b, KICK, 0.2, 118]);
const offs = [0.5, 1.5, 2.5, 3.5].map(b => [b, HAT, 0.1, 84]);
const loop = s => s.say('Press an empty pad. It turns red.').pad(0).wait(1300)
  .say('Play. The recording begins with your first note.').bar(BEAT, [...four, ...offs]).wait(4 * BEAT)
  .say('Press the pad again, on the beat. It turns green and the loop plays.').pad(0).wait(4 * BEAT);
const stab = s => s.tap(B.PATCH).tap(B.PATCH);
const dub = s => s.say('Hold PATCH and press low D: a kit and sounds to start a dub with.').down(B.PATCH).wait(600).key(2, 120).wait(300).up(B.PATCH).wait(500)
  .say('Press pad 1, play kick and hat for four beats, press pad 1 again.').pad(0).wait(700).bar(DUB_BEAT, [...four, ...offs]).wait(4 * DUB_BEAT).pad(0).wait(4 * DUB_BEAT)
  .say('Tap PATCH twice for STAB, then CHORD.');
const dubEnd = s => { stab(s); s.tap(B.CHORD).say('Turn K1 for reverb and K2 for echo.').turn(0, 6200, 500).turn(1, 8600, 600); return s; };

export const DEMOS = [
  { id: 'loop', title: 'Record a loop', short: 'Press an empty pad, play, press it again.', ...script(loop), ends: { plays: [0], sounds: true } },
  { id: 'echo', title: 'Throw an echo', short: 'Hold FX, then hold low D while you play a note. Let go of D: the echo goes on alone.', before: script(s => { loop(s); stab(s); s.wait(300); }).events,
    ...script(s => s.say('Hold FX and keep it held.').down(B.FX).wait(900).say('Keep FX held. Hold low D and play a note.').key(2, 700).wait(150).key(26, 220, 112).key(29, 220, 112).key(33, 220, 112).wait(550)
      .say('Let go of D. The echo goes on by itself.').wait(2400).say('Once more.').key(2, 700).wait(150).key(24, 220, 112).key(28, 220, 112).key(31, 220, 112).wait(700).up(B.FX).wait(3000)), ends: { plays: [0], sounds: true } },
  { id: 'dub', title: 'Make a dub loop', short: 'Hold PATCH and press low D for a kit and sounds. Then record drums on one pad and chords on another.',
    ...script(s => dubEnd(dub(s)).wait(200).say('Press pad 2, play two chords in four beats, press pad 2 again.').pad(1).wait(20).bar(DUB_BEAT, [[0.75, 26, 0.3, 104], [2.5, 26, 0.25, 84]]).wait(4 * DUB_BEAT).pad(1).wait(500)
      .say('Two loops play. Hold FX and low D to throw the next chord.').wait(6000)), ends: { plays: [0, 1], sounds: true } },
  { id: 'mute', title: 'Mute a loop and bring it back', short: 'Press the pad of a playing loop. Press it again.', before: script(loop).events,
    ...script(s => s.say('Press the green pad. It turns yellow and is silent.').pad(0).wait(2000).say('Press it again. It plays on in place.').pad(0).wait(2500)), ends: { plays: [0], sounds: true } },
  { id: 'undo', title: 'Undo', short: 'Tap <.', before: script(loop).events,
    ...script(s => s.say('Hold the pad for two seconds. The loop is erased.').hold(0, 2250).wait(2200).say('Tap <. It is back.').tap(B.BACK).wait(2200)), ends: { plays: [0], sounds: true } },
  { id: 'drop', title: 'Take everything away and drop', short: 'Hold KNOB BANK and turn K4 forward. Tap KNOB BANK for the drop.', before: script(loop).events,
    ...script(s => s.say('Hold KNOB BANK and turn K4. The low end goes away.').down(B.KNOB_BANK).wait(500).turn(3, 6200, 3200).wait(200).up(B.KNOB_BANK).wait(900).say('Tap KNOB BANK. Everything is back at once.').tap(B.KNOB_BANK).wait(3200)), ends: { plays: [0], sounds: true } },
  { id: 'build', title: 'Build up with one knob', short: 'Hold KNOB BANK and turn K6 slowly to the end. Tap KNOB BANK for the drop.', before: script(loop).events,
    ...script(s => s.say('Hold KNOB BANK and turn K6. The lows go, noise comes, the last notes roll.').down(B.KNOB_BANK).wait(500).turn(5, 16400, 6000).wait(300).up(B.KNOB_BANK).say('Tap KNOB BANK. Everything is back at once.').tap(B.KNOB_BANK).wait(3200)), ends: { plays: [0], sounds: true } },
  { id: 'hand', title: 'Keep a control on hand', short: 'Hold FX, turn K7, tap KNOB BANK. WARBLE is now on knob 5.', before: script(loop).events,
    ...script(s => s.say('Hold FX and turn K7.').down(B.FX).wait(700).turn(6, 5000, 800).wait(600).say('Tap KNOB BANK. WARBLE goes to knob 5.').tap(B.KNOB_BANK).wait(1400).up(B.FX).wait(900).say('Knob 5 turns it with nothing held.').turn(4, 7000, 1500).wait(1500)
      .say('Hold < and tap KNOB BANK: the knobs have their old jobs back.').down(B.BACK).wait(500).tap(B.KNOB_BANK).wait(900).up(B.BACK).wait(1500)), ends: { plays: [0], sounds: true } },
  { id: 'keep', title: 'Keep what you just played', short: 'Nothing was recording? Hold SEQ and press an empty pad.', before: script(loop).events,
    ...script(s => { stab(s); s.wait(1000).say('Play something. Nothing records.').bar(BEAT, [[0, 26, 0.3], [0.75, 29, 0.3], [1.5, 26, 0.3], [2.5, 31, 0.3]]).wait(4 * BEAT).say('Hold SEQ and press the faint green pad. It plays as a loop.').down(B.SEQ).wait(500).pad(1).wait(400).up(B.SEQ).wait(3500); }), ends: { plays: [0, 1], sounds: true } },
  { id: 'store', title: 'Store a set and load it', short: 'Stop the loops. Hold OCTAVE − and + for a second, then press OCTAVE +.', before: script(loop).events,
    ...script(s => s.say('Stop the loops with SEQ PLAY. Storing needs silence.').tap(B.PLAY).wait(1500).say('Hold OCTAVE − and OCTAVE + for a second. The STORE page opens.').down(B.OCTAVE_DOWN).down(B.OCTAVE_UP).wait(1300).up(B.OCTAVE_DOWN).up(B.OCTAVE_UP).wait(1500)
      .say('Press OCTAVE +. The set is stored.').tap(B.OCTAVE_UP).wait(2200).say('Hold GLOBE and press the highest key. Everything is cleared.').down(B.GLOBE).wait(600).key(36, 200).wait(2400).say('Low A loads the set again.').key(9, 200).wait(600).up(B.GLOBE).wait(800)
      .say('Press SEQ PLAY. The loop is back.').tap(B.PLAY).wait(3500)), ends: { plays: [0], sounds: true } },
  { id: 'ko', title: 'Play a KO from the lowest keys', short: 'Tap >. The 12 lowest keys now play the KO.', silent: 'The page has no KO, so these keys are silent here.', before: script(loop).events,
    ...script(s => s.say('Tap >. The screen shows where the lowest keys go now.').tap(B.OUT).wait(300).say('The lowest keys send notes 36 to 47 on channel 1.').bar(BEAT, four).wait(4 * BEAT).say('Tap > again to come back.').tap(B.OUT).wait(1500)), ends: { plays: [0], sends: [0x90, 36] } },
];

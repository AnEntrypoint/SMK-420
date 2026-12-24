import { writeFile } from 'node:fs/promises';
import { load } from './load.mjs';
import { DEMOS } from '../content/demos.mjs';
import { LOW_SAYS } from '../content/controls.mjs';

const [path, to] = process.argv.slice(2);
const live = await load(path), { e } = live, failed = [];
const must = (name, right, got) => { console.log(right ? 'ok  ' : 'FAIL', name, right ? '' : JSON.stringify(got)); if (!right) failed.push(name); };
e.start();
const facts = live.facts();
await writeFile(to + '/facts.json', JSON.stringify(facts, null, 1));
must('24 sounds', facts.sounds.flat().length === 24, facts.sounds);
must('six kits', facts.kits.length === 6, facts.kits);
must('twelve pages', facts.pages.length === 12, facts.pages.length);
live.run(500);
must('silent before a key', live.loudest() < 0.001, live.loudest());
e.act(2, 14, 110);
live.run(100);
let loud = 0;
for (let i = 0; i < 8; i++) loud = Math.max(loud, live.loudest());
must('a key sounds, below full scale', loud > 0.01 && loud < 1, loud);
e.act(2, 14, 0);
live.run(3000);
live.settle();
await writeFile(to + '/ready.png', live.png());
live.pad(0);
must('an empty pad waits or records', [1, 2].includes(e.loop_state(0)), e.loop_state(0));
for (let i = 0; i < 4; i++) { live.key(12 + i * 3, 100, 200); live.run(280); }
live.settle();
await writeFile(to + '/records.png', live.png());
live.pad(0);
live.run(2500);
must('the second press makes it play', e.loop_state(0) === 3, e.loop_state(0));
must('the loop has a length', e.loop_length(0) > 0, e.loop_length(0));
let again = 0;
for (let i = 0; i < 90; i++) again = Math.max(again, live.loudest());
must('the loop sounds with no key held', again > 0.01, again);
live.settle();
await writeFile(to + '/plays.png', live.png());
for (const demo of DEMOS) {
  e.start();
  live.run(400);
  if (demo.before) live.play(demo.before);
  live.run(200);
  e.sent_clear();
  live.play(demo.events);
  live.run(600);
  live.settle();
  await writeFile(to + '/show-' + demo.id + '.png', live.png());
  const states = [...Array(16).keys()].map(p => e.loop_state(p)), playing = states.map((s, p) => s === 3 ? p : -1).filter(p => p >= 0);
  must('show ' + demo.id + ': the pads end as told', JSON.stringify(playing) === JSON.stringify(demo.ends.plays), states);
  if (demo.ends.sounds) { let most = 0; for (let i = 0; i < 90; i++) most = Math.max(most, live.loudest()); must('show ' + demo.id + ': it sounds at the end, below full scale', most > 0.01 && most < 1, most); }
  if (demo.ends.sends) { const sent = live.sent(); must('show ' + demo.id + ': the KO gets its notes', sent.some((b, i) => b === demo.ends.sends[0] && sent[i + 1] === demo.ends.sends[1]), sent.slice(0, 40)); }
}
const HELD = { PATCH: 12, GLOBE: 10, FX: 14, PARA: 13, SCALE: 8, CHORD: 9 };
for (const [name, button] of Object.entries(HELD)) for (let key = 0; key < 12; key++) {
  e.start();
  live.run(1000);
  live.press(button, 1);
  live.run(500);
  e.says_nothing();
  e.act(2, key, 100);
  live.run(20);
  const later = LOW_SAYS[name].later?.includes(key) ?? false;
  if (LOW_SAYS[name].empty?.includes(key)) { must(name + ' + low key ' + key + ': says that nothing is stored', e.says_not_there() === 1, e.says_not_there()); continue; }
  must(name + ' + low key ' + key + (later ? ': marked as not there yet' : ': there'), (e.says_not_there() === 1) === later, e.says_not_there());
}
const first = () => { live.settle(); return live.panel(); }, today = (name, right, got) => must('the texts are still true: ' + name, right, got);
e.start();
live.run(1000);
live.tap(1);
live.run(500);
today('a tap on FADER BANK leaves the knobs as they are', first().dials[0][0] === 'REVERB', first().dials[0]);
live.tap(1);
live.pad(0);
for (let i = 0; i < 4; i++) { live.key(14 + i, 100, 200); live.run(280); }
live.pad(0);
live.run(2500);
e.act(1, 0, 110);
live.run(500);
today('a held pad leaves the knobs as they are', first().dials[0][0] === 'REVERB', first().dials[0]);
live.turn(0, 600);
live.run(50);
e.act(1, 0, 0);
live.run(1000);
live.press(8, 1);
live.run(500);
live.turn(0, 900);
live.run(100);
const turned = first().values[0];
live.press(8, 0);
live.run(1500);
today('a knob turned while SCALE is held stays', turned > 0 && first().values[0] === turned, [turned, first().values[0]]);
live.press(10, 1);
live.run(500);
e.act(2, 11, 100);
live.run(200);
e.act(2, 11, 0);
live.run(100);
today('CLEAR ALL does nothing at a short press', e.loop_state(0) !== 0, e.loop_state(0));
e.act(2, 11, 100);
live.run(1800);
today('CLEAR ALL clears after 1.6 seconds', e.loop_state(0) === 0, e.loop_state(0));
const holds = {}, looks = new Map();
for (const button of ['', 0, 1, 6, 7, 8, 9, 10, 12, 13, 14, 15]) {
  e.start();
  live.run(3000);
  if (button !== '') { live.press(button, 1); live.run(600); }
  live.settle();
  holds[button] = live.panel();
  const look = live.png().toString('base64');
  must('screen with ' + (button === '' ? 'nothing' : 'button ' + button) + ' held: a picture of its own', !looks.has(look), looks.get(look));
  looks.set(look, button);
  if (button !== '') await writeFile(to + '/hold-' + button + '.png', live.png());
}
e.start();
live.run(3000);
const paper = () => { live.settle(); const c = new Uint16Array(e.memory.buffer, e.at_dots(), 240 * 240)[132 * 240 + 139]; return (c >> 11) + (c >> 6 & 31) + (c & 31); }, dark = paper();
live.tap(9);
live.run(3000);
must('a button that is on is seen on the screen', live.lights()[48 + 9] === 2 && paper() > 2 * dark, [live.lights()[48 + 9], dark, paper()]);
must('FX held renames the knobs', holds[14].dials[0][0] === 'TAIL' && holds[''].dials[0][0] === 'REVERB', [holds[14].dials[0], holds[''].dials[0]]);
await writeFile(to + '/holds.json', JSON.stringify(holds));
e.start();
const begun = performance.now();
live.run(10000);
console.log('10 s of sound took', Math.round(performance.now() - begun), 'ms here;', JSON.stringify(live.shown()));
if (failed.length) process.exit(1);

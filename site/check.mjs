import { readFile, readdir, stat } from 'node:fs/promises';
import { CONTROLS, MC_ROWS, DECIDED_NOT_BUILT, PLANNED, LEAVING, LOW_SAYS } from './content/controls.mjs';
import { DEMOS } from './content/demos.mjs';
import { PLAIN, stateOf } from './content/faults.mjs';

const [out, live] = process.argv.slice(2), here = new URL('.', import.meta.url).pathname, wrong = [];
const no = (where, what) => wrong.push(where + ': ' + what);
const facts = JSON.parse(await readFile(live + '/facts.json', 'utf8')), files = await readdir(out), html = files.filter(f => f.endsWith('.html')), text = {};
for (const f of html) text[f] = await readFile(out + '/' + f, 'utf8');
const ids = Object.fromEntries(html.map(f => [f, [...text[f].matchAll(/\sid="([^"]+)"/g)].map(m => m[1])]));

const VOID = new Set(['meta', 'link', 'img', 'input', 'br', 'hr', 'rect', 'circle']);
for (const f of html) {
  const page = text[f], body = page.replace(/<script[^>]*><\/script>/g, '');
  if (new Set(ids[f]).size !== ids[f].length) no(f, 'the same id twice: ' + ids[f].filter((x, i) => ids[f].indexOf(x) !== i));
  if ((page.match(/<h1[ >]/g) || []).length !== 1) no(f, 'needs exactly one h1');
  if (!/<html lang="en">/.test(page) || !/<title>[^<]+<\/title>/.test(page) || !/name="description" content="[^"]+"/.test(page)) no(f, 'language, title or description missing');
  const open = [];
  for (const m of body.matchAll(/<(\/?)([a-z][a-z0-9]*)((?:"[^"]*"|[^">])*?)(\/?)>/g)) {
    if (VOID.has(m[2]) || m[4]) continue;
    if (!m[1]) open.push(m[2]); else if (open.pop() !== m[2]) { no(f, 'tags do not close in order at </' + m[2] + '> near ' + body.slice(Math.max(0, m.index - 60), m.index)); break; }
  }
  let level = 0;
  for (const m of page.matchAll(/<h([1-6])[ >]/g)) { if (+m[1] > level + 1) no(f, 'heading level jumps to h' + m[1]); level = +m[1]; }
  for (const m of page.matchAll(/<img [^>]*>/g)) if (!/ alt="/.test(m[0])) no(f, 'picture without alt');
  for (const m of page.matchAll(/(?:src|href)="([^"]+)"/g)) {
    const to = m[1];
    if (/^https:\/\/github\.com\/AnEntrypoint\/SMK-420|^https:\/\/jvitkauskas\.github\.io\/m-apps\//.test(to)) { if (/ src="/.test(m[0])) no(f, 'loads from elsewhere: ' + to); continue; }
    if (/^[a-z]+:/.test(to)) { no(f, 'link to an unlisted place: ' + to); continue; }
    const [path, hash] = to.split('#'), name = path === './' ? 'index.html' : path || f;
    if (!files.includes(name)) no(f, 'broken link ' + to);
    else if (hash && !ids[name]?.includes(hash)) no(f, 'no such place ' + to);
  }
  const words = page.replace(/<[^>]*>/g, ' ');
  for (const word of [/\bsafe(ly)?\b/i, /\bunleash|\bseamless|\bpowerful|\bultimate|\bstunning|\brevolution|\bnext.level|\bgame.chang|\beffortless|\belevate/i, /undefined|NaN|\[object/, /[\u{1F300}-\u{1FAFF}]/u]) if (word.test(words)) no(f, 'must not say ' + words.match(word)[0]);
  if (/lanmower@|@gmail|\/home\/|192\.168\./.test(page)) no(f, 'private text');
}
const audit = await readFile(here + '../ANALYSIS.md', 'utf8'), signed = /^Signed: [0-9a-f]{64}$/m.test(audit);
for (const k of facts.kits) for (const d of k.drums) if (/clap|snap/i.test(d)) no('sound.html', k.name + ' has a clap: ' + d);
const clap = facts.drums.findIndex(d => /clap|snap/i.test(d));
for (const d of DEMOS) if (clap >= 0 && [...d.events, ...(d.before ?? [])].some(([, what, key, v]) => what === 2 && key === clap && v)) no('demos', d.id + ' strikes a clap');
if (!signed) for (const f of files) {
  if (/\.(fwsc|fwpk|ufw|bin)$/.test(f)) no(f, 'a package on the site before the analysis is signed');
  if (text[f] && /download=|\.fwsc|requestMIDIAccess/.test(text[f])) no(f, 'an install or download before the analysis is signed');
}
if (!signed && !/nothing to install yet/i.test(text['index.html'])) no('index.html', 'must say that there is nothing to install yet');
const start = audit.match(/^\| A38 \|.*\|\s*([^|]*?)\s*\|$/m);
if (!start || stateOf(start[1]) !== 'closed') for (const f of html) if (f !== 'state.html' && /download mode|(while|when) switching on|KNOB BANK (and|\+|with) (SEQ )?REC/i.test(text[f].replace(/<[^>]*>/g, ' '))) no(f, 'names a button at switch-on before A38 is closed');
for (const m of audit.split('## Ways to fail')[0].matchAll(/^\| (A\d+) \|/gm)) if (!PLAIN[m[1]]) console.log('WANTED a plain sentence in faults.mjs for', m[1]);

const { judge, SIZE, RECORD, MARK } = await import('./look/backup.mjs');
const made = (record, mark, { size = SIZE, zero = 0, differs = 0 } = {}) => { const b = new Uint8Array(size).fill(255), put = (at, t) => { for (let i = 0; i < 7; i++) b[at + i] = t.charCodeAt(i); b[at + 7] = zero; }; if (record) put(RECORD, 'trimdat'); if (mark) put(MARK, 'usrdata'); if (differs) b[0xC1100] = differs; return { name: 'made', size, bytes: async () => b }; };
const SAME = 'Both files hold the same calibration.', STOP = 'Do not start V016 on this keyboard.', NONE = 'no calibration. Do not throw away';
for (const [name, given, has, hasNot] of [
  ['whole', [made(1, 1), made(1, 1)], [SAME], ['Wrong', STOP, NONE]],
  ['mark missing', [made(1, 0), made(1, 0)], [STOP, SAME], [NONE]],
  ['record missing', [made(0, 1), made(0, 1)], [NONE], [SAME, STOP]],
  ['both blank', [made(0, 0), made(0, 0)], [NONE], [SAME, STOP]],
  ['no zero after the words', [made(1, 1, { zero: 65 }), made(1, 1, { zero: 65 })], [NONE], [SAME, 'record is there']],
  ['wrong size', [made(1, 1, { size: SIZE - 1 }), made(1, 1)], ['1,048,575 bytes'], [SAME]],
  ['one file', [made(1, 1)], ['Only one file'], [SAME]],
  ['one file, mark missing', [made(1, 0)], [STOP], [SAME]],
  ['three files', [made(1, 1), made(1, 1), made(1, 1)], ['You chose 3 files'], [SAME]],
  ['two that differ', [made(1, 1, { differs: 7 }), made(1, 1)], ['differs between'], [SAME]],
]) {
  const says = await judge(given), all = says.map(s => (s[0] === 'wrong' ? 'Wrong ' : '') + s[1]).join('\n');
  for (const t of has) if (!all.includes(t)) no('backup check', name + ' must say: ' + t);
  for (const t of hasNot) if (all.includes(t)) no('backup check', name + ' must not say: ' + t);
  if (all.includes(STOP) && !says[0][1].includes(STOP)) no('backup check', name + ' must begin with the warning');
}

const covered = new Set([...CONTROLS.flatMap(c => c.rows.flatMap(r => r.covers ?? [])), ...MC_ROWS, ...DECIDED_NOT_BUILT, ...PLANNED]);
const HOLD = { 'knob-bank': 1, 'fader-bank': 2, patch: 3, para: 4, fx: 5, seq: 6, arp: 7, 'note-repeat': 8, scale: 9, chord: 10, globe: 11 }, NAME = { 'fader-bank': 'FADER BANK' };
const rows = (await readFile(here + '../instrument/cases/rows.txt', 'utf8')).split('\n').map(r => r.trim()).filter(r => r && !r.startsWith('#'));
const spread = t => { const list = []; let last = null; for (const m of t.matchAll(/([kf])(\d)|-/g)) if (m[1]) { const n = (m[1] === 'f' ? 7 : -1) + +m[2]; if (last !== null && n > last + 1 && !/k\d-k\d-k/.test(t)) for (let i = last + 1; i < n; i++) list.push(i); list.push(n); last = n; } return list; };
const answered = row => {
  if (covered.has(row)) return true;
  const [what, where] = row.replace(/:[sm]$/, '').split('@'), side = row.endsWith(':m') ? 1 : 0;
  const low = LOW_SAYS[NAME[where] ?? where?.toUpperCase().replace('-', ' ')];
  if (where === 'fader-bank-+-drum-key') return !!LOW_SAYS['FADER BANK'];
  if (where && !(where in HOLD)) return false;
  const map = facts.pages[where ? HOLD[where] : 0].map[side], list = spread(what);
  if (/^low-/.test(what) || /low-(octave|a)/.test(what)) { if (!low) return false; }
  else if (!list.length) return false;
  return list.every(i => map[i] || facts.pages[0].map[side][i]);
};
for (const row of rows) if (!answered(row)) no('controls.html', 'row of the control table without a text: ' + row);
for (const row of PLANNED) if (CONTROLS.some(c => c.rows.some(r => r.covers?.includes(row)))) no('controls.html', 'told as working and as planned: ' + row);
for (const row of LEAVING) if (rows.includes(row)) no('controls.html', 'said to leave the control table, but it is there: ' + row);
for (const row of covered) if (!rows.includes(row) && !LEAVING.includes(row)) no('controls.html', 'text for a row the control table no longer has: ' + row);

const size = async f => (await stat(out + '/' + f)).size, LIMIT = { 'index.html': 32e3, 'controls.html': 90e3, 'style.css': 20e3, 'app.js': 24e3, 'inter-tight.woff2': 60e3, 'ready.png': 16e3, 'live.wasm': 800e3 };
for (const [f, most] of Object.entries(LIMIT)) { if (!files.includes(f)) no(f, 'missing'); else if (await size(f) > most) no(f, await size(f) + ' bytes, at most ' + most); }
let first = 0;
for (const f of ['index.html', 'style.css', 'app.js', 'inter-tight.woff2', 'ready.png']) if (files.includes(f)) first += await size(f);
console.log(html.length, 'pages,', rows.length, 'control rows, first visit', Math.round(first / 1024), 'KB before compression');
for (const w of wrong) console.log('WRONG', w);
if (wrong.length) process.exit(1);

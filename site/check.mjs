import { readFile, readdir, stat } from 'node:fs/promises';
import { createHash } from 'node:crypto';
import { CONTROLS, MC_ROWS, DECIDED_NOT_BUILT, PLANNED, LEAVING, LOW_SAYS } from './content/controls.mjs';
import { DEMOS } from './content/demos.mjs';
import { PLAIN, stateOf } from './content/faults.mjs';
import { HOLD, changedRows, proofOf, rowsOfKnob, spread } from './marks.mjs';
import { faultsOf } from './proofs/sheet.mjs';

const [out, live] = process.argv.slice(2), here = new URL('.', import.meta.url).pathname, wrong = [];
const no = (where, what) => wrong.push(where + ': ' + what);
const facts = JSON.parse(await readFile(live + '/facts.json', 'utf8')), files = await readdir(out), html = files.filter(f => f.endsWith('.html')), text = {};
for (const f of html) text[f] = await readFile(out + '/' + f, 'utf8');
const ids = Object.fromEntries(html.map(f => [f, [...text[f].matchAll(/\sid="([^"]+)"/g)].map(m => m[1])]));

const VOID = new Set(['meta', 'link', 'img', 'input', 'br', 'hr', 'rect', 'circle', 'track']);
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
  for (const m of page.matchAll(/(?:src|href|poster)="([^"]+)"/g)) {
    const to = m[1];
    if (/^https:\/\/github\.com\/AnEntrypoint\/SMK-420|^https:\/\/jvitkauskas\.github\.io\/m-apps\/|^https:\/\/(www\.m-vave\.com\/download$|yms-file-store\.oss-cn-hongkong\.aliyuncs\.com\/software\/firmware\/SMK-37Elite\/)/.test(to)) { if (/ src="/.test(m[0])) no(f, 'loads from elsewhere: ' + to); continue; }
    if (/^[a-z]+:/.test(to)) { no(f, 'link to an unlisted place: ' + to); continue; }
    const [path, hash] = to.split('#'), name = path === './' ? 'index.html' : path || f;
    if (path === 'proofs/') continue;
    if (path.startsWith('firmware/') || path.startsWith('screens/') || path.startsWith('films/')) { if (!await stat(out + '/' + path).catch(() => null)) no(f, 'broken link ' + to); continue; }
    if (!files.includes(name)) no(f, 'broken link ' + to);
    else if (hash && !ids[name]?.includes(hash)) no(f, 'no such place ' + to);
  }
  const words = page.replace(/<[^>]*>/g, ' ');
  for (const word of [/\bsafe(ly)?\b/i, /\bunleash|\bseamless|\bpowerful|\bultimate|\bstunning|\brevolution|\bnext.level|\bgame.chang|\beffortless|\belevate/i, /undefined|NaN|\[object/, /[\u{1F300}-\u{1FAFF}]/u]) if (word.test(words)) no(f, 'must not say ' + words.match(word)[0]);
  if (/lanmower@|@gmail|\/home\/|192\.168\./.test(page)) no(f, 'private text');
}
const audit = await readFile(here + '../ANALYSIS.md', 'utf8'), signed = /^Signed: [0-9a-f]{64}$/m.test(audit);
for (const k of facts.kits.flatMap(k => [k, ...k.more])) for (const d of k.drums) if (/clap|snap/i.test(d)) no('sound.html', k.name + ' has a clap: ' + d);
const clap = facts.drums.findIndex(d => /clap|snap/i.test(d));
for (const d of DEMOS) if (clap >= 0 && [...d.events, ...(d.before ?? [])].some(([, what, key, v]) => what === 2 && key === clap && v)) no('demos', d.id + ' strikes a clap');
const offer = JSON.parse(await readFile(here + 'packages/packages.json', 'utf8'));
for (const f of files) if (/\.(fwsc|fwpk|ufw|bin)$/.test(f)) no(f, 'a package outside firmware/');
const offered = (await readdir(out + '/firmware')).filter(f => /\.(fwsc|fwpk|ufw|bin)$/.test(f)).sort();
if (offered.join() !== offer.packages.map(p => p.file).sort().join()) no('firmware', 'holds ' + offered.join() + ', not exactly the named packages');
for (const p of offer.packages) {
  const sum = createHash('sha256').update(await readFile(out + '/firmware/' + p.file)).digest('hex');
  if (sum !== p.sha256) no(p.file, 'its SHA-256 is ' + sum);
  if (!text['install.html'].includes(p.sha256)) no('install.html', 'does not show the SHA-256 of ' + p.file);
}
if (!signed) for (const f of ['index.html', 'install.html']) if (!/No independent auditor has signed/.test(text[f])) no(f, 'must say that no independent auditor has signed');
for (const f of ['index.html', 'install.html']) if (!/not proven/i.test(text[f])) no(f, 'must say what is not proven');
if (!/Going back from our firmware to V016 has not been shown to work yet/.test(text['rescue.html'])) no('rescue.html', 'must say that the way back is not proven');
const start = audit.match(/^\| A38 \|.*\|\s*([^|]*?)\s*\|$/m);
if (!start || stateOf(start[1]) !== 'closed') for (const f of html) if (f !== 'state.html' && /(while|when) switching on|KNOB BANK (and|\+|with) (SEQ )?REC/i.test(text[f].replace(/<[^>]*>/g, ' ')) && !/(never been|none of these has been recorded as) tried on a keyboard/i.test(text[f])) no(f, 'names a button at switch-on without saying that it was not tried on a keyboard');
for (const m of audit.split('## Ways to fail')[0].matchAll(/^\| (A\d+) \|/gm)) if (!PLAIN[m[1]]) console.log('WANTED a plain sentence in faults.mjs for', m[1]);

const { judge, SIZE, RECORD, MARK } = await import('./look/backup.mjs');
const made = (record, mark, { size = SIZE, zero = 0, differs = 0, elsewhere = 0 } = {}) => { const b = new Uint8Array(size).fill(255), put = (at, t) => { for (let i = 0; i < 7; i++) b[at + i] = t.charCodeAt(i); b[at + 7] = zero; }; if (record) put(RECORD, 'trimdat'); if (mark) put(MARK, 'usrdata'); if (differs) b[0xC1100] = differs; if (elsewhere) b[0xC2060] = elsewhere; return { name: 'made', size, bytes: async () => b }; };
const SAME = 'Both files hold the same calibration.', ELSE = 'differ outside the calibration, first at 0xC2060', STOP = 'Do not start V016 on this keyboard.', NONE = 'no calibration. Do not throw away';
for (const [name, given, has, hasNot] of [
  ['whole', [made(1, 1), made(1, 1)], [SAME], ['Wrong', STOP, NONE]],
  ['two that differ outside the calibration', [made(1, 1, { elsewhere: 7 }), made(1, 1)], [SAME, ELSE], [STOP, NONE]],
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
const NAME = { 'fader-bank': 'FADER BANK' };
const rows = (await readFile(here + '../instrument/cases/rows.txt', 'utf8')).split('\n').map(r => r.trim()).filter(r => r && !r.startsWith('#'));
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

const sheet = JSON.parse(await readFile(out + '/proofs/proofs.json', 'utf8')), history = JSON.parse(await readFile(out + '/proofs/history.json', 'utf8')), served = await readFile(out + '/proofs/index.html', 'utf8');
for (const w of faultsOf(sheet)) no('proofs.json', w);
if (sheet.instrument !== 'SMK-420' || !/not on a keyboard/.test(sheet.note ?? '') || !/not a package to install/.test(sheet.note ?? '')) no('proofs.json', 'must name the SMK-420 and say that it was played in the emulator and is nothing to install');
if (!history.runs.some(r => r.run === sheet.run)) no('history.json', 'does not have the run of the sheet that is shown');
if (/lanmower@|@gmail|\/home\/|192\.168\./.test(JSON.stringify(sheet) + served)) no('proofs', 'private text');
const known = new Set((await readdir(here + '../instrument/cases')).filter(f => f.endsWith('.case')).length ? (await Promise.all((await readdir(here + '../instrument/cases')).filter(f => f.endsWith('.case')).map(f => readFile(here + '../instrument/cases/' + f, 'utf8')))).join('\n').match(/^case \S+/gm).map(l => l.slice(5)) : []);
for (const c of CONTROLS) for (const r of c.rows) {
  if (!r.by && !r.covers?.length) no('controls.html', c.id + ', ' + r.how + ': neither a row of the table nor a case behind it');
  for (const name of [...r.by ?? [], ...r.late ?? []]) if (!known.has(name)) no('controls.html', c.id + ', ' + r.how + ': no such case ' + name);
  if (r.by && !r.by.length) console.log('WANTED a case for', c.id + ', ' + r.how);
}
for (const low of Object.values(LOW_SAYS)) for (const name of low.late ?? []) if (!known.has(name)) no('controls.html', 'low keys: no such case ' + name);
const table = await readFile(here + '../instrument/cases/map.tsv', 'utf8');
for (const [page, map] of facts.pages.entries()) map.map[0].forEach((id, i) => { if (id && !(page > 11 && i > 7) && !rowsOfKnob(table, page, i).length) no('controls.html', 'knob ' + (i + 1) + ' of page ' + page + ' has no row of the table behind it'); });

for (const [page, i, row] of [[8, 3, 'k1-k3-k6@note-repeat'], [0, 11, 'f4'], [10, 6, 'low-octave,-k3-k7-k8@chord'], [11, 7, 'k8,-low-a@globe']]) if (!rowsOfKnob(table, page, i).includes(row)) no('marks', 'knob ' + (i + 1) + ' of page ' + page + ' must find ' + row);
if (rowsOfKnob(table, 8, 1).includes('k1-k3-k6@note-repeat')) no('marks', 'K2 with NOTE REPEAT is not in the row of K1 and K3 to K6');
const good = () => ({ functions: rows.flatMap(row => (row.endsWith(':s') ? 'SK' : row.endsWith(':m') ? 'MA' : 'SKMA').split('').map(s => ({ id: row + '/' + s, state: 'unknown', played: true, checks: [{ name: 'one', result: 'passed', fault: 'none' }] }))) });
const planted = (name, change, row, setup, want, changed) => { const made = good(); change(made.functions.find(f => f.id === row + '/' + (setup === 'mc' ? 'M' : 'S')), made); if (proofOf(made, changed).row(row, setup) !== want) no('marks', name + ': the mark must ' + (want ? 'be gone' : 'be there')); };
planted('all right', () => {}, 'k5', undefined, true);
planted('one wrong', f => { f.state = 'wrong'; }, 'k5', undefined, false);
planted('a failed check under a right state', f => { f.checks[0].result = 'failed'; }, 'k5', undefined, false);
planted('switched off', f => { f.off = true; }, 'k5', undefined, false);
planted('not played alone, right with a KO', f => { f.played = false; }, 'k5', undefined, true);
planted('never played', (f, made) => { for (const x of made.functions) x.played = false; }, 'k5', undefined, false);
planted('missing from the sheet', (f, made) => { made.functions = []; }, 'k5', undefined, false);
planted('only the MC-420 wrong', (f, made) => { made.functions.find(x => x.id === 'k5/M').state = 'wrong'; }, 'k5', undefined, true);
planted('the MC-420 wrong, read for the MC-420', f => { f.state = 'wrong'; }, 'k5', 'mc', false);
const other = table.replace('RESONANCE\t0-100 %', 'RESONANCE\t0-50 %');
if (other === table) no('marks', 'the planted change of the table found no place');
planted('its rule changed since', () => {}, 'k5', undefined, false, changedRows(other, table));
planted('another rule changed since', () => {}, 'k1', undefined, true, changedRows(other, table));
if (proofOf(good()).text({ by: [] }) || proofOf(good()).text({ by: ['none such'] }) || !proofOf(good()).text({ by: ['one'] })) no('marks', 'a case that was not played must keep the mark');

const told = text['controls.html'], bad = proofOf(sheet);
for (const c of CONTROLS) for (const r of c.rows) if (r.setup !== 'mc' && !bad.text(r)) {
  const part = told.slice(told.indexOf('<h2 id="' + c.id + '"')), at = part.indexOf('<dt>' + r.how.replace(/</g, '&lt;').replace(/>/g, '&gt;') + '</dt>');
  if (at < 0 || !/^<dt>[^]*?<\/dt><dd><strong class="mark">/.test(part.slice(at, at + 400))) no('controls.html', c.id + ', ' + r.how + ': not played right, but without a mark');
}

const size = async f => (await stat(out + '/' + f)).size, LIMIT = { 'index.html': 32e3, 'controls.html': 90e3, 'style.css': 20e3, 'app.js': 24e3, 'inter-tight.woff2': 60e3, 'ready.png': 16e3, 'live.wasm': 900e3 };
for (const [f, most] of Object.entries(LIMIT)) { if (!files.includes(f)) no(f, 'missing'); else if (await size(f) > most) no(f, await size(f) + ' bytes, at most ' + most); }
let first = 0;
for (const f of ['index.html', 'style.css', 'app.js', 'inter-tight.woff2', 'ready.png']) if (files.includes(f)) first += await size(f);
console.log(html.length, 'pages,', rows.length, 'control rows, first visit', Math.round(first / 1024), 'KB before compression');
for (const w of wrong) console.log('WRONG', w);
if (wrong.length) process.exit(1);

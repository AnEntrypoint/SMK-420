import { readFile, writeFile, mkdir, cp, readdir, stat } from 'node:fs/promises';
import { createHash } from 'node:crypto';
import { execFileSync } from 'node:child_process';
import { CONTROLS, FAMILIES, JOB_SAYS, JOB_LATER, LOW_SAYS, LOW_PLAIN } from './content/controls.mjs';
import { DEMOS } from './content/demos.mjs';
import { rescue } from './content/rescue.mjs';
import { productOf, Package } from '../web/fm1pkg.js';
import { pages, sheet } from './content/pages.mjs';
import { fileNames } from './content/films.mjs';
import { shots } from './content/screens.mjs';
import { stateOf } from './content/faults.mjs';
import { changedRows, proofOf, rowsOfKnob, rowsOfLowKeys } from './marks.mjs';
import { faultsOf, judge } from './proofs/sheet.mjs';

const [live, out, proofs] = process.argv.slice(2), here = new URL('.', import.meta.url).pathname, root = here + '../', repo = 'https://github.com/AnEntrypoint/SMK-420';
const facts = JSON.parse(await readFile(live + '/facts.json', 'utf8')), read = path => readFile(path, 'utf8'), git = (...a) => execFileSync('git', ['-C', root, ...a], { encoding: 'utf8' }).trim();
const esc = s => String(s).replace(/&/g, '&amp;').replace(/</g, '&lt;').replace(/>/g, '&gt;').replace(/"/g, '&quot;');
const commit = git('rev-parse', 'HEAD'), date = git('show', '-s', '--format=%cs', 'HEAD');
await mkdir(out, { recursive: true });

const proofText = await read(proofs + '/proofs.json'), played = JSON.parse(proofText), torn = faultsOf(played);
if (torn.length) throw new Error('the proof sheet: ' + torn.slice(0, 5).join('; '));
const table = await read(root + 'instrument/cases/map.tsv'), tableRows = (await read(root + 'instrument/cases/rows.txt')).split('\n').filter(Boolean);
const proof = proofOf(played, changedRows(git('show', played.commit + ':instrument/cases/map.tsv'), table));
const tally = ['Alone', 'With a KO', 'With an MC-420', 'With both'].map(group => { const all = played.functions.filter(f => f.group === group), states = all.map(f => judge(f).state), wrong = states.filter(s => s === 'wrong').length, right = all.filter((f, i) => f.played && states[i] !== 'wrong').length; return { group, all: all.length, right, wrong, unknown: all.length - right - wrong, proven: states.filter(s => s === 'proven').length }; });

const audit = await read(root + 'ANALYSIS.md');
const faults = [...audit.split('## Ways to fail')[0].matchAll(/^\| (A\d+) \|.*\|\s*([^|]*?)\s*\|$/gm)].map(m => ({ id: m[1], state: m[2] }));
const load = [...audit.matchAll(/(\w+) itself \(firmware run \d+[^:]*: usual playing (\d+) us, 4 drums (\d+), 12 drums (?:\d+ to )?(\d+), with the (\d+) moves (\d+), [^;]*; none missed/g)].pop();
const loadCommit = load && audit.match(new RegExp(load[1] + ' \\(([0-9a-f]{7})\\)'))?.[1];
const cases = (await read(root + 'instrument/cases/AGENTS.md')).match(/The (\d+) cases that run without an MC-420 were played on the package built from ([0-9a-f]{7}): (\d+) right, (\d+) wrong\. The other (\d+) wait/)?.slice(1);
if (!load || !loadCommit) console.log('WANTED the load of the current build in ANALYSIS.md, in the words build.mjs looks for');
const kinds = faults.map(f => stateOf(f.state)), count = k => kinds.filter(x => x === k).length;
const analysis = {
  signed: /^Signed: [0-9a-f]{64}$/m.test(audit), faults, count: faults.length - count('was no fault'), closed: count('closed'), changed: count('changed, not yet shown to work'), open: kinds.filter(k => k.startsWith('open') || k === 'not closed').length,
  load: loadCommit && { at: loadCommit, moves: +load[5], sets: [['Usual playing', +load[2]], ['Every note, with 4 drums', +load[3]], ['Every note, with 12 drums', +load[4]], [`The same with loops and ${load[5]} knob movements`, +load[6]]] }, heavy: load && Math.round(+load[6] / 7.25), at: loadCommit, cases,
};

const valueOf = j => {
  if (j.id === 'FAMILY') return FAMILIES.join(', ');
  if (j.id === 'START') return 'Any sixteenth';
  if (j.id === 'SET') return '1 to ' + j.places;
  if (j.names.length && j.names.length <= 6) return j.names.join(', ');
  if (/^(PHASER|GATE_PUMP|SUB_NOISE)$/.test(j.id)) return '0 in the middle, ' + j.most + ' at both ends';
  if (/FILTER$/.test(j.id)) return 'Down to ' + j.least + ' Hz, open in the middle, up to ' + j.most.replace('k', ' k') + 'Hz';
  if (j.least === j.most) return '';
  const least = /\ds$/.test(j.most) && /^[\d.]+$/.test(j.least) ? j.least + ' ms' : j.least;
  return least + ' to ' + j.most;
};
const KNOB = i => i < 8 ? 'K' + (i + 1) : 'FADER' + (i - 7), KEYS = ['C', 'C#', 'D', 'D#', 'E', 'F', 'F#', 'G', 'G#', 'A', 'A#', 'B'];
const fill = (s, late = []) => s.replace('{coming}', proof.allCases(late) ? '' : COMING).replace('{drums}', facts.drums.map(d => d.toLowerCase()).join('; ')).replace('{kit}', facts.kit).replace('{undo}', facts.undo).replace('{erase}', facts.eraseMs / 1000).replace('{rates}', facts.rates.join(', ')).replace('{notes}', 'Notes at once: ' + ['BASS', 'LEAD', 'STAB', 'PAD'].map((n, i) => n + ' ' + facts.notesOf[i]).join(', ') + '.');
const say = id => { if (!JOB_SAYS[id]) throw new Error('no text for ' + id); return JOB_SAYS[id]; };
const lowNames = { PATCH: LOW_PLAIN.PATCH, PARA: facts.inside, FX: facts.fx, SCALE: KEYS, CHORD: facts.chords, GLOBE: LOW_PLAIN.GLOBE, 'FADER BANK': facts.drums };
const PAGE_NAME = { 2: 'FADER BANK', 3: 'PATCH', 4: 'PARA', 5: 'FX', 9: 'SCALE', 10: 'CHORD', 11: 'GLOBE' };
const lowOf = p => { const name = PAGE_NAME[p], later = LOW_SAYS[name].later ?? []; return lowNames[name].map((n, i) => later.includes(i) ? `<i>${esc(n.toLowerCase())}</i>` : esc(name === 'SCALE' ? n : n.toLowerCase())); };

const COMING = '<strong class="mark">Coming.</strong> ';
const row = ({ how, says, setup, state, by, covers, late }) => `<div class="row${setup ? ' only-' + setup : ''}"><dt>${esc(how)}</dt><dd>${state !== 'later' && proof.text({ by, covers, setup }) ? '' : state === 'later' || setup === 'mc' ? '<strong class="mark">Not there yet.</strong> ' : COMING}${fill(says, late)}</dd></div>`;
const holds = JSON.parse(await read(live + '/holds.json')), HOLD_OF = ['', 0, 1, 12, 13, 14, 15, 6, 7, 8, 9, 10];
const markOf = (page, i, id) => page === 12 && !(facts.ownWorks >> i & 1) ? '<strong class="mark">Not there yet.</strong> ' : proof.allRows(rowsOfKnob(table, page, i)) ? '' : COMING;
const lowMark = page => { const rows = rowsOfLowKeys(tableRows, page), late = rows.filter(r => !proof.row(r)); return !late.length ? '' : late.length === rows.length ? COMING : `<strong class="mark">Coming:</strong> ${late.map(r => r.split('@')[0].replace('highest-c', 'the highest key').replace(/^low-/, '').replace('c..a', 'C to A').replace('white-keys', 'the white keys').replace('black-keys', 'the black keys').replace(/^(k\d.*low-)?([a-g]#?)$/, (m, k, n) => n.toUpperCase()).replace('octave', 'the low keys').replace(/^the low keys,.*/, 'the low keys')).join(', ')}. `; };
const jobRow = (i, id, side, page = 0) => {
  const j = facts.jobs[id];
  const shown = side ? '' : holds[HOLD_OF[page]]?.dials[i][1] ?? '', start = !shown || shown === '0' || /^(FAR_|FAMILY$|SET$|TEMPO$)/.test(j.id) || /FILTER$/.test(j.id) ? '' : /\ds$/.test(j.most) && /^[\d.]+$/.test(shown) ? shown + ' ms' : shown.replace(/^(\d+\/\d+)\.$/, '$1 dotted');
  return `<div class="row${side === undefined ? '' : side ? ' only-mc' : ' not-mc'}"><dt>${KNOB(i)}: ${esc(j.name)}</dt><dd>${side ? proof.allRows(rowsOfKnob(table, page, i, 'm'), 'mc') ? '' : '<strong class="mark">Not there yet.</strong> ' : page > 11 && !proof.allRows(rowsOfKnob(table, page, i)) && (page === 13 || facts.ownWorks >> i & 1) ? '' : markOf(page, i, j.id)}${say(j.id)}${JOB_LATER[j.id] ? ` <strong class="mark">Not there yet.</strong> ${JOB_LATER[j.id]}` : ''} <span>${esc(valueOf(j))}${start ? '. At switch-on: ' + esc(start) : ''}${start.endsWith('.') ? '' : '.'}</span></dd></div>`;
};
const bankJobs = facts.bankJobs, bankMark = [...Array(12).keys()].every(i => proof.allRows(rowsOfKnob(table, 4, i))) ? '' : COMING;
const bankTables = facts.banks.map((list, f) => `<h3>${FAMILIES[f]}</h3><div style="overflow-x:auto" tabindex="0" role="region" aria-label="PARA in the sounds of ${FAMILIES[f]}"><table style="min-width:64rem"><thead><tr><th>Sound</th>${[...Array(12).keys()].map(i => `<th>${KNOB(i)}</th>`).join('')}</tr></thead><tbody>${list.map((jobs, p) => facts.sounds[f][p] ? `<tr><th scope="row">${esc(facts.sounds[f][p])}</th>${jobs.map(j => `<td>${esc(facts.jobs[j].name)}</td>`).join('')}</tr>` : '').join('')}</tbody></table></div>`).join('');
const bankSays = `<h4>What they do</h4><dl>${bankJobs.map(id => { const j = facts.jobs[id]; return `<div class="row"><dt>${esc(j.name)}</dt><dd>${say(j.id)} <span>${esc(valueOf(j))}.</span></dd></div>`; }).join('')}</dl>`;
const knobRows = page => facts.pages[page].map[0].map((id, i) => { const far = facts.pages[page].map[1][i]; return (id ? jobRow(i, id, far && far !== id ? 0 : undefined, page) : '') + (far && far !== id ? jobRow(i, far, 1, page) : ''); }).join('');

const parts = {};
for (const c of CONTROLS) {
  let html = `<h2 id="${c.id}">${c.name}</h2><dl>${c.rows.map(row).join('')}</dl>`;
  if (c.page) {
    const title = c.plain || c.name;
    html += `<h3>Hold ${title} and turn</h3><p>${c.holds}</p><img class="glass" src="hold-${HOLD_OF[c.page]}.png" width="240" height="240" loading="lazy" alt="The screen while ${title} is held.">${c.banks ? `<p>${bankMark}<a href="sound.html#inside">Which control sits where in each sound</a>.</p>` + bankSays : `<dl>${knobRows(c.page)}</dl>`}`;
    const low = LOW_SAYS[title];
    if (low) html += `<h3>Hold ${title} and press a low key</h3><p>${lowMark(c.page)}${fill(low.says, low.late)}</p><dl class="low">${lowOf(c.page).map((n, i) => `<div class="row"><dt>${KEYS[i]}</dt><dd>${n.startsWith('<i>') ? n + ' (not there yet)' : n}</dd></div>`).join('')}</dl>`;
  }
  if (c.also) html += `<h3>${c.also.title}</h3><p>${markOf(c.also.page, 0) && COMING}${c.also.says}</p><dl>${facts.pages[c.also.page].map[0].slice(0, 8).map((id, i) => jobRow(i, id, undefined, c.also.page)).join('')}</dl>`;
  parts[c.id] = html;
}
for (let i = 0; i < 12; i++) {
  const list = [];
  for (let p = 1; p < facts.pages.length; p++) { if (p === 4) { list.push(`<div class="row"><dt>With PARA held</dt><dd>${bankMark}<a href="controls.html#para">Its own control in each sound</a>, with its name on the screen.</dd></div>`); continue; } const id = facts.pages[p].map[0][i]; if (id) { const holder = CONTROLS.find(c => c.page === p), after = CONTROLS.find(c => c.also?.page === p && i < 8); if (holder || after) list.push(`<div class="row"><dt>${after ? after.also.how : 'With ' + holder.name + ' held'}</dt><dd>${markOf(p, i, facts.jobs[id].id)}<a href="controls.html#${(holder ?? after).id}">${esc(facts.jobs[id].name)}</a>. ${say(facts.jobs[id].id)}</dd></div>`); } }
  const id = facts.pages[0].map[0][i], far = facts.pages[0].map[1][i];
  parts[(i < 8 ? 'k' : 'f') + (i < 8 ? i + 1 : i - 7)] = `<h2 id="${(i < 8 ? 'k' : 'f') + (i < 8 ? i + 1 : i - 7)}">${KNOB(i)}</h2><dl>${jobRow(i, id, far !== id ? 0 : undefined).replace(/<dt>[^<]*<\/dt>/, `<dt>${i < 8 ? 'Turn' : 'Move'}: ${esc(facts.jobs[id].name)}</dt>`)}${far !== id ? jobRow(i, far, 1) : ''}${list.join('')}</dl>`;
}
const lateNames = CONTROLS.flatMap(c => c.rows.filter(r => !r.setup && !proof.text(r)).map(r => c.name + ' ' + r.how)).length;
const order = ['screen', 'k1', 'k2', 'k3', 'k4', 'k5', 'k6', 'k7', 'k8', 'f1', 'f2', 'f3', 'f4', ...CONTROLS.map(c => c.id).filter(id => id !== 'screen')];
const partsHtml = order.map(id => `<section class="part">${parts[id]}</section>`).join('\n');

const build = createHash('sha256');
for (const f of (await readdir(here + 'look')).sort()) build.update(await readFile(here + 'look/' + f));
for (const f of ['live.wasm', 'facts.json', 'ready.png']) build.update(await readFile(live + '/' + f));
for (const f of (await readdir(here + 'content')).sort()) build.update(await readFile(here + 'content/' + f));
build.update(audit);
build.update(proofText);
const id = build.digest('hex').slice(0, 12);

const font = process.env.FONT;
if (font) await cp(font, out + '/inter-tight.woff2');
await cp(root + 'assets/fonts/OFL.txt', out + '/inter-tight-license.txt').catch(() => {});
for (const f of ['style.css', 'app.js', 'worklet.js', 'backup.mjs', 'install.js', 'films.js']) await cp(here + 'look/' + f, out + '/' + f);
for (const f of ['live.wasm', 'ready.png']) await cp(live + '/' + f, out + '/' + f);
const kb = async f => Math.round((await stat(out + '/' + f)).size / 1024);
const sizes = { 'live.wasm': await kb('live.wasm') };

const offer = JSON.parse(await read(here + 'packages/packages.json'));
await mkdir(out + '/firmware/LICENSES', { recursive: true });
for (const p of offer.packages) {
  const bytes = await readFile(here + 'packages/' + p.file), sum = createHash('sha256').update(bytes).digest('hex');
  if (sum !== p.sha256 || bytes.length !== p.size || productOf(bytes) !== offer.product) throw new Error('site/packages/' + p.file + ' is not the package packages.json names: ' + bytes.length + ' bytes, ' + sum);
  new Package(bytes);
  await writeFile(out + '/firmware/' + p.file, bytes);
}
await writeFile(out + '/firmware/SHA256SUMS', offer.packages.map(p => p.sha256 + '  ' + p.file + '\n').join(''));
for (const f of ['LICENSE', 'LICENSING.md']) await cp(root + f, out + '/firmware/' + f);
await cp(root + 'LICENSES', out + '/firmware/LICENSES', { recursive: true });
await mkdir(out + '/lib/install', { recursive: true });
for (const f of ['fm1pkg.js', 'fm1ota.js', 'install/transfer.js', 'install/keepalive.js', 'install/progress.js']) await cp(root + 'web/' + f, out + '/lib/' + f);
const screens = shots(await read(here + 'screens/captions.txt')), pictures = (await readdir(here + 'screens')).filter(f => f.endsWith('.png'));
if (screens.map(s => s.file).sort().join() !== pictures.sort().join()) throw new Error('site/screens: the pictures and captions.txt do not name the same files');
await mkdir(out + '/screens', { recursive: true });
for (const s of screens) {
  const bytes = await readFile(here + 'screens/' + s.file);
  if (bytes.readUInt32BE(16) !== 240 || bytes.readUInt32BE(20) !== (s.played ? 340 : 240)) throw new Error('site/screens/' + s.file + ' is not the size its source draws');
  await writeFile(out + '/screens/' + s.file, bytes);
}
const reel = process.env.FILMS || root + 'films';
await mkdir(out + '/films', { recursive: true });
for (const f of fileNames) await cp(reel + '/' + f, out + '/films/' + f);
const changes = git('log', '-12', '--format=%h%x09%cs%x09%s', '--', 'instrument/controls', 'instrument/sound', 'instrument/screen', 'firmware').split('\n').map(l => { const [h, d, text] = l.split('\t'); return { id: h, date: d, text: text.replace(/ ?\[skip ci\]/, '') }; });

const brief = Object.fromEntries(facts.jobs.filter(j => j.brief && j.name.length > 6 && j.brief !== j.name).map(j => [j.name, j.brief]));
const start = holds[''], tapes = JSON.parse(await read(here + 'recordings/list.json'));
for (const p of tapes.pieces) await cp(here + 'recordings/' + p.file + '.mp3', out + '/' + p.file + '.mp3');
for (const f of (await readdir(live)).filter(f => /^hold(s\.json|-\d+\.png)$/.test(f))) await cp(live + '/' + f, out + '/' + f);
const context = { bankTables, bankMark, proof, played, tally, brief, start, tapes, facts, demos: DEMOS, esc, repo, commit, date, analysis, changes, partsHtml, install: offer, screens, kb: f => sizes[f] };
const all = pages(context), nav = all.filter(p => p.nav);
const shell = (p, body, print = false) => `<!doctype html>
<html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1"><title>${esc(p.title)}</title><meta name="description" content="${esc(p.description)}"><meta name="theme-color" media="(prefers-color-scheme: light)" content="#ffffff"><meta name="theme-color" media="(prefers-color-scheme: dark)" content="#0d0e11"><meta http-equiv="Content-Security-Policy" content="default-src 'self'; script-src 'self' 'wasm-unsafe-eval'; ${p.installer ? 'worker-src blob:; ' : ''}style-src 'self' 'unsafe-inline'; img-src 'self' data:; object-src 'none'; base-uri 'none'; form-action 'none'">${print ? '<link rel="stylesheet" href="sheet.css">' : `<link rel="stylesheet" href="style.css"><link rel="preload" href="inter-tight.woff2" as="font" type="font/woff2" crossorigin>`}<link rel="icon" href="icon.svg" type="image/svg+xml"></head>
<body>${body}</body></html>
`;
const frame = p => shell(p, `<a class="skip" href="#main">To the text</a>
<header class="top"><div class="wide"><a class="name" href="./"${p.path === 'index.html' ? ' aria-current="page"' : ''}>SMK-420</a><nav aria-label="Pages"><ul>${nav.map(n => `<li><a href="${n.path}"${n.path === p.path ? ' aria-current="page"' : ''}>${n.nav}</a></li>`).join('')}</ul></nav>${p.installer ? '' : '<form class="find" role="search" action="controls.html"><label for="find" hidden>Search</label><input id="find" type="search" placeholder="Search" autocomplete="off" aria-label="Search the manual"><ol id="found" hidden></ol></form>'}</div></header>
<main id="main" class="wide">${p.body}</main>
<footer><div class="wide"><a href="source.html">Source and credits</a><a href="sheet.html">One printed page</a><a href="${repo}">GitHub</a><span>Not connected with M-VAVE.</span></div></footer>${p.installer ? '<script type="module" src="install.js"></script>' : '<script src="app.js" defer></script>' + (p.films ? '<script src="films.js" defer></script>' : '')}`);
for (const p of all) await writeFile(out + '/' + p.path, frame(p));
await mkdir(out + '/proofs', { recursive: true });
const proofPage = await read(here + 'proofs/index.html');
if (proofPage.split('<main>').length !== 2) throw new Error('the proof page has no single place for the way back');
await writeFile(out + '/proofs/index.html', proofPage.replace('<style>', () => '<link rel="icon" href="../icon.svg">\n<style>').replace('<main>', () => '<main>\n<p><a href="../state.html">SMK-420, what works</a></p>'));
await cp(here + 'proofs/sheet.mjs', out + '/proofs/sheet.mjs');
for (const f of ['proofs.json', 'history.json']) await cp(proofs + '/' + f, out + '/proofs/' + f);
await writeFile(out + '/404.html', frame({ path: '404.html', title: 'Not found', description: 'This page does not exist.', body: '<h1>This page does not exist</h1><p>Use the search above, or go to the <a href="./">start</a>.</p>' }));
await cp(here + 'look/sheet.css', out + '/sheet.css');
await cp(here + 'look/icon.svg', out + '/icon.svg');
await writeFile(out + '/sheet.html', shell({ title: 'SMK-420, all controls on one page', description: 'All controls on one page, A4, for printing.' }, `<p class="screen-only"><a href="controls.html">Back to the controls</a>. Print this page on A4 or Letter, across.</p><main>${sheet({ facts, valueOf: j => esc(valueOf(j)).replace(/ to /, '…'), commit, date, lowOf, late: lateNames })}</main>`, true));

const strip = h => h.replace(/<[^>]*>/g, ' ').replace(/&lt;/g, '<').replace(/&gt;/g, '>').replace(/&quot;/g, '"').replace(/&amp;/g, '&').replace(/\s+/g, ' ').trim();
const index = [];
const ALSO = { loop: 'record first start', echo: 'delay throw dub', dub: 'dub loop hear listen', undo: 'back mistake delete', mute: 'stop silence', drop: 'filter build', store: 'save keep load memory preset', keep: 'forgot capture last', ko: 'ep-133 ep-40 midi' };
for (const d of DEMOS) index.push([d.title, d.short, 'play.html#' + ({ store: 'store', dub: 'dub', echo: 'dub', drop: 'drop', ko: 'ko' }[d.id] || 'first'), ALSO[d.id]]);
index.push(['Go back to V016', 'Back up, the way back, what not to do, what you see.', 'rescue.html', 'restore return factory original stock flash backup calibration reset brick dead']);
index.push(['Screens', 'Every screen of the newest build as a picture.', 'screens.html', 'display picture words rest power on']);
index.push(['Install', 'Install an unproven build, and what is not proven.', 'install.html', 'download flash firmware update pro elite mke package sha']);
index.push(['Stuck note: all notes off', 'Hold < and press SEQ PLAY.', 'controls.html#back', 'hangs panic hanging']);
index.push(['Every function and its proof', 'What was played, right, wrong or not known.', 'proofs/', 'test coverage status']);
index.push(['Tempo', 'Tap GLOBE four times, or hold GLOBE and turn K3.', 'controls.html#globe', 'bpm speed tap']);
for (const c of CONTROLS) index.push([strip(c.name), strip(fill(c.rows[0].how + ': ' + c.rows[0].says)), 'controls.html#' + c.id, '']);
for (const id of bankJobs) index.push([facts.jobs[id].name, 'Hold PARA; the sound decides which knob it is. ' + say(facts.jobs[id].id), 'controls.html#para', 'inside of the sound bank']);
for (const c of CONTROLS) if (c.page && !c.banks) facts.pages[c.page].map[0].forEach((j, i) => { if (j) index.push([facts.jobs[j].name, 'Hold ' + strip(c.name) + ', turn ' + KNOB(i) + '. ' + say(facts.jobs[j].id), 'controls.html#' + c.id, '']); });
for (const c of CONTROLS) if (c.also) facts.pages[c.also.page].map[0].slice(0, 8).forEach((j, i) => index.push([facts.jobs[j].name, strip(c.also.how) + ', turn ' + KNOB(i) + '. ' + say(facts.jobs[j].id), 'controls.html#' + c.id, c.also.title]));
facts.pages[0].map[0].forEach((j, i) => index.push([facts.jobs[j].name, KNOB(i) + '. ' + say(facts.jobs[j].id), 'controls.html#' + (i < 8 ? 'k' + (i + 1) : 'f' + (i - 7)), '']));
facts.fx.forEach((n, i) => index.push([n, 'Hold FX, hold low ' + KEYS[i] + '.', 'controls.html#fx', { 0: 'reverb', 2: 'delay echo', 5: 'bass', 9: 'gate stutter', 11: 'brake' }[i] || '']));
for (const p of all) for (const m of p.body.matchAll(/<(?:h[23]|tr) id="([^"]+)"[^>]*>(?:<th[^>]*>)?(.*?)<\/(?:h[23]|th)>(?:<td>(.*?)<\/td>)?/g)) if (p.path !== 'controls.html') index.push([strip(m[2]), strip(m[3] || '') || p.title, p.path + '#' + m[1], '']);
const nth = ['', ', pressed twice', ', pressed three times', ', pressed four times'];
facts.sounds.forEach((list, f) => list.forEach((n, p) => { if (n) [n, ...facts.moreSounds[f][p]].forEach((name, t) => index.push([name, FAMILIES[f] + ', ' + ['BASS', 'LEAD', 'STAB', 'PAD'][Math.floor(p / 4)] + ' sound, pad ' + (p + 1) + nth[t] + '. Hear it.', 'sound.html#sounds', ''])); }));
facts.kits.forEach((k, p) => { if (k.name) [k, ...k.more].forEach((m, t) => index.push([m.name, 'Drum kit, pad ' + (p + 1) + nth[t] + '. Hear it.', 'sound.html#drums', ''])); });
await writeFile(out + '/search.json', JSON.stringify(index));
await writeFile(out + '/parts.json', JSON.stringify(Object.fromEntries(Object.entries(parts).map(([k, v]) => [k, v.replace(/ id="[^"]*"|<img class="glass"[^>]*>/g, '')]))));
await writeFile(out + '/demos.json', JSON.stringify(DEMOS.map(({ id, short, says, events, before }) => ({ id, short, says, events, before }))));
const kept = (await readdir(out)).filter(f => f !== 'sw.js' && f !== 'proofs' && !['firmware', 'lib', 'screens', 'films', 'films.js', 'install.html', 'install.js'].includes(f) && !f.endsWith('.mp3') && f !== '404.html' && f !== 'index.html');
await writeFile(out + '/sw.js', (await read(here + 'look/sw.js')).replace('%BUILD%', id + '-' + commit.slice(0, 7)).replace('%FILES%', JSON.stringify(['./', 'proofs/', 'proofs/sheet.mjs', 'proofs/proofs.json', 'proofs/history.json', ...kept])));
console.log(all.length + 2, 'pages,', kept.length + 1, 'files for offline');

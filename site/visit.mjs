import { createServer } from 'node:http';
import { readFile, writeFile, mkdtemp } from 'node:fs/promises';
import { spawn } from 'node:child_process';
import { tmpdir } from 'node:os';
import { SIZE, RECORD, MARK } from './look/backup.mjs';

const [out, shots] = process.argv.slice(2), wrong = [], KIND = { html: 'text/html', css: 'text/css', js: 'text/javascript', mjs: 'text/javascript', json: 'application/json', svg: 'image/svg+xml', png: 'image/png', woff2: 'font/woff2', wasm: 'application/wasm' };
const must = (name, right, got) => { console.log(right ? 'ok  ' : 'FAIL', name, right ? '' : JSON.stringify(got)); if (!right) wrong.push(name); };
const server = createServer(async (q, r) => { const path = q.url.split(/[?#]/)[0].replace(/\/$/, '/index.html'); try { const body = await readFile(out + path); r.writeHead(200, { 'content-type': KIND[path.split('.').pop()] ?? 'text/plain' }); r.end(body); } catch { r.writeHead(404); r.end(); } }).listen(0, '127.0.0.1');
await new Promise(go => server.once('listening', go));
const home = 'http://127.0.0.1:' + server.address().port + '/', dir = await mkdtemp(tmpdir() + '/visit-');
const chrome = spawn(process.env.CHROME || 'google-chrome', ['--headless=new', '--no-sandbox', '--remote-debugging-port=0', '--autoplay-policy=no-user-gesture-required', '--user-data-dir=' + dir + '/profile', 'about:blank'], { stdio: ['ignore', 'ignore', 'pipe'] });
const port = await new Promise((go, no) => { let said = ''; chrome.stderr.on('data', d => { said += d; const m = said.match(/ws:\/\/127\.0\.0\.1:(\d+)\//); if (m) go(m[1]); }); chrome.once('exit', () => no(new Error('no browser: ' + said))); });
const target = (await (await fetch('http://127.0.0.1:' + port + '/json')).json()).find(t => t.type === 'page');
const socket = new WebSocket(target.webSocketDebuggerUrl), waits = new Map(), errors = [];
let next = 0, loaded = null;
await new Promise(go => { socket.onopen = go; });
socket.onmessage = ({ data }) => {
  const m = JSON.parse(data);
  if (m.id) { const w = waits.get(m.id); waits.delete(m.id); m.error ? w.no(new Error(m.error.message)) : w.go(m.result); }
  if (m.method === 'Runtime.exceptionThrown') errors.push(m.params.exceptionDetails.exception?.description ?? m.params.exceptionDetails.text);
  if (m.method === 'Log.entryAdded' && m.params.entry.level === 'error') errors.push(m.params.entry.text + ' ' + (m.params.entry.url ?? ''));
  if (m.method === 'Page.loadEventFired') loaded?.();
};
const send = (method, params = {}) => new Promise((go, no) => { waits.set(++next, { go, no }); socket.send(JSON.stringify({ id: next, method, params })); });
const run = async expression => { const r = await send('Runtime.evaluate', { expression, awaitPromise: true, returnByValue: true, userGesture: true }); if (r.exceptionDetails) throw new Error(r.exceptionDetails.exception?.description ?? r.exceptionDetails.text); return r.result.value; };
const open = async path => { const done = new Promise(go => { loaded = go; }); await send('Page.navigate', { url: home + path }); await done; };
const size = (width, height) => send('Emulation.setDeviceMetricsOverride', { width, height, deviceScaleFactor: 1, mobile: width < 700 });
const picture = async name => writeFile(shots + '/' + name + '.png', Buffer.from((await send('Page.captureScreenshot')).data, 'base64'));
const until = async (expression, ms) => { for (const end = Date.now() + ms; Date.now() < end;) { if (await run(expression)) return true; await new Promise(go => setTimeout(go, 100)); } return false; };
for (const d of ['Page', 'Runtime', 'Log', 'DOM']) await send(d + '.enable');

const made = async (name, record, mark) => { const b = Buffer.alloc(SIZE, 255); if (record) b.write('trimdat\0', RECORD); if (mark) b.write('usrdata\0', MARK); await writeFile(dir + '/' + name, b); return dir + '/' + name; };
await size(1280, 800);
await open('rescue.html');
if (await run("!!document.querySelector('input[type=file]')")) {
  const choose = async files => { await run("document.querySelector('#backup-result').textContent = ''"); const { root } = await send('DOM.getDocument'), { nodeId } = await send('DOM.querySelector', { nodeId: root.nodeId, selector: 'input[type=file]' }); await send('DOM.setFileInputFiles', { nodeId, files }); await until("document.querySelector('#backup-result').children.length > 0", 8000); return run("[...document.querySelectorAll('#backup-result li')].map(l => l.textContent)"); };
  const good = await choose([await made('one.bin', 1, 1), await made('two.bin', 1, 1)]);
  must('the page says that two whole files hold the same calibration', good.includes('Right: Both files hold the same calibration.') && !good.some(t => t.startsWith('Wrong')), good);
  const bad = await choose([await made('three.bin', 1, 0), await made('four.bin', 1, 0)]);
  must('the page begins with the warning when the end mark is missing', bad[0]?.startsWith('Do not start V016 on this keyboard.'), bad);
} else must('the backup page is held back', await run("document.body.innerText.includes('This page is being checked')"));

const files = ['index.html', 'play.html', 'controls.html', 'sound.html', 'rescue.html', 'install.html', 'connect.html', 'state.html', 'source.html'];
for (const width of [360, 375, 768, 900, 1060, 1280]) { await size(width, 800); for (const f of files) { await open(f); const got = await run('[document.documentElement.scrollWidth, document.documentElement.clientWidth]'); if (got[0] > got[1]) must(f + ' at ' + width + ' does not scroll sideways', false, got); } }
must('no page scrolls sideways at six widths', !wrong.some(w => w.includes('sideways')));

await size(375, 740);
await open('index.html');
const small = await run("[...document.querySelectorAll('.panel button, .panel [role=slider], .go, .first a, .first button, nav a, #find')].map(e => [e.className || e.id || e.textContent, e.dataset.i, Math.round(e.getBoundingClientRect().width), Math.round(e.getBoundingClientRect().height)]).filter(x => x[2] < 43 || x[3] < 43)");
must('everything to touch is at least 43 pixels on a 375 pixel phone', !small.length, small);
const wide = await run("[...document.querySelectorAll('.k .n')].filter(e => { const r = document.createRange(); r.selectNodeContents(e); return r.getBoundingClientRect().width > e.parentElement.getBoundingClientRect().width; }).map(e => e.textContent)");
must('no knob name on the phone runs into the next', !wide.length, wide);
await picture('phone');
await run("document.querySelector('[data-show=loop]').click()");
must('the shown loop starts', await until("document.querySelector('#stage').classList.contains('on')", 15000), await run("document.querySelector('#caption').textContent"));
must('the button beside the text says Stop', await run("document.querySelector('[data-power]').textContent === 'Stop'"));
must('the pad turns green on the page', await until("(getComputedStyle(document.querySelector('.p')).getPropertyValue('--l').split(' ').map(Number)[1] ?? 0) > 100 && document.querySelector('.p').classList.contains('lit')", 15000));
must('a lit button says so', await until("document.querySelector('.b[data-i=\"16\"]').getAttribute('aria-label') === 'SEQ PLAY, lit'", 5000));
await run("document.querySelector('.b[data-i=\"9\"]').click()");
must('a click alone works a button', await until("document.querySelector('.b[data-i=\"9\"]').getAttribute('aria-label') === 'CHORD, lit'", 5000));
await picture('phone-plays');
must('the pad says in words that it plays', await run("document.querySelector('.p').getAttribute('aria-label') === 'Pad 1, plays' && getComputedStyle(document.querySelector('.p'), '::after').content === '\"plays\"'"));
must('the large copy of the screen shows the same', await run("(() => { const [a, b] = ['#glass', '#large canvas'].map(s => document.querySelector(s).toDataURL()); return a === b; })()"));
must('the screen is drawn', await run("(() => { const d = document.querySelector('#glass').getContext('2d').getImageData(0, 0, 240, 240).data; let lit = 0; for (let i = 0; i < d.length; i += 4) lit += d[i] + d[i + 1] + d[i + 2] > 60; return lit > 500; })()"));
await size(1280, 800);
await open('controls.html');
must('every mark for what is missing can be read', await run("document.documentElement.dataset.setup = 'mc', [...document.querySelectorAll('.part .mark')].length > 5 && [...document.querySelectorAll('.part .mark')].every(m => m.textContent.includes('Not there yet') && m.getBoundingClientRect().width > 40)"));
const strike = async (key, code) => { for (const type of ['rawKeyDown', 'keyUp']) await send('Input.dispatchKeyEvent', { type, key, code: key, windowsVirtualKeyCode: code }); };
await send('Page.bringToFront');
await run("document.querySelector('.b[data-i=\"13\"]').focus()");
await strike('Tab', 9);
await strike('Enter', 13);
must('FX renames K1 on the silent panel', await until("document.querySelector('.k .n').textContent === 'TAIL' && document.querySelector('.b[data-i=\"14\"]').getAttribute('aria-pressed') === 'true'", 5000));
const cut = await run("[...document.querySelectorAll('.panel .b, .k .n, .k .v')].filter(e => e.scrollWidth > e.clientWidth + 1).map(e => e.textContent)");
must('no name on the panel is cut', !cut.length, cut);
const ring = "(() => { const e = document.activeElement, s = getComputedStyle(e); return e.matches(':focus-visible') && s.outlineStyle === 'solid' && parseFloat(s.outlineWidth) >= 3; })()";
must('the focus stays to be seen on a control in use', await run(ring));
await picture('laptop-fx');
await open('sound.html');
must('every recording is there', await run("(async () => { const all = [...document.querySelectorAll('audio')]; return all.length > 0 && (await Promise.all(all.map(a => fetch(a.src, { method: 'HEAD' })))).every(r => r.ok); })()"));
await open('index.html');
await picture('laptop');
await run("document.querySelector('[data-show=dub]').click()");
await until("document.querySelector('#caption').textContent.startsWith('Now you')", 40000);
must('the dub loop ends with two green pads', await run("[...document.querySelectorAll('.p.lit')].filter(p => { const c = getComputedStyle(p).getPropertyValue('--l').split(' ').map(Number); return c[1] > c[0]; }).length === 2"), await run("document.querySelector('#caption').textContent"));
await picture('laptop-dub');
await open('index.html');
await run("(async () => { const f = document.querySelector('#find'); f.focus(); f.value = 'undo'; f.dispatchEvent(new Event('input')); })()");
must('search finds undo', await until("[...document.querySelectorAll('#found a')].some(a => /undo/i.test(a.textContent))", 5000));
must('all pages are kept for use without a connection', await (async () => {
  await open('index.html');
  if (!await until("navigator.serviceWorker.controller !== null", 15000)) return false;
  return run("(async () => { const names = await caches.keys(); const c = await caches.open(names.find(n => n.startsWith('smk420-manual-'))); const all = ['./', 'controls.html', 'live.wasm', 'app.js', 'hold-14.png', 'sheet.html']; return (await Promise.all(all.map(f => c.match(f)))).every(Boolean); })()");
})());
must('no error on any page', !errors.length, errors);
chrome.kill();
server.close();
process.exit(wrong.length ? 1 : 0);

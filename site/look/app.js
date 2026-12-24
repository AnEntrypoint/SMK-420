const root = document.documentElement, $ = (s, from = document) => from.querySelector(s), $$ = (s, from = document) => [...from.querySelectorAll(s)];
const base = new URL('.', document.currentScript.src).href, stage = $('#stage'), says = $('#says'), caption = $('#caption'), HOLDS = new Set([0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15]);
const fetched = {}, get = name => fetched[name] ??= fetch(base + name).then(r => { if (!r.ok) throw new Error(name); return r.json(); });
let sound = null, starting = null, latched = new Set(), glass = null, chosen = null;

const at = (a, i) => $(`.panel [data-a="${a}"][data-i="${i}"]`);
const act = (a, i, v) => sound && sound.node.port.postMessage({ act: [a, i, v] });

const memory = { get(key) { try { return sessionStorage.getItem(key); } catch { return null; } }, set(key, value) { try { sessionStorage.setItem(key, value); } catch { return; } } };
const setup = memory.get('setup') || 'alone';
root.dataset.setup = setup;
for (const input of $$('input[name=setup]')) {
  input.checked = input.value === setup;
  input.addEventListener('change', () => { root.dataset.setup = input.value; memory.set('setup', input.value); for (const other of $$('input[name=setup]')) other.checked = other.value === input.value; });
}

const dock = $('#dock'), dockName = $('#dock-name');
if (dockName) dockName.addEventListener('click', () => dockName.setAttribute('aria-expanded', dock.classList.toggle('open')));
const brief = stage ? JSON.parse(stage.dataset.brief) : {}, narrow = matchMedia('(max-width: 1040px)');

async function explain(part) {
  if (!says || !part || chosen === part) return;
  chosen = part;
  $$('.chosen').forEach(e => e.classList.remove('chosen'));
  $$(`.panel [data-c="${part}"]`).slice(0, ['pads', 'low-keys', 'upper-keys'].includes(part) ? 0 : 2).forEach(e => e.classList.add('chosen'));
  try { says.innerHTML = (await get('parts.json'))[part]; } catch { says.innerHTML = '<p>This text could not be loaded. The connection may be down.</p>'; }
  dockName.textContent = $('h2', says)?.textContent ?? 'No text';
  dock.classList.add('has');
  if (!sound) { dock.classList.add('open'); dockName.setAttribute('aria-expanded', 'true'); }
}

if (narrow.matches) $$('.k .n').forEach(n => { n.textContent = brief[n.textContent] || n.textContent; });
const CALLED = new Map($$('.panel .b').map(b => [b, b.getAttribute('aria-label') || b.textContent])), name = (b, light) => { const all = CALLED.get(b) + light; if (b.getAttribute('aria-label') !== all) b.setAttribute('aria-label', all); };
const LOOP = ['', 'opens', 'records', 'plays', 'muted'], KEY = $$('.panel [data-a="2"]').map(k => k.getAttribute('aria-label'));
function paint({ dots, lights, dials, keys, lines, values, loops, did, ended }) {
  if (did) { mark(did[0], did[1], did[2]); return; }
  if (ended) { document.dispatchEvent(new CustomEvent('script-ended')); return; }
  if (dots && glass) {
    const from = new Uint16Array(dots), image = glass.image, to = image.data;
    for (let i = 0; i < from.length; i++) { const c = from[i]; to[4 * i] = (c >> 11) * 255 / 31; to[4 * i + 1] = (c >> 5 & 63) * 255 / 63; to[4 * i + 2] = (c & 31) * 255 / 31; to[4 * i + 3] = 255; }
    for (const pen of glass.pens) pen.putImageData(image, 0, 0);
  }
  if (loops) $$('.p').forEach((pad, i) => {
    const next = !loops[i] && lights[3 * i] > 1 && !lights[3 * i + 1] && !lights[3 * i + 2], word = next ? 'next' : LOOP[loops[i]];
    if ((pad.dataset.loop || '') === word) return;
    pad.dataset.loop = word;
    pad.setAttribute('aria-label', `Pad ${i + 1}, ${next ? 'empty, SEQ REC takes it next' : word || 'empty'}`);
  });
  if (lights) $$('.p').forEach((pad, i) => {
    const rgb = [0, 1, 2].map(c => lights[3 * i + c]), most = Math.max(...rgb), lit = most > 1;
    pad.classList.toggle('lit', lit && most > 14);
    if (lit) pad.style.setProperty('--l', rgb.map(c => Math.round(Math.min(255, 255 * Math.pow(c / 48, .5)))).join(' ')); else pad.style.removeProperty('--l');
  });
  if (lights) $$('.panel .b').forEach(b => { const lit = lights[48 + +b.dataset.i]; b.classList.toggle('faint', lit === 1); b.classList.toggle('bright', lit === 2); name(b, lit === 2 ? ', lit' : lit === 1 ? ', dim' : ''); });
  dials.forEach(([name, value], i) => {
    const s = i < 8 ? at(3, i) : at(4, i - 8), box = s.parentElement;
    box.firstElementChild.textContent = (narrow.matches && brief[name]) || name || (i < 8 ? 'K' + (i + 1) : 'FADER' + (i - 7));
    box.lastElementChild.textContent = name ? value : '';
    if (i < 8 && !s.matches('.dragged')) { s.style.setProperty('--v', values[i] / 16383); s.setAttribute('aria-valuenow', Math.round(values[i] / 163.83)); }
    s.setAttribute('aria-label', (i < 8 ? 'K' + (i + 1) : 'FADER' + (i - 7)) + (name ? ', ' + name : ''));
    s.setAttribute('aria-valuetext', name ? value : 'does nothing here');
  });
  keys.forEach((name, i) => { const key = at(2, i); key.firstElementChild.textContent = name.length > 3 ? name.replace(/^(REPEAT|THROW) /, '') : name; key.setAttribute('aria-label', KEY[i] + (name ? ', ' + name : '')); });
  $('.screen').setAttribute('aria-label', 'Screen: ' + lines.filter(Boolean).join(', '));
}

let shownHold = '';
async function still(button) {
  const holds = await get('holds.json');
  if (sound) return;
  shownHold = holds[button] ? String(button) : '';
  paint(holds[shownHold]);
  for (const e of $$('#still, #large img')) e.src = base + (shownHold ? 'hold-' + shownHold + '.png' : 'ready.png');
  $$('.panel .b').forEach(b => { const held = shownHold !== '' && b.dataset.i === shownHold; b.classList.toggle('held', held); b.setAttribute('aria-pressed', held); });
}

function mark(a, i, v) {
  const e = a === 5 ? at(5, 0) : at(a, i);
  if (!e) return;
  if (a <= 2) e.classList.toggle('down', !!v);
  if (a === 0) hold(e, !!v);
  if (a === 2 && v) follow(e);
}

function follow(key) {
  const keys = key.parentElement;
  if (keys.scrollWidth <= keys.clientWidth) return;
  const x = key.offsetLeft;
  if (x < keys.scrollLeft || x + key.offsetWidth > keys.scrollLeft + keys.clientWidth) keys.scrollLeft = Math.max(0, x - 40);
}

function on() {
  if (sound) { sound.context.resume(); return Promise.resolve(sound); }
  return starting ??= (async () => {
    const context = new AudioContext({ sampleRate: 44100, latencyHint: 'interactive' });
    context.resume();
    const [code] = await Promise.all([fetch(base + 'live.wasm').then(r => { if (!r.ok) throw new Error('live.wasm'); return r.arrayBuffer(); }), context.audioWorklet.addModule(base + 'worklet.js')]);
    const node = new AudioWorkletNode(context, 'smk37', { numberOfInputs: 0, outputChannelCount: [2], processorOptions: { code } });
    node.port.onmessage = ({ data }) => paint(data);
    node.connect(context.destination);
    sound = { context, node };
    if (stage) {
      const pens = $$('#glass, #large canvas').map(c => c.getContext('2d'));
      glass = { pens, image: pens[0].createImageData(240, 240) };
      for (const e of [stage, $('#large')]) e?.classList.add('on');
    }
    $$('[data-power]').forEach(b => { b.setAttribute('aria-pressed', 'true'); b.textContent = 'Switch off'; });
    return sound;
  })().catch(error => { starting = null; tell('The sound could not start: ' + error.message + '.'); throw error; });
}

function off() {
  if (!sound) return;
  sound.node.port.postMessage({ off: true });
  sound.context.close();
  sound = null;
  starting = null;
  letAll();
  for (const e of [stage, $('#large')]) e?.classList.remove('on');
  $$('.p').forEach((p, i) => { p.classList.remove('lit'); p.style.removeProperty('--l'); delete p.dataset.loop; p.setAttribute('aria-label', 'Pad ' + (i + 1)); });
  if (stage) still('').catch(() => {});
  $$('.panel .b').forEach(b => { b.classList.remove('faint', 'bright'); name(b, ''); });
  $$('[data-power]').forEach(b => { b.setAttribute('aria-pressed', 'false'); b.textContent = 'Switch on'; });
}

function hold(e, down) { e.classList.toggle('held', down); e.setAttribute('aria-pressed', down); }
function tell(text) { if (caption) caption.textContent = text; }
function letAll() { for (const i of latched) { act(0, i, 0); at(0, i).classList.remove('down'); } latched.clear(); $$('.panel .down').forEach(e => e.classList.remove('down')); $$('.panel .held').forEach(e => hold(e, false)); }

let timers = [], showing = null, shown = '';
function endShow() { timers.forEach(clearTimeout); timers = []; showing = null; $$('[data-show]').forEach(b => b.removeAttribute('aria-pressed')); if (sound) $$('[data-power]').forEach(b => { b.textContent = 'Switch off'; }); }
function stopShow() { endShow(); sound?.node.port.postMessage({ stop: true, fresh: true }); letAll(); tell('Stopped. The panel is on: play it.'); }
async function show(id) {
  if (showing === id) { stopShow(); return; }
  endShow();
  tell('Loading the sound.');
  const wait = on(), demos = await get('demos.json'), demo = demos.find(d => d.id === id);
  const { node } = await wait;
  letAll();
  showing = id;
  shown = demo.short;
  $$(`[data-show="${id}"]`).forEach(b => b.setAttribute('aria-pressed', 'true'));
  $$('[data-power]').forEach(b => { b.textContent = 'Stop'; });
  node.port.postMessage({ fresh: true, before: demo.before, events: demo.events, script: id });
  for (const [t, text] of demo.says) timers.push(setTimeout(() => tell(text), t));
  if (stage) { const top = stage.getBoundingClientRect().top; if (top < 0 || top > innerHeight * .5) stage.scrollIntoView({ block: 'start', behavior: matchMedia('(prefers-reduced-motion: reduce)').matches ? 'auto' : 'smooth' }); }
}
document.addEventListener('script-ended', () => { if (showing) { endShow(); tell('Now you. ' + shown); } });

document.addEventListener('click', event => {
  const button = event.target.closest('button');
  if (!button) return;
  if (button.dataset.show) show(button.dataset.show).catch(() => {});
  if ('power' in button.dataset) { if (showing) stopShow(); else if (sound) { endShow(); off(); tell('Off.'); } else { tell('Loading the sound.'); on().then(() => tell('On. Press an empty pad, play, press it again.')).catch(() => {}); } }
  if (button.dataset.hear) hear(button).catch(() => {});
});

const RIM_ON_THREE = new Set([2, 5]);
let phrase = [];
async function hear(button) {
  const [kind, a, b] = button.dataset.hear.split(' ').map((x, i) => i ? +x : x);
  const { node } = await on(), say = data => node.port.postMessage(data);
  phrase.forEach(clearTimeout);
  phrase = [];
  endShow();
  say({ fresh: true });
  const later = (t, what, which, value) => phrase.push(setTimeout(() => say({ act: [what, which, value] }), t));
  $$('[data-hear]').forEach(x => x.removeAttribute('aria-pressed'));
  button.setAttribute('aria-pressed', 'true');
  let end = 3200;
  if (kind === 'kit') {
    say({ kit: a });
    for (let i = 0; i < 8; i++) { if (i % 2 === 0) { later(i * 230, 2, 0, 112); later(i * 230 + 90, 2, 0, 0); } else { later(i * 230, 2, i % 4 === 3 ? 10 : 6, 90); later(i * 230 + 60, 2, i % 4 === 3 ? 10 : 6, 0); } if (i === 4 && RIM_ON_THREE.has(a)) { later(i * 230, 2, 1, 104); later(i * 230 + 90, 2, 1, 0); } }
  } else {
    say({ sound: [a, b] });
    const notes = a === 0 ? [[0, 12, 200], [260, 12, 200], [520, 24, 200], [780, 12, 400], [1300, 15, 700]] : a === 1 ? [[0, 24, 180], [220, 27, 180], [440, 31, 180], [660, 36, 500], [1300, 31, 700]] : a === 2 ? [[0, 24, 160], [0, 27, 160], [0, 31, 160], [900, 24, 160], [900, 27, 160], [900, 31, 160]] : [[0, 24, 2600], [0, 27, 2600], [0, 31, 2600]];
    for (const [t, key, ms] of notes) { later(t + 60, 2, key, 104); later(t + 60 + ms, 2, key, 0); }
    if (a === 3) end = 5200;
  }
  phrase.push(setTimeout(() => button.removeAttribute('aria-pressed'), end));
}

if (stage) {
  const drags = new Map();
  const move = (s, by) => {
    const a = +s.dataset.a, i = +s.dataset.i, value = Math.max(0, Math.min(1, +s.style.getPropertyValue('--v') + by));
    if (a === 3) act(3, i, Math.round(by * 16383)); else if (a === 4) act(4, i, Math.round(value * 1023)); else act(a, 0, Math.round(value * 16383));
    s.style.setProperty('--v', value);
    s.setAttribute('aria-valuenow', Math.round(value * 100));
  };
  const press = (e, v) => { if (!sound) { if (v && e.dataset.a === '0') still(e.dataset.i === shownHold ? '' : e.dataset.i).catch(() => {}); return; } act(+e.dataset.a, +e.dataset.i, v); e.classList.toggle('down', !!v); };
  stage.addEventListener('pointerdown', event => {
    const e = event.target.closest('[data-c]');
    if (!e) return;
    explain(e.dataset.c);
    if (!e.dataset.a) return;
    const a = +e.dataset.a, i = +e.dataset.i;
    if (event.pointerType !== 'touch' || a !== 2 || !scrolls(e)) event.preventDefault();
    e.focus({ preventScroll: true });
    if (sound) sound.context.resume();
    for (const d of drags.values()) d.shared = true;
    drags.set(event.pointerId, { e, a, i, y: event.clientY, x: event.clientX, since: performance.now(), was: a === 0 && latched.has(i) });
    try { e.setPointerCapture(event.pointerId); } catch { return; }
    if (a <= 2 && !(a === 0 && latched.has(i))) press(e, a === 0 ? 1 : 104);
  });
  const scrolls = e => e.parentElement.scrollWidth > e.parentElement.clientWidth;
  stage.addEventListener('pointermove', event => {
    const d = drags.get(event.pointerId);
    if (!d || d.a < 3) return;
    const by = ((d.y - event.clientY) + (d.a === 3 ? event.clientX - d.x : 0)) / (d.a === 3 ? 180 : d.e.clientHeight);
    d.y = event.clientY;
    d.x = event.clientX;
    if (by) move(d.e, by);
  });
  const release = event => {
    const d = drags.get(event.pointerId);
    if (!d) return;
    drags.delete(event.pointerId);
    if (d.a === 5) { d.e.style.setProperty('--v', .5); act(5, 0, 8192); }
    if (d.a > 2) return;
    if (sound && d.a === 0 && HOLDS.has(d.i) && event.type === 'pointerup') {
      const long = performance.now() - d.since >= 350;
      if (d.was) { latched.delete(d.i); hold(d.e, false); }
      else if (long && !d.shared) { latched.add(d.i); hold(d.e, true); tell(d.e.textContent + ' is held. Press it again to let go.'); return; }
    }
    press(d.e, 0);
  };
  stage.addEventListener('pointerup', release);
  stage.addEventListener('pointercancel', release);
  stage.addEventListener('click', event => {
    const e = event.target.closest('button[data-c]');
    if (!e || event.detail) return;
    explain(e.dataset.c);
    if (e.dataset.a) { press(e, e.dataset.a === '0' ? 1 : 104); setTimeout(() => press(e, 0), 120); }
  });
  stage.addEventListener('contextmenu', event => event.preventDefault());
  const pressed = new Set();
  stage.addEventListener('keydown', event => {
    const e = event.target.closest('[data-c]');
    if (!e) return;
    if (e.getAttribute('role') === 'slider') {
      const by = { ArrowUp: .02, ArrowRight: .02, ArrowDown: -.02, ArrowLeft: -.02, PageUp: .1, PageDown: -.1 }[event.key];
      if (by) { event.preventDefault(); explain(e.dataset.c); move(e, by); }
      return;
    }
    if (event.key !== 'Enter' && event.key !== ' ') return;
    event.preventDefault();
    explain(e.dataset.c);
    if (event.repeat || !e.dataset.a) return;
    const i = +e.dataset.i;
    if (sound && e.dataset.a === '0' && event.shiftKey) {
      if (latched.has(i)) { latched.delete(i); press(e, 0); hold(e, false); } else { latched.add(i); press(e, 1); hold(e, true); tell(e.textContent + ' is held. Shift and Enter again to let go.'); }
      return;
    }
    pressed.add(e);
    press(e, e.dataset.a === '0' ? 1 : 104);
  });
  stage.addEventListener('keyup', event => { for (const e of pressed) if (event.key === 'Enter' || event.key === ' ') { press(e, 0); pressed.delete(e); } });
  if (location.hash.startsWith('#show-')) document.querySelector(`[data-show="${CSS.escape(location.hash.slice(6))}"]`)?.focus();
}

const field = $('#find');
if (field) {
  const list = $('#found'), plain = s => s.toLowerCase().normalize('NFD').replace(/[\u0300-\u036f]/g, '');
  const search = async () => {
    const words = plain(field.value).split(/\s+/).filter(Boolean);
    if (!words.length) { list.hidden = true; return; }
    let index;
    try { index = await get('search.json'); } catch { list.innerHTML = '<li><p>Search needs one connection to load. Try again.</p></li>'; list.hidden = false; return; }
    const found = index.map(([title, text, url, more]) => {
      const t = plain(title), all = t + ' ' + plain(text) + ' ' + plain(more || '');
      return { title, text, url, score: words.every(w => all.includes(w)) ? words.reduce((n, w) => n + (t.split(/\W+/).includes(w) ? 6 : t.includes(w) ? 3 : plain(more || '').includes(w) ? 2 : 1), 0) : 0 };
    }).filter(r => r.score).sort((a, b) => b.score - a.score).slice(0, 8);
    list.replaceChildren(...(found.length ? found : [{ title: '', text: 'Nothing found. Try the name of a button, or a word like echo, tempo, undo.' }]).map(r => {
      const li = document.createElement('li'), to = document.createElement(r.url ? 'a' : 'p'), b = document.createElement('b');
      if (r.url) to.href = base + r.url;
      b.textContent = r.title;
      to.append(b, r.text);
      li.append(to);
      return li;
    }));
    list.hidden = false;
  };
  field.addEventListener('input', search);
  field.addEventListener('focus', () => { get('search.json').catch(() => {}); if (field.value) search(); });
  field.form.addEventListener('submit', event => { event.preventDefault(); $('a', list)?.click(); });
  document.addEventListener('click', event => { if (!event.target.closest('.find')) list.hidden = true; });
  document.addEventListener('keydown', event => { if (event.key === 'Escape') { list.hidden = true; } if (event.key === '/' && !/INPUT|TEXTAREA/.test(document.activeElement.tagName)) { event.preventDefault(); field.focus(); } });
}

const backup = $('#backup');
if (backup) backup.addEventListener('change', async () => {
  const result = $('#backup-result'), WORD = { right: 'Right: ', wrong: 'Wrong: ', stop: '' };
  try {
    const { judge } = await import(base + 'backup.mjs');
    const says = await judge([...backup.files].map(f => ({ name: f.name, size: f.size, bytes: async () => new Uint8Array(await f.arrayBuffer()) })));
    result.replaceChildren(...says.map(([kind, text]) => { const li = document.createElement('li'); li.className = kind; li.textContent = WORD[kind] + text; return li; }));
  } catch { result.textContent = 'The files could not be read. Nothing was checked.'; }
});

if ('serviceWorker' in navigator && (location.protocol === 'https:' || location.hostname === '127.0.0.1')) {
  if (navigator.serviceWorker.controller) navigator.serviceWorker.addEventListener('controllerchange', () => { if (!sound && !backup?.files.length) location.reload(); });
  addEventListener('load', () => navigator.serviceWorker.register(base + 'sw.js', { updateViaCache: 'none' }).catch(() => {}));
}

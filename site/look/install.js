import { productOf, logicalImage, Package } from './lib/fm1pkg.js';
import { melodeeLoader } from './lib/fm1ota.js';
import { SteadyUpdater } from './lib/install/transfer.js';
import { hold } from './lib/install/keepalive.js';
import { describeDevice, progressModel, afterFailure } from './lib/install/progress.js';

const $ = id => document.getElementById(id);
const app = $('install-app'), { product, stock, packages, v016 } = JSON.parse($('packages').textContent);
const loader = melodeeLoader(product), PENDING = 'smk420-install-pending', CONFIRM_MS = 25000, FIRST_STEP = 0xE0000000;
const needs = [...document.querySelectorAll('.need')];
let chosen = null, image = null, access = null, device = null, running = false, epoch = 0;

class Patient extends SteadyUpdater {
  serve(link, bytes, finish, idle, progress) { return super.serve(link, bytes, finish, finish === FIRST_STEP ? CONFIRM_MS : idle, progress); }
}

const say = text => { $('status').textContent = text; };
const pending = () => { try { return localStorage.getItem(PENDING); } catch { return null; } };
const remember = sum => { try { sum ? localStorage.setItem(PENDING, sum) : localStorage.removeItem(PENDING); } catch { return; } };
const hex = async bytes => [...new Uint8Array(await crypto.subtle.digest('SHA-256', bytes))].map(b => b.toString(16).padStart(2, '0')).join('');

function render() {
  app.dataset.running = running ? 'yes' : '';
  $('install').disabled = running || !image || !device || !needs.every(n => n.checked);
  $('find').disabled = running || !image;
  for (const input of document.querySelectorAll('input[name=pkg]')) input.disabled = running;
}

async function load() {
  const mine = ++epoch;
  chosen = packages.find(p => p.id === document.querySelector('input[name=pkg]:checked').value);
  image = null; device = null; app.dataset.pkg = ''; app.dataset.device = ''; $('device').textContent = '';
  $('pkg-state').textContent = 'Fetching the package and checking it.';
  render();
  let problem = '', checked = null;
  try {
    const reply = await fetch('firmware/' + chosen.file, { cache: 'no-store' });
    if (!reply.ok) throw new Error('the server answered ' + reply.status);
    const bytes = new Uint8Array(await reply.arrayBuffer());
    if (bytes.length !== chosen.size) throw new Error('its size is ' + bytes.length + ' bytes, not ' + chosen.size);
    const sum = await hex(bytes);
    if (sum !== chosen.sha256) throw new Error('its SHA-256 is ' + sum + ', not the published one');
    if (productOf(bytes) !== product) throw new Error('it names itself ' + productOf(bytes) + ', not ' + product);
    new Package(bytes);
    checked = logicalImage(bytes);
  } catch (e) { problem = e.message; }
  if (mine !== epoch) return;
  image = checked;
  app.dataset.pkg = image ? 'ok' : 'bad';
  $('pkg-state').textContent = image ? 'Checked: size, SHA-256, package name and its inner checksums are right.' : 'Refused: ' + problem + '. Nothing can be installed from this page now. Reload it; if it stays, report it.';
  render();
}

function kindOf(id) {
  if (describeDevice(id, product).kind === 'loader') return 'loader';
  if (id.text === stock) return 'stock';
  return id.text === product ? 'ours' : null;
}

const SEEN = {
  stock: 'Found the maker\'s V016 (' + stock + '). It can be installed.',
  ours: 'Found a keyboard that answers ' + product + ': SMK-420, or Melodee, which answers the same. Stop all loops first. After you press Install, the keyboard shows UPDATE?: hold KNOB BANK and REC for one second, then let go, within 15 seconds.',
  loader: 'Found a keyboard waiting in update mode. Installing finishes the write with the chosen package.',
};

async function look(up) {
  const found = await up.find();
  if (!found) return null;
  found.link.close();
  return found.id;
}

async function find() {
  if (running || !image) return;
  running = true; device = null; app.dataset.device = ''; app.dataset.end = ''; say(''); render();
  $('device').textContent = 'Looking for the keyboard.';
  let release = null, text;
  try {
    release = await hold();
    if (!release) throw new Error('Another tab is installing. Finish it there first.');
    if (!navigator.requestMIDIAccess) throw new Error('This browser cannot reach USB MIDI. Use Chrome or Edge on a computer.');
    try { access = await navigator.requestMIDIAccess({ sysex: true }); }
    catch { throw new Error('MIDI access was not allowed. Allow it in the site settings and press Find again.'); }
    const id = await look(new Patient(access));
    if (!id) throw new Error('No keyboard answered. Check the data cable and close other programs that use MIDI.');
    const kind = kindOf(id);
    app.dataset.device = kind ?? 'refused';
    if (!kind) text = 'Refused: the device answers ' + id.text + '. This page writes only to an SMK-37 Elite with V016 (' + stock + '), to SMK-420, or to its own update mode. Nothing was sent to it.';
    else if (kind === 'loader' && pending() && pending() !== chosen.sha256) text = 'An install of the other package did not finish. Choose that package above and press Find again.';
    else { device = kind; text = SEEN[kind]; }
  } catch (e) { app.dataset.device = 'none'; text = e.message; }
  release?.();
  $('device').textContent = text;
  running = false; render();
}

const END = {
  done: 'Installed. The keyboard restarted and answers ' + product + '. Now read the calibration back and compare it with your backup, before you play.',
  safe: 'Nothing was written. The keyboard still runs what it ran before.',
  paused: 'The install stopped part way. The keyboard may wait in update mode, or in USB download mode. Do not start anything else: reconnect it, press Find and install the same package again. If it does not answer, read "If it stops" below.',
  restart: 'The write ended, but the keyboard did not report back as expected. Switch it off and on, then press Find.',
};

async function install() {
  if (running || !image || !device || !needs.every(n => n.checked)) return;
  running = true; app.dataset.end = ''; render();
  const release = await hold({ leaveText: 'An install is running.', onHidden: () => say('Come back to this tab: keep it in front until it says Installed.') });
  if (!release) { running = false; say('Another tab is installing. Finish it there first.'); render(); return; }
  const resume = device === 'loader', model = progressModel(image, resume), bar = $('progress');
  let phase = 'start', end = 'done', failure = '';
  bar.hidden = false; bar.value = 0;
  const step = (kind, n, bytes) => {
    if (kind === 'loader') phase = 'staged';
    if (kind === 'verify') { bar.value = model.verify(bytes); say('Checking and handing over the package.'); }
    else if (kind === 'write') { bar.value = model.writing(bytes); say('Writing. Keep the cable connected and the keyboard on.'); }
    else if (kind === 'loader') say('The keyboard is switching to update mode.');
    else if (kind === 'reboot') { bar.value = 99; say('The keyboard is restarting.'); }
    else if (kind === 'start') say(device === 'ours' ? 'Confirm on the keyboard now: hold KNOB BANK and REC, then let go.' : 'Asking the keyboard to take the package.');
  };
  try {
    const up = new Patient(access), id = await look(up);
    if (!id || kindOf(id) !== device) throw Object.assign(new Error('The keyboard changed since it was found. Press Find again.'), { code: 'changed' });
    remember(chosen.sha256);
    if (resume) {
      phase = 'staged';
      if (!await up.resume(image, step, product, loader)) throw Object.assign(new Error('The update did not finish.'), { code: 'stopped' });
    } else await up.install(image, product, step, loader);
  } catch (e) {
    end = afterFailure(e?.code, phase);
    failure = ' (' + (e?.message ?? e) + ')';
  }
  if (end !== 'paused') remember(null);
  release();
  running = false; device = null; app.dataset.device = ''; app.dataset.end = end; $('device').textContent = '';
  if (end === 'done') bar.value = 100;
  say(END[end] + failure);
  render();
}

for (const input of document.querySelectorAll('input[name=pkg]')) input.addEventListener('change', load);
for (const need of needs) need.addEventListener('change', render);
$('find').addEventListener('click', find);
$('install').addEventListener('click', install);
$('vendor').addEventListener('change', async () => {
  const file = $('vendor').files[0], out = $('vendor-result');
  app.dataset.vendor = '';
  if (!file) { out.textContent = ''; return; }
  const right = file.size === v016.size && await hex(await file.arrayBuffer()) === v016.sha256;
  app.dataset.vendor = right ? 'ok' : 'bad';
  out.textContent = right ? 'This is the V016 file named above.' : 'Wrong: this is not the V016 file named above. Do not use it.';
});
load();

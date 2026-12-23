export const BUTTONS = ['KNOB BANK', 'FADER BANK', '<', '>', 'OCTAVE −', 'OCTAVE +', 'ARP', 'NOTE REPEAT', 'SCALE', 'CHORD', 'GLOBE', 'BT', 'PATCH', 'PARA', 'FX', 'SEQ', 'SEQ PLAY', 'SEQ REC'];
const PART_OF = { 0: 'knob-bank', 1: 'fader-bank', 2: 'back', 3: 'out', 4: 'octave', 5: 'octave', 6: 'arp', 7: 'repeat', 8: 'scale', 9: 'chord', 10: 'globe', 11: 'bt', 12: 'patch', 13: 'para', 14: 'fx', 15: 'seq', 16: 'play', 17: 'rec' };
const NOTES = ['C', 'C sharp', 'D', 'D sharp', 'E', 'F', 'F sharp', 'G', 'G sharp', 'A', 'A sharp', 'B'];
const esc = s => s.replace(/&/g, '&amp;').replace(/</g, '&lt;').replace(/>/g, '&gt;');
const range = n => [...Array(n).keys()];
const button = b => `<button type="button" class="b" data-a="0" data-i="${b}" data-c="${PART_OF[b]}"${b === 2 ? ' aria-label="back"' : b === 3 ? ' aria-label="out"' : ''}>${esc(BUTTONS[b])}</button>`;
const slider = (kind, i, part, name, value, job, says = '') => `<div class="${kind}"><span class="n" aria-hidden="true">${job || name}</span><div role="slider" tabindex="0" aria-orientation="vertical" aria-label="${job ? name + ', ' + job : name}"${says ? ` aria-valuetext="${says}"` : ''} aria-valuemin="0" aria-valuemax="100" aria-valuenow="${value}" data-a="${kind === 'k' ? 3 : kind === 'f' ? 4 : i ? 6 : 5}" data-i="${kind === 'w' ? 0 : i}" data-c="${part}" style="--v:${value / 100}"><i></i>${kind === 'k' ? `<b aria-hidden="true">${name}</b>` : ''}</div><span class="v" aria-hidden="true">${says}</span></div>`;

function keys() {
  let white = 0, out = '';
  for (const k of range(37)) {
    const black = [1, 3, 6, 8, 10].includes(k % 12), at = black ? white - 0.31 : white;
    if (!black) white++;
    const name = NOTES[k % 12] + ' ' + (k < 12 ? 'low' : k < 24 ? 'middle' : k < 36 ? 'high' : 'top');
    out += `<button type="button" class="${black ? 'bk' : 'wk'}${k < 12 ? ' lo' : ''}" data-a="2" data-i="${k}" data-c="${k < 12 ? 'low-keys' : 'upper-keys'}" style="--x:${at.toFixed(2)}" aria-label="${name}"><span></span></button>`;
  }
  return out;
}

export function panel(still, brief, start) {
  const dial = n => start.dials[n];
  return `<div class="stage" id="stage" data-brief="${esc(JSON.stringify(brief)).replace(/"/g, '&quot;')}">
<div class="panel" role="group" aria-label="The panel of the SMK-37 Elite">
<div class="wheels">${slider('w', 0, 'pitch', 'PITCH', 50)}${slider('w', 1, 'mod', 'MOD', 0)}</div>
<button type="button" class="screen" data-c="screen" aria-label="Screen"><canvas width="240" height="240" id="glass" aria-hidden="true"></canvas><img src="${still}" width="240" height="240" alt="" id="still"></button>
<div class="banks">${range(6).map(button).join('')}</div>
<div class="knobs">${range(8).map(k => slider('k', k, 'k' + (k + 1), 'K' + (k + 1), Math.round(start.values[k] / 163.83), ...dial(k))).join('')}</div>
<div class="pads">${range(16).map(p => `<button type="button" class="p" data-a="1" data-i="${p}" data-c="pads" aria-label="Pad ${p + 1}"><span>${p + 1}</span></button>`).join('')}</div>
<div class="faders">${range(4).map(f => slider('f', f, 'f' + (f + 1), 'FADER' + (f + 1), f < 3 ? 75 : 50, ...dial(8 + f))).join('')}</div>
<div class="sets">${range(12).map(b => button(b + 6)).join('')}</div>
<div class="keys" tabindex="-1">${keys()}</div>
</div>
</div>`;
}

export function drawing() {
  const out = [], rect = (x, y, w, h, c, r = 2) => out.push(`<rect x="${x}" y="${y}" width="${w}" height="${h}" rx="${r}" class="${c}"/>`), text = (x, y, t, c = 't') => out.push(`<text x="${x}" y="${y}" class="${c}">${esc(t)}</text>`);
  rect(0.5, 0.5, 1286, 507, 'o', 16);
  rect(38, 62, 39, 118, 'o', 5); text(57, 50, 'PITCH'); rect(101, 62, 39, 118, 'o', 5); text(120, 50, 'MOD');
  rect(172, 25, 110, 106, 'o', 10); text(227, 82, 'screen');
  range(6).forEach(b => { const x = 185 + b % 2 * 44, y = 149 + (b >> 1) * 23; rect(x, y, 41, 19, 'o', 4); text(x + 20.5, y + 12.5, BUTTONS[b], 's'); });
  range(8).forEach(k => { const x = 353 + k * 77.4; out.push(`<circle cx="${x}" cy="55" r="22" class="o"/>`); text(x, 60, 'K' + (k + 1)); });
  range(16).forEach(p => { const x = 324 + p % 8 * 77.4, y = 94 + (p >> 3) * 58; rect(x, y, 61, 48, 'o', 4); text(x + 30.5, y + 29, String(p + 1)); });
  range(4).forEach(f => { const x = 988 + f * 78.7; rect(x - 5, 36, 10, 112, 'o', 3); rect(x - 22, 84, 44, 24, 'k', 4); text(x, 27, 'F' + (f + 1)); });
  range(12).forEach(b => { const x = 970 + b % 6 * 46.5, y = 169 + Math.floor(b / 6) * 23; rect(x, y, 42, 19, 'o', 4); text(x + 21, y + 12.5, BUTTONS[b + 6], 's'); });
  let white = 0;
  const black = [];
  range(37).forEach(k => { if ([1, 3, 6, 8, 10].includes(k % 12)) black.push(white); else { rect(38 + white * 55, 272, 55, 234, 'o', 3); white++; } });
  black.forEach(at => rect(38 + at * 55 - 16, 272, 32, 145, 'k', 2));
  return `<svg viewBox="0 0 1287 508" role="img" aria-label="Drawing of the panel">${out.join('')}</svg>`;
}

const SETUPS = { ko: ['K'], alone: ['S'], mc: ['M', 'A'] }, WITHOUT_MC = ['S', 'K'];
export const HOLD = { 'knob-bank': 1, 'fader-bank': 2, patch: 3, para: 4, fx: 5, seq: 6, arp: 7, 'note-repeat': 8, scale: 9, chord: 10, globe: 11 };
export const spread = t => { const list = []; let last = null; for (const m of t.matchAll(/([kf])(\d)|-/g)) if (m[1]) { const n = (m[1] === 'f' ? 7 : -1) + +m[2]; if (last !== null && n > last + 1 && !/k\d-k\d-k/.test(t)) for (let i = last + 1; i < n; i++) list.push(i); list.push(n); last = n; } return list; };
const WHOLE_PAGE = { 12: ['k1-k8@pad-held,-or-touched-under-fader-bank:s'], 13: ['k1-k8@after-a-fader-bank-tap', 'k1-k8@fader-bank-+-pad-held'] };

const knobsOf = control => [...control.matchAll(/\b([KF])(\d)(?:-[KF]?(\d))?/g)].flatMap(([, bank, first, last = first]) => Array.from({ length: last - first + 1 }, (_, n) => (bank === 'F' ? 7 : -1) + +first + n));
export const rowsOfKnob = (table, page, i, side = 's') => WHOLE_PAGE[page] ?? [...namesOfTable(table)].filter(([row, line]) => {
  const where = row.replace(/:[sm]$/, '').split('@')[1];
  return !row.endsWith(side === 's' ? ':m' : ':s') && (where ? HOLD[where] : 0) === page && knobsOf(line.split('\t')[0]).includes(i);
}).map(([row]) => row);
export const rowsOfLowKeys = (rows, page) => rows.filter(row => { const [what, where] = row.split('@'); return HOLD[where] === page && /^low-|-low-a$|^highest-c$/.test(what); });
export const namesOfTable = table => new Map(table.trim().split('\n').slice(1).map(line => {
  const [control, hold, side] = line.split('\t'), named = t => t.toLowerCase().replaceAll(' / ', '-/-').replaceAll(' ', '-');
  return [named(control) + (hold && '@' + named(hold)) + ({ S: ':s', M: ':m' }[side] ?? ''), line];
}));
export const changedRows = (then, now) => { const old = namesOfTable(then); return new Set([...namesOfTable(now)].filter(([row, line]) => old.get(row) !== line).map(([row]) => row)); };

export function proofOf(sheet, changed = new Set()) {
  const functions = new Map(), cases = new Map();
  for (const f of sheet.functions) {
    const setup = f.id.slice(f.id.lastIndexOf('/') + 1);
    functions.set(f.id, f.state === 'wrong' || f.checks?.some(c => c.result === 'failed') ? 'wrong' : f.off ? 'off' : f.played ? 'right' : 'not known');
    for (const c of f.checks ?? []) { const key = c.name + '/' + setup; cases.set(key, [...cases.get(key) ?? [], c.result]); }
  }
  const setups = setup => SETUPS[setup] ?? WITHOUT_MC;
  const row = (name, setup) => { const found = setups(setup).map(s => functions.get(name + '/' + s)); return !changed.has(name) && found.includes('right') && !found.includes('wrong') && !found.includes('off'); };
  const one = (name, setup) => { const found = setups(setup).flatMap(s => cases.get(name + '/' + s) ?? []); return found.length > 0 && found.every(result => result === 'passed'); };
  const allCases = (names, setup) => names.length > 0 && names.every(name => one(name, setup));
  const allRows = (names, setup) => names.length > 0 && names.every(name => row(name, setup));
  return { row, allRows, allCases, text: ({ by, covers, setup }) => by ? allCases(by, setup) : allRows(covers ?? [], setup) };
}

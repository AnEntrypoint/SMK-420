use std::collections::HashMap;

pub const RAM: u32 = 0x01C0_0000;
pub const SIZE: usize = 1 << 20;
pub const FLASH: u32 = 0x0200_0000;
pub const PAINT: u32 = 0xA5C3_A5C3;
const HALF: usize = SIZE / 2;
const STEPS: usize = 2 * HALF;
const NEAR: u64 = 60;

#[derive(Clone, Copy, Default)]
struct Cell {
    writer: u8,
    write_clock: u32,
    write_pc: u32,
    read_clock: [u32; 2],
    read_pc: [u32; 2],
}

#[derive(Clone, Copy, Default)]
struct Turn {
    loaded_at: [u64; 2],
    loaded_pc: [u32; 2],
    cut_at: u64,
    cut_pc: u32,
    cut_level: u8,
}

#[derive(Clone, Copy, Default)]
struct Last { at: u32, object: u16, step: u64 }

#[derive(Clone, Copy, Default, Debug)]
pub struct Found { pub at: u32, pub count: u64, pub caller: u32, pub other: u32 }

pub struct Object { pub at: u32, pub length: u32, pub name: String }

pub struct Watch {
    device: u32,
    quiet: bool,
    core: usize,
    pc: u32,
    caller: u32,
    steps: [u64; 2],
    interrupted: [Vec<(u32, u32)>; 2],
    stack: [Vec<u32>; 2],
    pub ran: [Vec<u32>; 2],
    known: Vec<bool>,
    cells: Vec<Cell>,
    turns: Vec<Turn>,
    clocks: [[u32; 2]; 2],
    meeting: HashMap<u32, [u32; 2]>,
    is_meeting: Vec<bool>,
    belongs: Vec<u16>,
    pub objects: Vec<Object>,
    bounds: Vec<(u32, u32)>,
    last: Vec<Last>,
    pub unknown: HashMap<u32, Found>,
    pub races: HashMap<(u32, u32), Found>,
    pub lost: HashMap<(u32, u32), Found>,
    pub outside: HashMap<(u32, bool), Found>,
    pub across: HashMap<(u32, bool), Found>,
}

static mut ON: bool = false;
static mut WATCH: Option<Box<Watch>> = None;

#[inline(always)]
pub fn on() -> bool { unsafe { ON } }

#[allow(static_mut_refs)]
pub fn watch() -> &'static mut Watch { unsafe { WATCH.as_mut().unwrap() } }

fn place(pc: u32) -> Option<usize> {
    let flash = pc.wrapping_sub(FLASH) as usize / 2;
    if flash < HALF { return Some(flash); }
    let ram = pc.wrapping_sub(RAM) as usize / 2;
    (ram < HALF).then_some(HALF + ram)
}

pub fn address(place: usize) -> u32 { if place < HALF { FLASH + 2 * place as u32 } else { RAM + 2 * (place - HALF) as u32 } }

pub fn start(objects: Vec<Object>, bounds: Vec<(u32, u32)>, meetings: &[(u32, u32)], present: &[bool]) {
    let mut belongs = vec![0u16; SIZE];
    for (i, o) in objects.iter().enumerate() {
        for a in o.at..o.at + o.length { if let Some(b) = belongs.get_mut(a.wrapping_sub(RAM) as usize) { *b = i as u16 + 1; } }
    }
    let mut is_meeting = vec![false; SIZE / 4];
    for &(from, to) in meetings { for a in from..to { is_meeting[(a - RAM) as usize / 4] = true; } }
    let w = Watch {
        device: 0, quiet: false, core: 0, pc: 0, caller: 0, steps: [0; 2],
        interrupted: [vec![], vec![]], stack: [vec![0; 12], vec![0; 12]],
        ran: [vec![0; STEPS], vec![0; STEPS]], known: present.to_vec(),
        cells: vec![Cell::default(); SIZE / 4], turns: vec![Turn::default(); SIZE / 4],
        clocks: [[1, 0], [0, 1]], meeting: HashMap::new(), is_meeting, belongs, objects, bounds,
        last: vec![Last::default(); 2 * STEPS],
        unknown: HashMap::new(), races: HashMap::new(), lost: HashMap::new(), outside: HashMap::new(), across: HashMap::new(),
    };
    unsafe { WATCH = Some(Box::new(w)); ON = true; }
}

#[inline(never)]
pub fn at(core: u32, pc: u32, sp: u32, caller: u32) {
    let w = watch();
    let c = core as usize & 1;
    (w.core, w.pc, w.caller) = (c, pc, caller);
    w.steps[c] += 1;
    if w.interrupted[c].last() == Some(&(pc, sp)) { w.interrupted[c].pop(); }
    let level = w.interrupted[c].len().min(11);
    let was = w.stack[c][level];
    if sp > was && sp - was < 8192 && was >= RAM && (sp - RAM) as usize <= SIZE {
        w.known[(was - RAM) as usize..(sp - RAM) as usize].fill(false);
    }
    w.stack[c][level] = sp;
    if let Some(p) = place(pc) { w.ran[c][p] = w.ran[c][p].saturating_add(1); }
}

pub fn interrupt(core: u32, pc: u32, sp: u32) {
    let w = watch();
    let c = core as usize & 1;
    w.interrupted[c].push((pc, sp));
    let level = w.interrupted[c].len().min(11);
    w.stack[c][level] = 0;
}

fn note<K: std::hash::Hash + Eq>(all: &mut HashMap<K, Found>, key: K, at: u32, caller: u32, other: u32) {
    let f = all.entry(key).or_insert(Found { at, count: 0, caller, other });
    f.count += 1;
}

fn bounds(w: &mut Watch, at: u32, size: u32, write: bool) {
    let o = (at - RAM) as usize;
    if !w.bounds.iter().any(|&(lo, hi)| at >= lo && at < hi) { return; }
    let (first, end) = (w.belongs[o], w.belongs[(o + size as usize - 1).min(SIZE - 1)]);
    let key = (w.pc, write);
    if first == 0 || end != first { note(&mut w.outside, key, at, w.caller, 0); }
    let Some(p) = place(w.pc) else { return };
    let step = w.steps[w.core];
    let last = &mut w.last[2 * p + write as usize];
    let near = last.at.wrapping_add(size) == at || at.wrapping_add(size) == last.at;
    if near && last.object != first && last.object != 0 && first != 0 && step - last.step < 200 {
        let other = last.at;
        note(&mut w.across, key, at, w.caller, other);
    }
    w.last[2 * p + write as usize] = Last { at, object: first, step };
}

#[inline(never)]
pub fn read(at: u32, size: u32) {
    let o = at.wrapping_sub(RAM) as usize;
    let w = watch();
    if w.quiet || w.device > 0 || o + size as usize > SIZE { return; }
    if w.known[o..o + size as usize].iter().any(|k| !k) {
        let (pc, caller) = (w.pc, w.caller);
        note(&mut w.unknown, pc, at, caller, 0);
    }
    bounds(w, at, size, false);
    let (c, d, word) = (w.core, 1 - w.core, o / 4);
    if w.is_meeting[word] {
        if let Some(met) = w.meeting.get(&(word as u32)) { for i in 0..2 { w.clocks[c][i] = w.clocks[c][i].max(met[i]); } }
        return;
    }
    let cell = &mut w.cells[word];
    if cell.writer as usize == d + 1 && cell.write_clock > w.clocks[c][d] {
        let (key, caller, other) = ((cell.write_pc, w.pc), w.caller, 1);
        note(&mut w.races, key, at, caller, other);
    }
    (cell.read_clock[c], cell.read_pc[c]) = (w.clocks[c][c], w.pc);
    if c == 0 {
        let level = w.interrupted[0].len().min(1);
        let t = &mut w.turns[word];
        (t.loaded_at[level], t.loaded_pc[level]) = (w.steps[0], w.pc);
    }
}

#[inline(never)]
pub fn write(at: u32, size: u32, value: u32) {
    let o = at.wrapping_sub(RAM) as usize;
    let w = watch();
    if o + size as usize > SIZE { return; }
    w.known[o..o + size as usize].fill(!(size == 4 && value == PAINT));
    if w.quiet || w.device > 0 { return; }
    bounds(w, at, size, true);
    let (c, d, word) = (w.core, 1 - w.core, o / 4);
    if w.is_meeting[word] {
        let now = w.clocks[c];
        let met = w.meeting.entry(word as u32).or_insert([0; 2]);
        for i in 0..2 { met[i] = met[i].max(now[i]); }
        w.clocks[c][c] += 1;
        return;
    }
    let cell = &mut w.cells[word];
    if cell.writer as usize == d + 1 && cell.write_clock > w.clocks[c][d] {
        let key = (cell.write_pc, w.pc);
        note(&mut w.races, key, at, w.caller, 2);
    } else if cell.read_clock[d] > w.clocks[c][d] {
        let key = (cell.read_pc[d], w.pc);
        note(&mut w.races, key, at, w.caller, 3);
    }
    (cell.writer, cell.write_clock, cell.write_pc) = (c as u8 + 1, w.clocks[c][c], w.pc);
    if c == 0 {
        let deep = w.interrupted[0].len();
        let level = deep.min(1);
        let (now, t) = (w.steps[0], &mut w.turns[word]);
        if level == 0 && t.cut_level > 0 && t.cut_at > t.loaded_at[0] && t.loaded_at[0] > 0 && now - t.cut_at < NEAR {
            let key = (t.loaded_pc[0], t.cut_pc);
            note(&mut w.lost, key, at, w.pc, 0);
        }
        if level == 1 { (t.cut_at, t.cut_pc, t.cut_level) = (now, w.pc, deep.min(9) as u8); }
        t.loaded_at[level] = 0;
    }
}

pub fn quiet<T>(work: impl FnOnce() -> T) -> T {
    if !on() { return work(); }
    let before = std::mem::replace(&mut watch().quiet, true);
    let out = work();
    watch().quiet = before;
    out
}

pub struct Device(bool);
impl Device {
    #[inline(always)]
    pub fn new() -> Device { if on() { watch().device += 1; } Device(on()) }
}
impl Drop for Device {
    fn drop(&mut self) { if self.0 { watch().device -= 1; } }
}

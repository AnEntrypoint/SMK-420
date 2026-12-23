use fm1_core::{Bus, Cpu};
use std::collections::HashMap;

const BASE: u32 = 0x01C0_0000;
const SIZE: usize = 512 << 10;
const BACK: u32 = 0x100;
const TICKS_A_MICROSECOND: f64 = 8.0 * 240.0;

struct Memory { ram: Vec<u8>, ticks: u64 }

impl Memory {
    fn at(&self, a: u32) -> usize {
        let at = a.wrapping_sub(BASE) as usize;
        assert!(at < SIZE, "access to {a:#x}");
        at
    }
}

impl Bus for Memory {
    fn read8(&mut self, a: u32) -> u8 { self.ram[self.at(a)] }
    fn read16(&mut self, a: u32) -> u16 { let i = self.at(a); assert!(a & 1 == 0, "misaligned {a:#x}"); u16::from_le_bytes([self.ram[i], self.ram[i + 1]]) }
    fn read32(&mut self, a: u32) -> u32 { let i = self.at(a); assert!(a & 3 == 0, "misaligned {a:#x}"); u32::from_le_bytes(self.ram[i..i + 4].try_into().unwrap()) }
    fn fetch32(&mut self, a: u32) -> u32 { if a == BACK { return 0; } let i = self.at(a); let mut b = [0; 4]; for k in 0..4 { b[k] = self.ram.get(i + k).copied().unwrap_or(0); } u32::from_le_bytes(b) }
    fn write8(&mut self, a: u32, v: u8) { let i = self.at(a); self.ram[i] = v; }
    fn write16(&mut self, a: u32, v: u16) { let i = self.at(a); assert!(a & 1 == 0, "misaligned {a:#x}"); self.ram[i..i + 2].copy_from_slice(&v.to_le_bytes()); }
    fn write32(&mut self, a: u32, v: u32) { let i = self.at(a); assert!(a & 3 == 0, "misaligned {a:#x}"); self.ram[i..i + 4].copy_from_slice(&v.to_le_bytes()); }
    fn tick(&mut self) -> bool { self.ticks += 1; false }
    fn add_ticks(&mut self, n: u64) { self.ticks += n; }
}

struct Chip { cpu: Cpu, memory: Memory, names: HashMap<String, u32>, spent: HashMap<u32, u64>, places: Vec<(u32, String)> }

impl Chip {
    fn call(&mut self, name: &str, given: &[u32]) -> (f64, u32) {
        self.cpu.pc = *self.names.get(name).unwrap_or_else(|| panic!("no {name}"));
        self.cpu.rets = BACK;
        self.cpu.sp = BASE + SIZE as u32 - 64;
        for (i, &value) in given.iter().enumerate() { self.cpu.regs[i] = value; }
        let from = self.memory.ticks;
        while self.cpu.pc != BACK {
            let (pc, was) = (self.cpu.pc, self.memory.ticks);
            self.memory.tick();
            if let Err(e) = self.cpu.step(&mut self.memory) { panic!("{name} at {pc:#x}: {e:?}"); }
            *self.spent.entry(pc).or_default() += self.memory.ticks - was;
        }
        ((self.memory.ticks - from) as f64 / TICKS_A_MICROSECOND, self.cpu.regs[0])
    }
}

struct Glass { chip: Chip, dots: Vec<u16>, us: f64, draw: f64, wire: f64, view: f64, pieces: u32, longest_draw: f64, longest_view: f64, idle: f64, idles: u32 }

impl Glass {
    fn ms(&self) -> u32 { (self.us / 1000.0) as u32 }
    fn forget(&mut self) { (self.draw, self.wire, self.view, self.pieces, self.longest_draw, self.longest_view, self.idle, self.idles) = (0.0, 0.0, 0.0, 0, 0.0, 0.0, 0.0, 0); }
    fn look(&mut self) {
        let ms = self.ms();
        self.chip.call("bench_loops", &[ms]);
        let (took, _) = self.chip.call("bench_view", &[ms]);
        self.view += took;
        self.longest_view = self.longest_view.max(took);
        self.us += took;
    }
    fn piece(&mut self) -> (bool, bool) {
        let (took, drew) = self.chip.call("bench_piece", &[]);
        self.us += took;
        let busy = drew & 2 != 0;
        if drew & 1 == 0 { self.idle += took; self.idles += 1; self.longest_draw = self.longest_draw.max(took); return (false, busy); }
        self.draw += took;
        self.longest_draw = self.longest_draw.max(took);
        self.pieces += 1;
        let (rect, pixels) = (self.chip.names["rect"], self.chip.names["pixels"]);
        let [x, y, w, h] = [0, 1, 2, 3].map(|i| self.chip.memory.read8(rect + i) as usize);
        for i in 0..w * h { self.dots[(y + i / w) * 240 + x + i % w] = self.chip.memory.read16(pixels + 2 * i as u32); }
        let wire = (11 + 2 * w * h) as f64 * 8.0 / 12.0 + 10.0;
        self.wire += wire;
        self.us += wire;
        (true, busy)
    }
    fn settle(&mut self, what: &str) {
        self.forget();
        self.look();
        loop { let (drew, busy) = self.piece(); if !drew && !busy { break; } }
        println!("chip {what}: drawn {:.1} ms and sent {:.1} ms in {} pieces, longest drawing of a piece {:.2} ms", self.draw / 1000.0, self.wire / 1000.0, self.pieces, self.longest_draw / 1000.0);
    }
    fn run(&mut self, what: &str, seconds: f64, knob: bool) {
        self.forget();
        let (from, mut turned, mut looks) = (self.us, self.us, 0);
        while self.us - from < seconds * 1e6 {
            if knob && self.us - turned > 10000.0 { turned = self.us; let ms = self.ms(); self.chip.call("bench_knob", &[3, 60, ms]); }
            self.look();
            looks += 1;
            if self.piece() == (false, false) { self.us += 500.0; }
        }
        let all = self.us - from;
        println!("chip {what}: drawing {:.1} %, the view {:.1} %, looking for changes {:.1} %, the wire {:.1} % of the time; a view {:.0} us, at most {:.0}; a turn without a piece takes {:.0} us; longest turn {:.2} ms; {} turns a second",
            100.0 * self.draw / all, 100.0 * self.view / all, 100.0 * self.idle / all, 100.0 * self.wire / all, self.view / looks as f64, self.longest_view, self.idle / self.idles.max(1) as f64, self.longest_draw / 1000.0, (looks as f64 / seconds) as u32);
    }
    fn picture(&self, folder: &str, name: &str) {
        let mut out = b"P6 240 240 255\n".to_vec();
        for &dot in &self.dots { let c = dot.swap_bytes() as u32; out.extend([((c >> 11) * 255 / 31) as u8, ((c >> 5 & 63) * 255 / 63) as u8, ((c & 31) * 255 / 31) as u8]); }
        std::fs::write(format!("{folder}/{name}.ppm"), out).unwrap();
    }
    fn profile(&self) {
        let mut sums: HashMap<&str, u64> = HashMap::new();
        for (&pc, &ticks) in &self.chip.spent {
            let at = self.chip.places.partition_point(|p| p.0 <= pc);
            if at > 0 { *sums.entry(&self.chip.places[at - 1].1).or_default() += ticks; }
        }
        let all: u64 = sums.values().sum();
        let mut order: Vec<_> = sums.into_iter().collect();
        order.sort_by_key(|x| std::cmp::Reverse(x.1));
        for (name, ticks) in order.iter().take(14) { println!("chip spent {:5.1} % in {name}", 100.0 * *ticks as f64 / all as f64); }
    }
}

const PARA: u32 = 13;
const FX: u32 = 14;
const SEQ: u32 = 15;

fn main() {
    let a: Vec<String> = std::env::args().collect();
    let image = std::fs::read(&a[1]).unwrap();
    let symbols = std::fs::read_to_string(&a[2]).unwrap();
    let mut names = HashMap::new();
    let mut places = Vec::new();
    for line in symbols.lines() {
        let w: Vec<&str> = line.split_whitespace().collect();
        let (Some(first), Some(last)) = (w.first(), w.last()) else { continue };
        let Ok(at) = u32::from_str_radix(first, 16) else { continue };
        names.insert(last.to_string(), at);
        if at >= BASE && w.contains(&"F") { places.push((at, last.to_string())); }
    }
    places.sort();
    let mut ram = vec![0; SIZE];
    ram[..image.len()].copy_from_slice(&image);
    let mut cpu = Cpu::new(BASE);
    cpu.cost_model = true;
    let chip = Chip { cpu, memory: Memory { ram, ticks: 0 }, names, spent: HashMap::new(), places };
    let mut g = Glass { chip, dots: vec![0; 240 * 240], us: 0.0, draw: 0.0, wire: 0.0, view: 0.0, pieces: 0, longest_draw: 0.0, longest_view: 0.0, idle: 0.0, idles: 0 };
    let folder = &a[3];
    g.chip.call("bench_start", &[7]);
    g.chip.spent.clear();
    g.settle("whole picture");
    g.run("seven loops play", 2.0, false);
    g.picture(folder, "01-seven-loops-play");
    let ms = g.ms();
    g.chip.call("bench_knob", &[3, 200, ms]);
    g.settle("a knob touched");
    g.picture(folder, "02-the-filter-turned");
    g.run("the filter turned without a pause", 1.0, true);
    for (at, button, name) in [(3, FX, "FX"), (4, PARA, "PARA"), (5, SEQ, "SEQ")] {
        let ms = g.ms();
        g.chip.call("bench_button", &[button, 1, ms]);
        g.settle(&format!("{name} held"));
        g.picture(folder, &format!("0{at}-{name}-held"));
        let ms = g.ms();
        g.chip.call("bench_button", &[button, 0, ms]);
        g.settle(&format!("{name} let go"));
    }
    let ms = g.ms();
    g.chip.call("bench_take", &[ms]);
    g.settle("a take starts");
    g.run("while it records", 2.0, false);
    g.picture(folder, "06-a-take-runs");
    g.chip.call("bench_side", &[1]);
    g.settle("the other side");
    g.picture(folder, "07-the-other-side-in-the-take");
    g.profile();
    g.chip.call("bench_start", &[16]);
    g.settle("sixteen loops, whole picture");
    g.run("sixteen loops play", 2.0, false);
    g.picture(folder, "08-sixteen-loops");
}

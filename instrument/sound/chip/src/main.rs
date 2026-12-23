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

struct Chip { cpu: Cpu, memory: Memory, names: HashMap<String, u32>, spent: Vec<u64>, times: Vec<u64>, counting: bool }

impl Chip {
    fn call(&mut self, name: &str, given: &[u32]) -> f64 {
        let entry = *self.names.get(name).unwrap_or_else(|| panic!("no {name}"));
        self.cpu.pc = entry;
        self.cpu.rets = BACK;
        self.cpu.sp = BASE + SIZE as u32 - 64;
        for (i, &value) in given.iter().enumerate() { self.cpu.regs[i] = value; }
        let from = self.memory.ticks;
        while self.cpu.pc != BACK {
            let (pc, was) = (self.cpu.pc, self.memory.ticks);
            self.memory.tick();
            if let Err(e) = self.cpu.step(&mut self.memory) { panic!("{name} at {pc:#x}: {e:?}"); }
            if self.counting { let i = (pc - BASE) as usize / 2; self.spent[i] += self.memory.ticks - was; self.times[i] += 1; }
        }
        (self.memory.ticks - from) as f64 / TICKS_A_MICROSECOND
    }
}

fn chip(image: &[u8], names: &HashMap<String, u32>) -> Chip {
    let mut ram = vec![0; SIZE];
    ram[..image.len()].copy_from_slice(image);
    let mut cpu = Cpu::new(BASE);
    cpu.cost_model = true;
    Chip { cpu, memory: Memory { ram, ticks: 0 }, names: names.clone(), spent: vec![0; SIZE / 2], times: vec![0; SIZE / 2], counting: false }
}

const PARTS: [&str; 6] = ["bass", "lead", "stab", "pad", "drums", "mix"];

fn play(c: &mut Chip, style: u32, busy: u32, drums: u32, counted: bool) -> ([f64; 6], [f64; 6]) {
    c.call("bench_setup", &[style, busy]);
    let (mut mean, mut most) = ([0.0; 6], [0f64; 6]);
    const BLOCKS: u32 = 360;
    for block in 0..BLOCKS {
        c.counting = false;
        if block % 120 == 0 { c.call("bench_notes", &[drums]); }
        c.counting = counted;
        for part in 0..6 {
            let took = if part < 5 { c.call("bench_track", &[part as u32]) } else { c.call("bench_mix", &[]) };
            mean[part] += took / BLOCKS as f64;
            most[part] = most[part].max(took);
        }
    }
    (mean, most)
}

fn main() {
    let a: Vec<String> = std::env::args().collect();
    let image = std::fs::read(&a[1]).unwrap();
    let names: HashMap<String, u32> = std::fs::read_to_string(&a[2]).unwrap().lines().filter_map(|l| {
        let w: Vec<&str> = l.split_whitespace().collect();
        Some((w.last()?.to_string(), u32::from_str_radix(w.first()?, 16).ok()?))
    }).collect();
    let jobs: Vec<(u32, u32, u32)> = (0..6).map(|s| (s, 1, 12)).chain([(0, 0, 0), (0, 1, 4), (0, 2, 12)]).collect();
    let done: Vec<_> = std::thread::scope(|s| {
        let all: Vec<_> = jobs.iter().enumerate().map(|(i, &(style, busy, drums))| { let (image, names) = (&image, &names); s.spawn(move || { let mut c = chip(image, names); let r = play(&mut c, style, busy, drums, i == 0); (r, c.spent, c.times) }) }).collect();
        all.into_iter().map(|t| t.join().unwrap()).collect()
    });
    let mut worst = 0f64;
    for ((style, busy, drums), ((mean, most), ..)) in jobs.iter().zip(&done) {
        let near = most[4] + most[2];
        let far = most[3] + most[0] + most[1];
        let whole = near.max(far) + most[5];
        worst = worst.max(whole);
        let text: Vec<String> = (0..6).map(|i| format!("{} {:.0}/{:.0}", PARTS[i], mean[i], most[i])).collect();
        println!("chip style {style} busy {busy} drums {drums:2}: {} | all {:.0} us, longest way {:.0} us of 725.6", text.join(", "), mean.iter().sum::<f64>(), whole);
    }
    println!("chip worst {worst:.0} us, aim 435");
    let (spent, times) = (&done[0].1, &done[0].2);
    let all: u64 = spent.iter().sum();
    let mut out = String::new();
    for line in std::fs::read_to_string(&a[3]).unwrap().lines() {
        let at = line.trim_start().split(':').next().and_then(|x| u32::from_str_radix(x, 16).ok()).filter(|x| *x >= BASE && *x < BASE + SIZE as u32 && line.contains(':') && !line.trim_end().ends_with(">:"));
        match at {
            Some(x) if spent[(x - BASE) as usize / 2] > 0 => { let i = (x - BASE) as usize / 2; out += &format!("{:7.3} {:9} {line}\n", 100.0 * spent[i] as f64 / all as f64, times[i]); }
            _ => out += &format!("{:17} {line}\n", ""),
        }
    }
    std::fs::write(&a[4], out).unwrap();
}

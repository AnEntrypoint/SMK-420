use fm1_core::{Bus, Cpu};
use std::collections::HashMap;
use std::io::Write;

const BASE: u32 = 0x01C0_0000;
const SIZE: usize = 512 << 10;
const BACK: u32 = 0x100;
const HEARD: usize = 12 * 32 * 4;

struct Memory { ram: Vec<u8> }

impl Memory {
    fn at(&self, a: u32, size: u32) -> usize {
        let at = a.wrapping_sub(BASE) as usize;
        assert!(at < SIZE && a % size == 0, "access to {a:#x}");
        at
    }
}

impl Bus for Memory {
    fn read8(&mut self, a: u32) -> u8 { self.ram[self.at(a, 1)] }
    fn read16(&mut self, a: u32) -> u16 { let i = self.at(a, 2); u16::from_le_bytes([self.ram[i], self.ram[i + 1]]) }
    fn read32(&mut self, a: u32) -> u32 { let i = self.at(a, 4); u32::from_le_bytes(self.ram[i..i + 4].try_into().unwrap()) }
    fn fetch32(&mut self, a: u32) -> u32 { if a == BACK { return 0; } let i = self.at(a, 2); let mut b = [0; 4]; for k in 0..4 { b[k] = self.ram.get(i + k).copied().unwrap_or(0); } u32::from_le_bytes(b) }
    fn write8(&mut self, a: u32, v: u8) { let i = self.at(a, 1); self.ram[i] = v; }
    fn write16(&mut self, a: u32, v: u16) { let i = self.at(a, 2); self.ram[i..i + 2].copy_from_slice(&v.to_le_bytes()); }
    fn write32(&mut self, a: u32, v: u32) { let i = self.at(a, 4); self.ram[i..i + 4].copy_from_slice(&v.to_le_bytes()); }
    fn tick(&mut self) -> bool { false }
    fn add_ticks(&mut self, _: u64) {}
}

fn call(cpu: &mut Cpu, memory: &mut Memory, entry: u32, given: u32) {
    cpu.pc = entry;
    cpu.rets = BACK;
    cpu.sp = BASE + SIZE as u32 - 64;
    cpu.regs[0] = given;
    while cpu.pc != BACK {
        let pc = cpu.pc;
        if let Err(e) = cpu.step(memory) { panic!("at {pc:#x}: {e:?}"); }
    }
}

fn main() {
    let a: Vec<String> = std::env::args().collect();
    let image = std::fs::read(&a[1]).unwrap();
    let names: HashMap<String, u32> = std::fs::read_to_string(&a[2]).unwrap().lines().filter_map(|l| {
        let w: Vec<&str> = l.split_whitespace().collect();
        Some((w.last()?.to_string(), u32::from_str_radix(w.first()?, 16).ok()?))
    }).collect();
    let mut memory = Memory { ram: vec![0; SIZE] };
    memory.ram[..image.len()].copy_from_slice(&image);
    let mut cpu = Cpu::new(BASE);
    let blocks: u32 = a[4].parse().unwrap();
    let mut out = std::io::BufWriter::new(std::fs::File::create(&a[5]).unwrap());
    let from = (names["heard"] - BASE) as usize;
    call(&mut cpu, &mut memory, names["scene_start"], a[3].parse().unwrap());
    for _ in 0..blocks {
        call(&mut cpu, &mut memory, names["scene_block"], 0);
        out.write_all(&memory.ram[from..from + HEARD]).unwrap();
    }
}

use fm1_core::{Bus, Cpu};

const BASE: u32 = 0x0200_0000;
const ROOM: usize = 0x1_0000;
const DATA: u32 = BASE + 0x8000;
const OUT: u32 = BASE + 0xC000;

struct Memory(Vec<u8>);
impl Bus for Memory {
    fn read8(&mut self, at: u32) -> u8 { self.0[(at - BASE) as usize] }
    fn read16(&mut self, at: u32) -> u16 { self.read8(at) as u16 | (self.read8(at + 1) as u16) << 8 }
    fn read32(&mut self, at: u32) -> u32 { self.0.get((at - BASE) as usize..(at - BASE) as usize + 4).map_or(0, |b| u32::from_le_bytes(b.try_into().unwrap())) }
    fn write8(&mut self, at: u32, value: u8) { self.0[(at - BASE) as usize] = value; }
    fn write16(&mut self, at: u32, value: u16) { for i in 0..2 { self.write8(at + i, (value >> (8 * i)) as u8); } }
    fn write32(&mut self, at: u32, value: u32) { for i in 0..4 { self.write8(at + i, (value >> (8 * i)) as u8); } }
}

fn main() {
    let a: Vec<String> = std::env::args().collect();
    let number = |s: &str| u32::from_str_radix(s, 16).expect("a hexadecimal address");
    let (first, end) = (number(&a[2]), number(&a[3]));
    let mut code = vec![];
    for line in std::fs::read_to_string(&a[1]).expect("listing").lines() {
        let Some((at, rest)) = line.split_once(':') else { continue };
        let Ok(at) = u32::from_str_radix(at.trim(), 16) else { continue };
        if at < first || at >= end || !line.starts_with(' ') { continue; }
        for word in rest.trim_start().split('\t').next().unwrap().split_whitespace() { if let Ok(b) = u8::from_str_radix(word, 16) { code.push(b); } }
    }
    assert_eq!(code.len() as u32, end - first, "the listing has a hole");
    println!("{} bytes of code from {first:x}: {}", code.len(), code.iter().map(|b| format!("{b:02x}")).collect::<Vec<_>>().join(" "));
    let gain = 8388352.0f32 * 0.35 * 1.7777778;
    let values = [0.5f32, -0.5, 1.0, 2.0, 1e6, 1e30, -1e30, f32::INFINITY, f32::NEG_INFINITY, f32::from_bits(0x7fc0_0000), f32::from_bits(0xffc0_0000)];
    let mut wrong = 0;
    for volume in [gain, 0.0] {
        for x in values {
            let mut m = Memory(vec![0; ROOM]);
            m.0[..code.len()].copy_from_slice(&code);
            for i in 0..32 { m.write32(DATA + 224 + 4 * i, x.to_bits()); m.write32(DATA + 352 + 4 * i, 0.25f32.to_bits()); }
            let mut c = Cpu::new(BASE);
            c.regs[0] = volume.to_bits();
            c.regs[2] = OUT;
            c.regs[14] = DATA;
            let mut steps = 0;
            while c.pc != BASE + code.len() as u32 { c.step(&mut m).expect("a step"); steps += 1; assert!(steps < 2000, "the loop does not end"); }
            let (left, right) = (m.read32(OUT), m.read32(OUT + 4));
            let same = (0..32).all(|i| m.read32(OUT + 8 * i) == left && m.read32(OUT + 8 * i + 4) == right);
            let plain = (x * volume).abs() < 2e9;
            if !same || right as i32 != (0.25 * volume) as i32 || plain && left as i32 != (x * volume) as i32 { wrong += 1; }
            println!("gain {volume:>9}: {x:>14e} ({:08x}) becomes {left:08x} = {}, low 24 bits as a sample {}, {steps} instructions", x.to_bits(), left as i32, (left as i32) << 8 >> 8);
        }
    }
    println!("ordinary values wrong: {wrong}");
    std::process::exit((wrong != 0) as i32);
}

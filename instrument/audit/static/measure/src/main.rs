use fm1_soc::Action;
use smk37::keyboard::*;
use smk37::Report;
use std::collections::BTreeMap;

const PAINT: u32 = 0xA5C3A5C3;
const CHORDS: [&[u8]; 5] = [&[36, 43], &[60, 67], &[60, 63, 67, 70], &[48, 55, 60, 63, 67], &[36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 46, 47]];

#[derive(Default)]
struct Longest { closed: BTreeMap<String, (u64, u32)>, levels: BTreeMap<u8, (u64, u64, u32)>, main_low: u32, interrupt_low: u32, main_at: u32, interrupt_at: u32 }

struct Watch { names: Vec<(u32, String)>, closed_at: Option<(u64, u32)>, open: Vec<(u8, u64)>, stacks: [(u32, u32); 2], ours: bool, start: (u32, u32), never_open: bool, last: u64, first: BTreeMap<String, u64>, now: Longest }

impl Watch {
    fn name(&self, pc: u32) -> String {
        let i = self.names.partition_point(|(at, _)| *at <= pc);
        if i == 0 || pc - self.names[i - 1].0 > 0x8000 { format!("{pc:x}") } else { self.names[i - 1].1.clone() }
    }

    fn run(&mut self, k: &mut Keyboard, ms: u64) {
        let hz = k.m.soc.periph.hz;
        let until = k.m.soc.periph.cycles + ms * hz / 1000;
        while k.m.soc.periph.cycles < until {
            k.m.run(1).unwrap_or_else(|why| panic!("halted: {why}"));
            let (at, cpu) = (k.m.soc.periph.cycles, &k.m.cpu);
            let open = cpu.ie && cpu.sreg_store[0] & 0x100 != 0;
            if self.never_open {
                let name = self.name(cpu.pc);
                *self.first.entry(name).or_default() += at - self.last;
                self.never_open = !open;
            }
            self.last = at;
            match (open, self.closed_at) {
                (false, None) => self.closed_at = Some((at, cpu.pc)),
                (true, Some((since, pc))) => {
                    let name = self.name(pc);
                    let e = self.now.closed.entry(name).or_default();
                    *e = (e.0.max(at - since), e.1 + 1);
                    self.closed_at = None;
                }
                _ => {}
            }
            while self.open.len() > cpu.irq_levels.len() {
                let (level, since) = self.open.pop().unwrap();
                let e = self.now.levels.entry(level).or_default();
                *e = (e.0.max(at - since), e.1 + at - since, e.2 + 1);
            }
            for &level in &cpu.irq_levels[self.open.len()..] { self.open.push((level, at)); }
            if !self.ours { self.ours = cpu.pc >= self.start.0 && cpu.pc < self.start.1; }
            for (i, (low, top)) in self.stacks.iter().enumerate() {
                if self.ours && cpu.sp >= *low && cpu.sp <= *top {
                    let used = top - cpu.sp;
                    let (most, place) = if i == 0 { (&mut self.now.main_low, &mut self.now.main_at) } else { (&mut self.now.interrupt_low, &mut self.now.interrupt_at) };
                    if used > *most { (*most, *place) = (used, cpu.pc); }
                }
            }
        }
    }

    fn tell(&mut self, k: &Keyboard, phase: &str) -> Longest {
        let us = |c: u64| c as f64 * 1e6 / k.m.soc.periph.hz as f64;
        let was = std::mem::take(&mut self.now);
        println!("== {phase}");
        for (name, (most, count)) in &was.closed { println!("  closed in {name}: at most {:.1} us, {count} times", us(*most)); }
        for (level, (most, sum, count)) in &was.levels { println!("  interrupts of priority {level}: at most {:.1} us, {:.1} us on average, {count} times", us(*most), us(*sum) / *count as f64); }
        let mut first: Vec<_> = std::mem::take(&mut self.first).into_iter().collect();
        first.sort_by_key(|(_, spent)| std::cmp::Reverse(*spent));
        for (name, spent) in first.iter().take(10) { println!("  before the first opening, in {name}: {:.1} ms", us(*spent) / 1000.0); }
        println!("  stack: main loop {} B in {}, interrupts {} B in {}", was.main_low, self.name(was.main_at), was.interrupt_low, self.name(was.interrupt_at));
        was
    }
}

fn painted(k: &mut Keyboard, low: u32, top: u32) -> u32 {
    let mut at = low;
    while at < top && k.word(at) == PAINT { at += 4; }
    top - at
}

fn main() {
    let a: Vec<String> = std::env::args().collect();
    let package = std::fs::read(&a[1]).expect("package");
    let place = |name: &str| symbol(&a[2], name).unwrap_or_else(|| panic!("{name}"));
    let mut names: Vec<(u32, String)> = std::fs::read_to_string(format!("{}/symbols.txt", a[2])).unwrap().lines()
        .filter(|l| l.contains("text") && !l.contains("*ABS*") && !l.split_whitespace().last().unwrap_or(".").starts_with('.'))
        .filter_map(|l| { let w: Vec<&str> = l.split_whitespace().collect(); Some((u32::from_str_radix(w.first()?, 16).ok()?, w.last()?.to_string())) }).collect();
    names.sort();
    let begin = place("fm1_cstart");
    let start = (begin, names.iter().map(|n| n.0).find(|&at| at > begin).unwrap());
    let stacks = [(place("_ustack_lo"), place("_ustack_top")), (place("_sstack_lo"), place("_sstack_top"))];
    let far = (place("_cpu1_stacks_lo"), place("_cpu1_ustack_top"));
    let budget: BTreeMap<String, u32> = std::fs::read_to_string(&a[3]).unwrap().lines().filter_map(|l| l.split_once(' ').map(|(n, v)| (n.to_string(), v.parse().unwrap()))).collect();
    let mut w = Watch { names, closed_at: None, open: vec![], stacks, ours: false, start, never_open: true, last: 0, first: BTreeMap::new(), now: Longest::default() };
    let mut k = Keyboard::on(&package, "measure", ".", true, None);
    let mut r = Report::default();
    w.run(&mut k, 2500);
    let start = w.tell(&k, "the start, 2.5 s");
    for channel in 0..5u8 { for control in [91, 93, 71, 75] { k.send(&[0xB0 | channel, control, 90]); } }
    for beat in 0..8u32 {
        for (part, notes) in CHORDS.iter().enumerate() {
            for &note in notes.iter() {
                if part < 4 { k.send(&[0x80 | part as u8, note, 0]); }
                k.send(&[0x90 | part as u8, note, 110]);
            }
        }
        k.m.soc.periph.apply(&Action::Enc { enc: (beat % 8) as u8, clicks: 6 });
        k.m.soc.periph.apply(&Action::Key { id: 14 + beat as u8, down: beat % 2 == 0 });
        w.run(&mut k, 150);
        k.m.soc.usb.events.clear();
        k.m.soc.usb.midi_take();
    }
    let hz = k.m.soc.periph.hz as f64;
    let played = w.tell(&k, "13 notes, 12 drums, knobs and keys, 1.2 s");
    let core1 = painted(&mut k, far.0, far.1);
    println!("  stack: second core {core1} B");
    let closed = played.closed.values().map(|v| v.0).max().unwrap_or(0) as f64 * 1e6 / hz;
    r.expect(&format!("no stretch of closed interrupts over 100 us while playing: {closed:.1}"), closed < 100.0 && !played.closed.is_empty());
    let timer = played.levels.get(&4).map_or(0, |v| v.0) as f64 * 1e6 / hz;
    r.expect(&format!("the timer's interrupt stays under 100 us: {timer:.1}"), timer > 0.0 && timer < 100.0);
    r.expect("main loop: the stack used is within the stack worked out", played.main_low.max(start.main_low) <= budget["main"] && played.main_low > 0);
    r.expect("interrupts: the stack used is within the stack worked out", played.interrupt_low.max(start.interrupt_low) <= budget["interrupts"] && played.interrupt_low > 0);
    r.expect("second core: the stack used is within the stack worked out", core1 <= budget["far"] && core1 > 0);
    std::process::exit((r.failed > 0) as i32);
}

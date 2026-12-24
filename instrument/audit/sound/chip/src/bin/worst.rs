use fm1_core::{Bus, Cpu};
use std::collections::HashMap;
use std::panic::{catch_unwind, AssertUnwindSafe};

const BASE: u32 = 0x01C0_0000;
const SIZE: usize = 512 << 10;
const BACK: u32 = 0x100;
const TICKS_A_MICROSECOND: f64 = 8.0 * 240.0;
const GENES: usize = 384;
const CHILDREN: usize = 64;
const KEPT: usize = 48;
const OF_ONE_LINE: usize = 6;

struct Memory { ram: Vec<u8>, ticks: u64 }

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
    fn tick(&mut self) -> bool { self.ticks += 1; false }
    fn add_ticks(&mut self, n: u64) { self.ticks += n; }
}

type Names = HashMap<String, u32>;
struct Chip<'a> { cpu: Cpu, memory: Memory, names: &'a Names }

impl Chip<'_> {
    fn call(&mut self, name: &str, given: &[u32]) -> f64 {
        self.cpu.pc = self.names[name];
        self.cpu.rets = BACK;
        self.cpu.sp = BASE + SIZE as u32 - 64;
        for (i, &value) in given.iter().enumerate() { self.cpu.regs[i] = value; }
        let from = self.memory.ticks;
        while self.cpu.pc != BACK {
            let pc = self.cpu.pc;
            self.memory.tick();
            if let Err(e) = self.cpu.step(&mut self.memory) { panic!("{name} at {pc:#x}: {e:?}"); }
        }
        (self.memory.ticks - from) as f64 / TICKS_A_MICROSECOND
    }
    fn number(&mut self, name: &str) -> u32 { self.call(name, &[]); self.cpu.regs[0] }
}

const JOB: [&str; 18] = ["drums begin", "tracks begin", "drums end", "stab end", "pad end", "drums 1", "drums 2", "drums 3", "stab 1", "stab 2", "stab 3", "stab 4", "effects", "lead", "pad 1", "pad 2", "pad 3", "bass"];
type Line = Vec<(u32, usize, f64, f64)>;

fn block(c: &mut Chip, jobs: u32) -> (f64, f64, Line) {
    let mut line: Line = vec![];
    let (mut clock, mut busy) = ([c.call("worst_begin", &[]); 2], 0.0);
    let mut open: Vec<(f64, u32, u32)> = vec![];
    let mut over = [false; 2];
    while !(over[0] && over[1]) {
        let core = if over[0] { 1 } else if over[1] { 0 } else { usize::from(clock[1] < clock[0]) };
        open.retain(|&(when, who, job)| { if when <= clock[core] { c.call("worst_did", &[who, job]); false } else { true } });
        clock[core] += c.call("worst_take", &[core as u32]);
        let job = c.cpu.regs[0];
        if job == jobs { over[core] = true; continue; }
        if job > jobs { clock[core] = open.iter().map(|x| x.0).fold(f64::MAX, f64::min).max(clock[core]); continue; }
        let long = c.call("worst_job", &[job, core as u32]);
        busy += long;
        line.push((job, core, clock[core], long));
        clock[core] += long + 0.35;
        open.push((clock[core], core as u32, job));
    }
    for (_, who, job) in open { c.call("worst_did", &[who, job]); }
    (clock[0].max(clock[1]), busy, line)
}

#[derive(Clone, Default)]
struct Found { goal: f64, seen: f64, state: u32, jobs: Line, short: f64, short_long: f64, short_seen: f64, short_block: u32, long: f64, work: f64, mix: f64, block: u32, over: [u32; 3], genes: Vec<u16>, line: u64, fault: String }

fn tried(image: &[u8], names: &Names, genes: Vec<u16>, line: u64, short: bool) -> Found {
    let ran = catch_unwind(AssertUnwindSafe(|| {
        let mut ram = vec![0; SIZE];
        ram[..image.len()].copy_from_slice(image);
        let mut cpu = Cpu::new(BASE);
        cpu.cost_model = true;
        let mut c = Chip { cpu, memory: Memory { ram, ticks: 0 }, names };
        let (blocks, jobs) = (c.number("worst_blocks"), c.number("worst_jobs"));
        for (i, &g) in genes.iter().enumerate() { c.call("worst_gene", &[i as u32, g as u32]); }
        let used = c.number("worst_setup");
        assert!(used as usize <= GENES, "{used} genes are read");
        let mut found = Found::default();
        for number in 0..blocks {
            c.call("worst_events", &[number]);
            let (end, work, line) = block(&mut c, jobs);
            let seen = c.number("worst_seen") as f64;
            let state = c.number("worst_state");
            let mix = c.call("worst_mix", &[]);
            for (i, limit) in [600.0, 650.0, 725.0].into_iter().enumerate() { found.over[i] += u32::from(end + mix > limit); }
            if (if short { end + mix - seen > found.short || number == 0 } else { end + mix > found.long }) { found.jobs = line; }
            if end + mix > found.long { (found.long, found.work, found.mix, found.block, found.seen, found.state) = (end + mix, work, mix, number, seen, state); }
            if number == 0 || end + mix - seen > found.short { (found.short, found.short_long, found.short_seen, found.short_block) = (end + mix - seen, end + mix, seen, number); }
        }
        found.goal = if short { found.short } else { found.long };
        found
    }));
    let mut found = ran.unwrap_or_else(|e| Found { fault: e.downcast_ref::<String>().cloned().or(e.downcast_ref::<&str>().map(|s| s.to_string())).unwrap_or("a fault".into()), ..Default::default() });
    (found.genes, found.line) = (genes, line);
    found
}

fn when(line: &Line) -> String {
    (0..2).map(|core| format!("    core {core}:{}\n", line.iter().filter(|l| l.1 == core).map(|l| format!(" {} {:.0}+{:.0},", JOB.get(l.0 as usize).unwrap_or(&"?"), l.2, l.3)).collect::<String>())).collect()
}

const WHAT: [&str; 16] = ["FILTER", "DELAY", "REVERB", "DECAY", "DRIVE", "PUMP", "GATE", "OFFBEAT", "GALLOP", "TREMOLO", "SHORTEN", "SWELL", "DROPS", "all five dials", "FILTER DECAY DRIVE PUMP TREMOLO SWELL", "nothing"];
const HOW: [&str; 5] = ["at 3000", "at 12000", "at full", "moving 0 to full", "moving middle to full"];
const PLACE: [usize; 18] = [0, 4, 0, 2, 3, 0, 0, 0, 2, 2, 2, 2, 5, 4, 3, 3, 3, 1];
const PLACES: [&str; 7] = ["drums", "bass", "stab", "pad", "lead and opening", "effects", "mixing"];
const BAR: u32 = 2760;

fn dialled(image: &[u8], names: &Names, style: u32, what: u32, how: u32) -> [f64; 18] {
    let mut ram = vec![0; SIZE];
    ram[..image.len()].copy_from_slice(image);
    let mut cpu = Cpu::new(BASE);
    cpu.cost_model = true;
    let mut c = Chip { cpu, memory: Memory { ram, ticks: 0 }, names };
    let jobs = c.number("worst_jobs");
    c.call("dials_setup", &[style, what, how]);
    let mut told = [0.0f64; 18];
    for number in 0..BAR + 345 {
        c.call("dials_events", &[number]);
        let (end, _, line) = block(&mut c, jobs);
        let mix = c.call("worst_mix", &[]);
        if number < 345 { continue; }
        let mut took = [0.0; 7];
        for l in line { took[PLACE[l.0 as usize]] += l.3; }
        took[6] = mix;
        for p in 0..7 { told[p] += took[p] / BAR as f64; told[7 + p] = told[7 + p].max(took[p]); }
        told[14] = told[14].max(end + mix);
        let sound = c.number("dials_sound");
        for n in 0..3 { told[15 + n] += (sound >> (8 * n) & 255) as f64 / BAR as f64; }
    }
    told
}

fn dials(image: &[u8], names: &Names, style: u32, hands: usize) {
    let mut cases = vec![(15, 0)];
    for what in [0, 1, 2, 3, 4, 5, 9, 11, 13, 14] { for how in 0..5 { cases.push((what, how)); } }
    let next = std::sync::atomic::AtomicUsize::new(0);
    let done: Vec<std::sync::Mutex<[f64; 18]>> = cases.iter().map(|_| std::sync::Mutex::new([0.0; 18])).collect();
    std::thread::scope(|s| for _ in 0..hands { s.spawn(|| loop {
        let i = next.fetch_add(1, std::sync::atomic::Ordering::Relaxed);
        if i >= cases.len() { break; }
        let told = dialled(image, names, style, cases[i].0, cases[i].1);
        *done[i].lock().unwrap() = told;
    }); });
    let rest = *done[0].lock().unwrap();
    println!("style {style}, 16 loops, the same notes every time; without a dial, mean / most in us:");
    for p in 0..7 { println!("  {} {:.0} / {:.0}", PLACES[p], rest[p], rest[7 + p]); }
    println!("  longest block {:.0}, sounding on the average: {:.1} drums, {:.1} voices of bass, lead and stab, {:.1} of the pad", rest[14], rest[15], rest[16], rest[17]);
    println!("more than that with a dial on all 16 loops, mean / most: {}; longest block; drums, voices, pad voices that sound", PLACES.join(", "));
    for (case, told) in cases.iter().zip(&done).skip(1) {
        let t = *told.lock().unwrap();
        let each: Vec<String> = (0..7).map(|p| format!("{:+.0}/{:+.0}", t[p] - rest[p], t[7 + p] - rest[7 + p])).collect();
        println!("{} {}: {}; {:.0}; {:.1} {:.1} {:.1}", WHAT[case.0 as usize], HOW[case.1 as usize], each.join("  "), t[14], t[15], t[16], t[17]);
    }
}

struct Dice(u64);
impl Dice {
    fn next(&mut self) -> u64 { self.0 = self.0.wrapping_add(0x9E37_79B9_7F4A_7C15); let mut z = self.0; z = (z ^ z >> 30).wrapping_mul(0xBF58_476D_1CE4_E5B9); z = (z ^ z >> 27).wrapping_mul(0x94D0_49BB_1331_11EB); z ^ z >> 31 }
    fn below(&mut self, n: usize) -> usize { (self.next() >> 16) as usize % n }
}

fn all(image: &[u8], names: &Names, given: Vec<(Vec<u16>, u64)>, hands: usize, short: bool) -> Vec<Found> {
    let next = std::sync::atomic::AtomicUsize::new(0);
    let done: Vec<std::sync::Mutex<Option<Found>>> = given.iter().map(|_| Default::default()).collect();
    std::thread::scope(|s| for _ in 0..hands { s.spawn(|| loop {
        let i = next.fetch_add(1, std::sync::atomic::Ordering::Relaxed);
        if i >= given.len() { break; }
        let found = tried(image, names, given[i].0.clone(), given[i].1, short);
        *done[i].lock().unwrap() = Some(found);
    }); });
    done.into_iter().map(|d| d.into_inner().unwrap().unwrap()).collect()
}

fn text(genes: &[u16]) -> String { genes.iter().map(|g| format!("{g:04x}")).collect() }
fn said(f: &Found) -> String { format!("{:.1} us = pieces of both cores {:.0}, half of them {:.0}, mixing {:.0}, block {}, blocks over 600 / 650 / 725 us {} / {} / {}; the rule counted {:.0}, half rate / forced / thinned {:x} / {:x} / {:x}, let go {}; count furthest too low {:.0}: {:.0} us counted as {:.0} in block {}", f.long, f.work, f.work / 2.0, f.mix, f.block, f.over[0], f.over[1], f.over[2], f.seen, f.state & 15, f.state >> 4 & 15, f.state >> 8 & 15, f.state >> 16, f.short, f.short_long, f.short_seen, f.short_block) }

fn main() {
    let a: Vec<String> = std::env::args().collect();
    let image = std::fs::read(&a[1]).unwrap();
    let names: Names = std::fs::read_to_string(&a[2]).unwrap().lines().filter_map(|l| {
        let w: Vec<&str> = l.split_whitespace().collect();
        Some((w.last()?.to_string(), u32::from_str_radix(w.first()?, 16).ok()?))
    }).collect();
    let hands: usize = std::env::var("JOBS").ok().and_then(|x| x.parse().ok()).unwrap_or(1);
    let short = std::env::var("GOAL").is_ok_and(|x| x == "count");
    std::panic::set_hook(Box::new(|_| ()));
    if a[3] == "dials" { dials(&image, &names, a[4].parse().unwrap(), hands); return; }
    if a[3] == "replay" {
        let limit: f64 = a[5].parse().unwrap();
        let given: Vec<_> = std::fs::read_to_string(&a[4]).unwrap().lines().filter(|l| l.len() == 4 * GENES).map(|l| ((0..GENES).map(|i| u16::from_str_radix(&l[4 * i..4 * i + 4], 16).unwrap()).collect(), 0)).collect();
        let found = all(&image, &names, given, hands, short);
        let mut wrong = found.is_empty();
        for (i, f) in found.iter().enumerate() {
            let bad = !f.fault.is_empty() || f.goal > limit;
            wrong |= bad;
            println!("{} setting {i}: {}", if bad { "FAIL" } else { "ok  " }, if f.fault.is_empty() { said(f) } else { f.fault.clone() });
            print!("{}", when(&f.jobs));
        }
        std::process::exit(wrong as i32);
    }
    let (seed, rounds, end): (u64, usize, u64) = (a[4].parse().unwrap(), a[5].parse().unwrap(), a[6].parse().unwrap());
    let begun = std::time::Instant::now();
    let mut dice = Dice(seed);
    let (mut best, mut lines, mut tries, mut random): (Vec<Found>, u64, usize, Vec<f64>) = (vec![], 0, 0, vec![]);
    for round in 0..rounds {
        if begun.elapsed().as_secs() > end { println!("the time ended before round {round}; the same seed with {round} rounds repeats this"); break; }
        let children: Vec<(Vec<u16>, u64)> = (0..CHILDREN).map(|i| {
            if best.len() < 8 || i % 4 == 0 { lines += 1; return ((0..GENES).map(|_| dice.next() as u16).collect(), lines); }
            let pick = |d: &mut Dice| { let (x, y) = (d.below(best.len()), d.below(best.len())); x.min(y) };
            let one = pick(&mut dice);
            let mut genes = best[one].genes.clone();
            if dice.below(3) == 0 { let other = pick(&mut dice); let (from, long) = (dice.below(GENES), 1 + dice.below(80)); for g in from..(from + long).min(GENES) { genes[g] = best[other].genes[g]; } }
            for _ in 0..1 + dice.below(12) { let g = dice.below(GENES); genes[g] = if dice.below(2) == 0 { dice.next() as u16 } else { genes[g] ^ 1 << dice.below(16) }; }
            (genes, best[one].line)
        }).collect();
        for (i, found) in all(&image, &names, children, hands, short).into_iter().enumerate() {
            tries += 1;
            if !found.fault.is_empty() { println!("FAULT {}\nGENES {}", found.fault, text(&found.genes)); continue; }
            if i % 4 == 0 { random.push(found.goal); }
            best.push(found);
        }
        best.sort_by(|a, b| b.goal.total_cmp(&a.goal));
        let mut of: HashMap<u64, usize> = HashMap::new();
        best.retain(|f| { let n = of.entry(f.line).or_default(); *n += 1; *n <= OF_ONE_LINE });
        best.truncate(KEPT);
        if round % 10 == 9 { println!("round {}: {} settings, furthest {:.0} us, {:.0} s", round + 1, tries, best[0].goal, begun.elapsed().as_secs_f64()); }
    }
    random.sort_by(f64::total_cmp);
    println!("seed {seed}: {tries} settings; the random ones among them: middle {:.0} us, one of a hundred over {:.0}, most {:.0}", random[random.len() / 2], random[random.len() * 99 / 100], random[random.len() - 1]);
    let mut told: Vec<u64> = vec![];
    for f in &best {
        if told.contains(&f.line) || told.len() == 10 { continue; }
        told.push(f.line);
        println!("WORST {:.1} us; block of {}\nGENES {}", f.goal, said(f), text(&f.genes));
    }
}

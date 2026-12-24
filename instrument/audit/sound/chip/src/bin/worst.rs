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
const LATE: f64 = 725.0;
const HANDS: [&str; 4] = ["80 us", "126 us", "80 us with one press", "60 us that rise to 195 and stay"];
const SHARE: [usize; 6] = [0, 1, 2, 2, 2, 3];
const RISES: [(u16, &str); 4] = [(4, "rise from 60 to 126 us and stay"), (3, "rise from 60 to 195 us and stay"), (0, "stay at 80 us"), (2, "stay at 80 us with one press")];
const RISE_BLOCKS: u32 = 740;
const BLOCKS_A_SECOND: f64 = 24e6 / 544.0 / 32.0;
const PRESSED: u32 = 200;
const GIVEN: [&str; 6] = ["at half rate", "forced to it", "thinned", "drum moves put off", "drums at half the rate", "in any way"];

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

struct Block { dulls: u32, end: f64, hands: f64, events: f64, busy: f64, line: Line }

fn ordered(names: &Names) -> bool { names.contains_key("worst_early") }

fn block(c: &mut Chip, jobs: u32, events: &str, number: u32, hands: u32) -> Block {
    let mut line: Line = vec![];
    let (mut clock, mut busy, mut hands, mut changed) = ([0.0; 2], 0.0, f64::from(hands), 0.0);
    let mut open: Vec<(f64, u32, u32)> = vec![];
    let mut over = [false; 2];
    let mut dulls = 0;
    if ordered(c.names) {
        let starts = c.call("worst_early", &[]);
        let mut ready = 0.0;
        if std::env::var("EFFECTS").map_or(true, |x| x != "late") {
            let from = starts + c.call("worst_take", &[1]);
            let job = c.cpu.regs[0];
            assert!(JOB.get(job as usize) == Some(&"effects"), "job {job} was given out before the word");
            busy = c.call("worst_job", &[job, 1]);
            line.push((job, 1, from, busy));
            ready = from + busy + 0.35;
            open.push((ready, 1, job));
        }
        changed = c.call(events, &[number]);
        let word = c.call("worst_go", &[hands as u32]);
        if c.names.contains_key("worst_spared") { dulls = c.number("worst_spared"); }
        hands += starts;
        clock = [hands + word, ready.max(hands + word)];
    } else {
        c.call(events, &[number]);
        clock = [c.call("worst_begin", &[]); 2];
        hands = 0.0;
    }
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
    Block { dulls, end: clock[0].max(clock[1]), hands, events: changed, busy, line }
}

#[derive(Clone, Default)]
struct Found { hands: f64, events: f64, given: [f64; 6], tails: u32, lost: u32, turns: u32, dulls: [u32; 2], pressed: [u32; 2], goal: f64, seen: f64, state: u32, jobs: Line, short: f64, short_long: f64, short_seen: f64, short_block: u32, long: f64, work: f64, mix: f64, block: u32, over: [u32; 3], genes: Vec<u16>, line: u64, fault: String }

fn set<'a>(image: &[u8], names: &'a Names, genes: &[u16]) -> Chip<'a> {
    let mut ram = vec![0; SIZE];
    ram[..image.len()].copy_from_slice(image);
    let mut cpu = Cpu::new(BASE);
    cpu.cost_model = true;
    let mut c = Chip { cpu, memory: Memory { ram, ticks: 0 }, names };
    for (i, &g) in genes.iter().enumerate() { c.call("worst_gene", &[i as u32, g as u32]); }
    let used = c.number("worst_setup");
    assert!(used as usize <= GENES - 2, "{used} genes are read");
    c
}

#[derive(Clone, Copy, Default)]
struct Risen { turns: u32, dulls: [u32; 2], before: u32, late: u32, waits: u32, tail: Option<u32>, last: u32, most: f64 }

fn risen(image: &[u8], names: &Names, genes: &[u16]) -> Option<Risen> {
    catch_unwind(AssertUnwindSafe(|| {
        let mut c = set(image, names, genes);
        let (jobs, rises) = (c.number("worst_jobs"), c.number("worst_risen"));
        let (mut told, mut gone, mut dull) = (Risen::default(), 0, 0);
        for number in 0..RISE_BLOCKS {
            c.call("worst_controls", &[number]);
            let hands = c.cpu.regs[0];
            let b = block(&mut c, jobs, "worst_events", number, hands);
            let whole = b.end + c.call("worst_mix", &[]);
            if b.dulls > 0 { told.dulls[b.dulls as usize - 1] += 1; }
            let now = c.number("worst_dull");
            told.turns += u32::from(now != dull);
            dull = now;
            let shed = c.number("worst_state") >> 16;
            let late = u32::from(whole > LATE);
            if number < rises { told.before += late; gone = shed; continue; }
            told.most = told.most.max(whole);
            if shed > gone && told.tail.is_none() { told.tail = Some(number - rises); }
            told.late += late;
            if late > 0 { told.last = number - rises; }
            if told.tail.is_none() { told.waits += late; }
        }
        told
    })).ok()
}

fn rise(image: &[u8], names: &Names, found: Vec<Vec<u16>>, seed: u64, many: usize, hands: usize) {
    let mut dice = Dice(seed);
    let random: Vec<Vec<u16>> = (0..many).map(|_| (0..GENES).map(|_| dice.next() as u16).collect()).collect();
    for (kind, settings) in [("the worst found", &found), ("random", &random)] { for (way, to) in RISES {
        let next = std::sync::atomic::AtomicUsize::new(0);
        let done = std::sync::Mutex::new(vec![]);
        std::thread::scope(|s| for _ in 0..hands { s.spawn(|| loop {
            let i = next.fetch_add(1, std::sync::atomic::Ordering::Relaxed);
            if i >= settings.len() { break; }
            let mut genes = settings[i].clone();
            genes[GENES - 1] = way;
            let told = risen(image, names, &genes);
            done.lock().unwrap().push(told);
        }); });
        let all = done.into_inner().unwrap();
        let ran: Vec<Risen> = all.iter().flatten().copied().collect();
        let late: Vec<&Risen> = ran.iter().filter(|r| r.late > 0).collect();
        let waited: Vec<&Risen> = late.iter().copied().filter(|r| r.tail.is_some()).collect();
        let most = |of: &dyn Fn(&Risen) -> u32, from: &[&Risen]| from.iter().map(|&r| of(r)).max().unwrap_or(0);
        let turned: Vec<f64> = ran.iter().map(|r| f64::from(r.turns) * BLOCKS_A_SECOND / f64::from(RISE_BLOCKS)).collect();
        println!("controls {to}, {kind}, {RISE_BLOCKS} blocks each: {} settings, {} with a fault, {} late in the first 40 blocks; longest block {:.0} us; {} have late blocks after them", all.len(), all.len() - ran.len(), ran.iter().filter(|r| r.before > 0).count(), ran.iter().map(|r| r.most).fold(0.0, f64::max), late.len());
        println!("    in {} of these tails go: at most {} blocks are late before the first, which goes at most {} blocks after those 40; in {} none goes, at most {} late; over {RISE_BLOCKS} blocks at most {} late, the last {} blocks after those 40", waited.len(), most(&|r: &Risen| r.waits, &waited), most(&|r: &Risen| r.tail.unwrap_or(0), &waited), late.len() - waited.len(), late.iter().filter(|r| r.tail.is_none()).map(|r| r.late).max().unwrap_or(0), most(&|r: &Risen| r.late, &late), most(&|r: &Risen| r.last, &late));
        println!("    drums go to half the rate in {} settings, in {} of them thinner stacks alone would have done every time; they change their rate {:.2} times a second on average, at most {:.1}", ran.iter().filter(|r| r.dulls[0] + r.dulls[1] > 0).count(), ran.iter().filter(|r| r.dulls[0] == 0 && r.dulls[1] > 0).count(), turned.iter().sum::<f64>() / turned.len().max(1) as f64, turned.iter().fold(0.0, |a: f64, &b| a.max(b)));
    } }
}

fn tried(image: &[u8], names: &Names, genes: Vec<u16>, line: u64, short: bool) -> Found {
    let ran = catch_unwind(AssertUnwindSafe(|| {
        let mut c = set(image, names, &genes);
        let (blocks, jobs) = (c.number("worst_blocks"), c.number("worst_jobs"));
        let mut found = Found::default();
        let (mut gone, mut dull) = ([0; 2], 0);
        for number in 0..blocks {
            let hands = if ordered(names) { c.call("worst_controls", &[number]); c.cpu.regs[0] } else { 0 };
            let b = block(&mut c, jobs, "worst_events", number, hands);
            if b.dulls > 0 { found.dulls[b.dulls as usize - 1] += 1; }
            let seen = c.number("worst_seen") as f64;
            let state = c.number("worst_state");
            let mix = c.call("worst_mix", &[]);
            let whole = b.end + mix;
            let sound = whole - b.hands;
            for (i, limit) in [600.0, 650.0, LATE].into_iter().enumerate() { found.over[i] += u32::from(whole > limit); }
            let now = c.number("worst_dull");
            found.turns += u32::from(now != dull);
            dull = now;
            let state_now = state | now << 13;
            let let_go = [state >> 16, c.number("worst_lost")];
            if hands > PRESSED { for i in 0..2 { found.pressed[i] += let_go[i] - gone[i]; } }
            gone = let_go;
            for (i, bits) in [0xF, 0xF0, 0xF00, 0x1000, 0x2000, 0x3FFF].into_iter().enumerate() { if state_now & bits != 0 { found.given[i] += 1.0 / blocks as f64; } }
            (found.tails, found.lost) = (let_go[0], let_go[1]);
            if (if short { sound - seen > found.short || number == 0 } else { whole > found.long }) { found.jobs = b.line; }
            if whole > found.long { (found.long, found.work, found.mix, found.block, found.seen, found.state, found.hands, found.events) = (whole, b.busy, mix, number, seen, state, b.hands, b.events); }
            if number == 0 || sound - seen > found.short { (found.short, found.short_long, found.short_seen, found.short_block) = (sound - seen, sound, seen, number); }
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
    let hands = if ordered(names) { 80 } else { 0 };
    let mut told = [0.0f64; 18];
    for number in 0..BAR + 345 {
        let Block { end, line, .. } = block(&mut c, jobs, "dials_events", number, hands);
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
fn shares(given: &[f64; 6]) -> String { GIVEN.iter().zip(given).map(|(name, part)| format!("{name} {:.1}%", 100.0 * part)).collect::<Vec<_>>().join(", ") }
fn said(f: &Found) -> String { format!("{:.1} us with {:.0} of controls (its changes alone cost {:.0}) = pieces of both cores {:.0}, half of them {:.0}, mixing {:.0}, block {}, blocks over 600 / 650 / 725 us {} / {} / {}; the rule counted {:.0}, half rate / forced / thinned {:x} / {:x} / {:x}, let go {}; count furthest too low {:.0}: {:.0} us counted as {:.0} in block {}; given in its blocks: {}, tails {}, {} of them loud, in the block of the press {} and {}, drums sent to half the rate in {} blocks, in {} of them thinner stacks alone would do", f.long, f.hands, f.events, f.work, f.work / 2.0, f.mix, f.block, f.over[0], f.over[1], f.over[2], f.seen, f.state & 15, f.state >> 4 & 15, f.state >> 8 & 15, f.state >> 16, f.short, f.short_long, f.short_seen, f.short_block, shares(&f.given), f.tails, f.lost, f.pressed[0], f.pressed[1], f.dulls[0] + f.dulls[1], f.dulls[1]) }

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
    let read = |path: &str| -> Vec<Vec<u16>> { std::fs::read_to_string(path).unwrap().lines().filter(|l| l.len() == 4 * GENES).map(|l| (0..GENES).map(|i| u16::from_str_radix(&l[4 * i..4 * i + 4], 16).unwrap()).collect()).collect() };
    if a[3] == "rise" { rise(&image, &names, read(&a[4]), a[5].parse().unwrap(), a[6].parse().unwrap(), hands); return; }
    if a[3] == "replay" {
        let limit: f64 = a[5].parse().unwrap();
        let given: Vec<_> = read(&a[4]).into_iter().map(|genes| (genes, 0)).collect();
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
    let ways = if ordered(&names) { HANDS.len() } else { 1 };
    let mut best: Vec<Vec<Found>> = vec![vec![]; ways];
    let mut random: Vec<Vec<Found>> = vec![vec![]; ways];
    let (mut lines, mut tries, mut late, mut faults) = (0u64, 0, vec![0; ways], 0);
    let place = |i: usize| if ways > 1 { (SHARE[i % SHARE.len()], i / SHARE.len()) } else { (0, i) };
    for round in 0..rounds {
        if begun.elapsed().as_secs() > end { println!("the time ended before round {round}; the same seed with {round} rounds repeats this"); break; }
        let children: Vec<(Vec<u16>, u64)> = (0..CHILDREN).map(|i| {
            let (way, turn) = place(i);
            let best = &best[way];
            let (mut genes, line): (Vec<u16>, u64) = if best.len() < 8 || turn % 4 == 0 { lines += 1; ((0..GENES).map(|_| dice.next() as u16).collect(), lines) } else {
                let pick = |d: &mut Dice| { let (x, y) = (d.below(best.len()), d.below(best.len())); x.min(y) };
                let one = pick(&mut dice);
                let mut genes = best[one].genes.clone();
                if dice.below(3) == 0 { let other = pick(&mut dice); let (from, long) = (dice.below(GENES), 1 + dice.below(80)); for g in from..(from + long).min(GENES) { genes[g] = best[other].genes[g]; } }
                for _ in 0..1 + dice.below(12) { let g = dice.below(GENES); genes[g] = if dice.below(2) == 0 { dice.next() as u16 } else { genes[g] ^ 1 << dice.below(16) }; }
                (genes, best[one].line)
            };
            genes[GENES - 1] = way as u16;
            (genes, line)
        }).collect();
        for (i, found) in all(&image, &names, children, hands, short).into_iter().enumerate() {
            tries += 1;
            if !found.fault.is_empty() { faults += 1; println!("FAULT {}\nGENES {}", found.fault, text(&found.genes)); continue; }
            let (way, turn) = place(i);
            late[way] += usize::from(found.over[2] > 0);
            if turn % 4 == 0 { random[way].push(found.clone()); }
            best[way].push(found);
        }
        for best in &mut best {
            best.sort_by(|a, b| b.goal.total_cmp(&a.goal));
            let mut of: HashMap<u64, usize> = HashMap::new();
            best.retain(|f| { let n = of.entry(f.line).or_default(); *n += 1; *n <= OF_ONE_LINE });
            best.truncate(KEPT);
        }
        if round % 10 == 9 { println!("round {}: {} settings, furthest {} us, {:.0} s", round + 1, tries, best.iter().map(|b| b.first().map_or("-".into(), |f| format!("{:.0}", f.goal))).collect::<Vec<_>>().join(" / "), begun.elapsed().as_secs_f64()); }
    }
    println!("seed {seed}: {tries} settings");
    for way in 0..ways {
        let name = if ways > 1 { format!("controls {}", HANDS[way]) } else { "controls left out".into() };
        let many = random[way].len();
        if many == 0 || best[way].is_empty() { println!("{name}: nothing was tried"); faults += 1; continue; }
        let mut goals: Vec<f64> = random[way].iter().map(|f| f.goal).collect();
        goals.sort_by(f64::total_cmp);
        let sum = |of: &dyn Fn(&Found) -> u32| random[way].iter().map(|f| f64::from(of(f))).sum::<f64>();
        let mean: [f64; 6] = std::array::from_fn(|i| random[way].iter().map(|f| f.given[i]).sum::<f64>() / many as f64);
        println!("{name}: the furthest {:.1} us, {} settings with a late block; {many} random ones: middle {:.0}, one of a hundred over {:.0}, most {:.0}", best[way][0].goal, late[way], goals[many / 2], goals[many * 99 / 100], goals[many - 1]);
        println!("    drums go to half the rate in {} of them, in {} thinner stacks alone would have done every time; they change their rate {:.2} times a second", random[way].iter().filter(|f| f.dulls[0] + f.dulls[1] > 0).count(), random[way].iter().filter(|f| f.dulls[0] == 0 && f.dulls[1] > 0).count(), random[way].iter().map(|f| f64::from(f.turns)).sum::<f64>() / many as f64 * BLOCKS_A_SECOND / 160.0);
        println!("    given to keep the time, share of their blocks: {}; tails let go {:.1} a setting, {:.1} of them loud, in the block of the press {:.2} and {:.2}; {:.0} of their blocks over {LATE} us", shares(&mean), sum(&|f: &Found| f.tails) / many as f64, sum(&|f: &Found| f.lost) / many as f64, sum(&|f: &Found| f.pressed[0]) / many as f64, sum(&|f: &Found| f.pressed[1]) / many as f64, sum(&|f: &Found| f.over[2]));
    }
    let (dull, spared) = random.iter().flatten().fold((0, 0), |(d, s), f| (d + usize::from(f.dulls[0] + f.dulls[1] > 0), s + usize::from(f.dulls[0] == 0 && f.dulls[1] > 0)));
    println!("drums go to half the rate in {dull} of {} random settings; in {spared} of them thinner stacks alone would have done every time", random.iter().map(Vec::len).sum::<usize>());
    println!("late: {} of {tries} settings with a block over {LATE} us, {faults} with a fault", late.iter().sum::<usize>());
    let each = if ways > 1 { 4 } else { 10 };
    let mut told: Vec<&Found> = vec![];
    for best in &best {
        let mut lines: Vec<u64> = vec![];
        for f in best { if lines.len() < each && !lines.contains(&f.line) { lines.push(f.line); told.push(f); } }
    }
    told.sort_by(|a, b| b.goal.total_cmp(&a.goal));
    for f in told { println!("WORST {:.1} us; block of {}\nGENES {}", f.goal, said(f), text(&f.genes)); }
}

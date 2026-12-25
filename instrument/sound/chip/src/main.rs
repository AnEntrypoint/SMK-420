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

const PARTS: [&str; 7] = ["bass", "lead", "stab", "pad", "drums", "effects", "mix"];
const ORDER: [usize; 6] = [3, 4, 2, 5, 0, 1];

struct Timed { mean: [f64; 7], most: [f64; 7], whole: f64, longest: f64, jobs: [f64; JOBS], sum: f64, idle: f64, half: u32, slim: u32, shed: u32 }

fn both_cores(took: &[f64; 7]) -> f64 {
    let mut busy = [0.0f64; 2];
    for part in ORDER { let core = usize::from(busy[1] < busy[0]); busy[core] += took[part]; }
    busy[0].max(busy[1]) + took[6]
}

const JOBS: usize = 19;
const STYLES: u32 = 11;
const TRACK_OF: [usize; JOBS] = [4, 3, 6, 2, 3, 5, 0, 1, 4, 4, 4, 2, 2, 2, 2, 3, 3, 3, 4];

const CHOSEN: u32 = 0;
const SETTLED: u32 = 1;
const CHANGING: u32 = 2;
const HELD: u32 = 3;
const HELD_BRIGHT: u32 = 4;
const BRIGHT: u32 = 5;
const MOVING: u32 = 6;
const MOVING_ALONE: u32 = 7;
const JUMPS: u32 = 8;
const HANDS_IDLE: u32 = 35;
const HANDS_MOVE: u32 = 195;
const HANDS_PRESS: u32 = 381;
const SCENES: [(u32, u32, u32); 9] = [(0, HANDS_IDLE, HANDS_IDLE), (3, HANDS_IDLE, HANDS_IDLE), (2, 80, 80), (2, 126, 126), (2, 80, 275), (1, 80, 80), (1, 126, 126), (1, 80, 275), (1, HANDS_MOVE, HANDS_MOVE)];
const SCENE_SETS: u32 = 10;
const WHEN: [&str; 9] = [" just chosen", "", " changing", " held first", " held first, bright", " bright", " 96 moves, every note, every shared effect", " 96 moves, loops alone", " 16 loops to rest and back in one block"];

fn sounds(c: &mut Chip, style: u32, block: u32, drums: u32, way: u32) {
    let changes = way == CHANGING;
    if way == JUMPS {
        if block % 60 == 0 { c.call("bench_loops_play", &[drums]); }
        if block % 40 == 20 { c.call("bench_jump", &[block / 40 & 1]); }
        c.call("bench_beside", &[if block % 40 == 20 { HANDS_PRESS } else { HANDS_MOVE }]);
        return;
    }
    if way == MOVING || way == MOVING_ALONE {
        if block % 60 == 0 { c.call("bench_loops_play", &[drums]); }
        if way == MOVING && block % 120 == 30 { c.call("bench_notes", &[drums]); }
        c.call("bench_moves", &[block]);
        return;
    }
    if way == HELD || way == HELD_BRIGHT {
        if block % 120 == 0 { if block > 0 { c.call("bench_strike", &[block / 120 - 1]); } c.call("bench_drums", &[drums]); }
        return;
    }
    if changes && block % 120 == 0 { c.call("bench_kit", &[(style + block / 120 + 1) % STYLES]); }
    if changes && block % 120 == 60 { c.call("bench_sounds", &[(style + block / 120 + 1) % STYLES]); }
    let later = block / 120 * 4;
    if block % 120 == 0 { c.call("bench_notes", &[if later == 0 { drums } else { 0 }]); }
    if later > 0 && block % 120 == later { c.call("bench_drums", &[drums]); }
}

fn block(c: &mut Chip, each: &mut [f64; JOBS]) -> (f64, f64) {
    c.call("bench_look", &[0, 20]);
    let beside = f64::from(c.cpu.regs[0]);
    let starts = c.call("bench_early", &[]);
    let taking = c.call("bench_take", &[1]);
    let first = c.cpu.regs[0];
    let mut busy = c.call("bench_job", &[first, 1]);
    each[first as usize] = busy;
    let ready = starts + taking + busy + 0.35;
    let mut open: Vec<(f64, u32, u32)> = vec![(ready, 1, first)];
    let went = starts + beside + c.call("bench_begin", &[]);
    let mut clock = [went, ready.max(went)];
    let mut over = [false; 2];
    while !(over[0] && over[1]) {
        let core = if over[0] { 1 } else if over[1] { 0 } else { usize::from(clock[1] < clock[0]) };
        open.retain(|&(when, who, job)| { if when <= clock[core] { c.call("bench_did", &[who, job]); false } else { true } });
        let took = c.call("bench_take", &[core as u32]);
        let job = c.cpu.regs[0];
        clock[core] += took;
        if job == JOBS as u32 { over[core] = true; continue; }
        if job > JOBS as u32 { clock[core] = open.iter().map(|x| x.0).fold(f64::MAX, f64::min).max(clock[core]); continue; }
        let long = c.call("bench_job", &[job, core as u32]);
        each[job as usize] = long;
        busy += long;
        clock[core] += long + 0.35;
        open.push((clock[core], core as u32, job));
    }
    for (_, who, job) in open { c.call("bench_did", &[who, job]); }
    (clock[0].max(clock[1]) - beside, busy)
}

fn shared(c: &mut Chip, style: u32, busy: u32, drums: u32, way: u32) -> Timed {
    c.counting = false;
    let first = way == HELD || way == HELD_BRIGHT;
    c.call("bench_setup", &[style, if first { 0 } else { busy }]);
    if way == HELD_BRIGHT || way == BRIGHT { c.call("bench_brighter", &[]); }
    if way == MOVING || way == MOVING_ALONE { c.call("bench_beside", &[HANDS_MOVE]); }
    if way == MOVING { c.call("bench_shared", &[127]); }
    let mut each = [0.0; JOBS];
    if way != CHOSEN {
        c.call("bench_notes", &[0]);
        for _ in 0..1000 { block(c, &mut each); c.call("bench_mix", &[]); }
    }
    if first { c.call("bench_busy", &[busy]); }
    let mut t = Timed { mean: [0.0; 7], most: [0.0; 7], whole: 0.0, longest: 0.0, jobs: [0.0; JOBS], sum: 0.0, idle: 0.0, half: 0, slim: 0, shed: 0 };
    const BLOCKS: u32 = 360;
    for number in 0..BLOCKS {
        sounds(c, style, number, drums, way);
        let (end, worked) = block(c, &mut each);
        let mix = c.call("bench_mix", &[]);
        let mut took = [0.0; 7];
        for job in 0..JOBS { took[TRACK_OF[job]] += each[job]; t.jobs[job] = t.jobs[job].max(each[job]); }
        took[6] += mix;
        for part in 0..7 { t.mean[part] += took[part] / BLOCKS as f64; t.most[part] = t.most[part].max(took[part]); }
        let long = end + mix;
        if long > t.longest { (t.longest, t.sum, t.idle) = (long, worked + mix, 2.0 * end - worked); }
        c.call("bench_look", &[0, 11]);
        t.half += u32::from(c.cpu.regs[0] & 15 != 0);
        t.slim += u32::from(c.cpu.regs[0] & 48 != 0);
        c.call("bench_look", &[0, 10]);
        t.shed = c.cpu.regs[0];
        t.whole += long / BLOCKS as f64;
    }
    t
}

fn random(c: &mut Chip, seed: u32, scene: u32, out: &mut String) -> (f64, f64) {
    let (moving, usual, press) = SCENES[scene as usize];
    let (mut each, mut most, mut under) = ([0.0; JOBS], 0.0f64, 0.0f64);
    let cell = BASE + SIZE as u32 - (8 << 10);
    c.memory.write32(cell, seed);
    for number in 0..(if moving == 3 { 2100 } else { 700u32 }) {
        c.call("bench_random", &[cell, u32::from(number == 0), moving, number]);
        let beside = if number % 100 == 50 { press } else { usual };
        c.call("bench_beside", &[beside]);
        let (end, _) = block(c, &mut each);
        let mut look = |t: u32, w: u32| { c.call("bench_look", &[t, w]); c.cpu.regs[0] };
        let (seen, lost) = (look(0, 9), look(0, 21));
        *out += &format!("{seed} {number} {} {} ", look(0, 10), look(0, 11));
        let rows: Vec<String> = (0..5).map(|t| (0..9).chain(12..20).map(|w| look(t, w).to_string()).collect::<Vec<_>>().join(" ")).collect();
        let mix = c.call("bench_mix", &[]);
        let mut took = [0.0; 7];
        for job in 0..JOBS { took[TRACK_OF[job]] += each[job]; }
        took[6] += mix;
        *out += &format!("{seen} {:.1} {beside} {scene} {} | {} | {}\n", end + mix, lost, took.iter().map(|x| format!("{x:.1}")).collect::<Vec<_>>().join(" "), rows.join(" | "));
        most = most.max(end + mix);
        under = under.max(end + mix - f64::from(seen));
    }
    (most, under)
}

struct Look { part: usize, over: f64 }

fn play(c: &mut Chip, style: u32, busy: u32, drums: u32, way: u32, counted: bool, look: &Option<Look>) -> Timed {
    let (settled, changes) = (way != CHOSEN, way == CHANGING);
    c.counting = false;
    if look.is_none() { return shared(c, style, busy, drums, way); }
    c.call("bench_setup", &[style, busy]);
    if settled {
        c.call("bench_notes", &[0]);
        for _ in 0..1000 { for part in 0..5 { c.call("bench_track", &[part]); } c.call("bench_effects", &[]); c.call("bench_mix", &[]); }
    }
    let mut t = Timed { mean: [0.0; 7], most: [0.0; 7], whole: 0.0, longest: 0.0, jobs: [0.0; JOBS], sum: 0.0, idle: 0.0, half: 0, slim: 0, shed: 0 };
    const BLOCKS: u32 = 360;
    for block in 0..BLOCKS {
        c.counting = false;
        if changes && block % 120 == 0 { c.call("bench_kit", &[(style + block / 120 + 1) % STYLES]); }
        if changes && block % 120 == 60 { c.call("bench_sounds", &[(style + block / 120 + 1) % STYLES]); }
        let later = block / 120 * 4;
        if block % 120 == 0 { c.call("bench_notes", &[if later == 0 { drums } else { 0 }]); }
        if later > 0 && block % 120 == later { c.call("bench_drums", &[drums]); }
        c.counting = counted;
        let mut took = [0.0; 7];
        for part in 0..7 {
            let kept = look.as_ref().filter(|l| counted && l.part == part).map(|l| (l.over, c.spent.clone(), c.times.clone()));
            c.counting = counted && (look.is_none() || kept.is_some());
            took[part] = match part { 0..=4 => c.call("bench_track", &[part as u32]), 5 => c.call("bench_effects", &[]), _ => c.call("bench_mix", &[]) };
            if let Some((over, spent, times)) = kept {
                print!("{:.0} ", took[part]);
                if took[part] < over { (c.spent, c.times) = (spent, times); }
            }
            t.mean[part] += took[part] / BLOCKS as f64;
            t.most[part] = t.most[part].max(took[part]);
        }
        let long = both_cores(&took);
        t.whole += long / BLOCKS as f64;
        t.longest = t.longest.max(long);
    }
    t
}

fn written(lines: &str, spent: &[u64], times: &[u64]) -> String {
    let all: u64 = spent.iter().sum();
    let mut out = String::new();
    for line in std::fs::read_to_string(lines).unwrap().lines() {
        let at = line.trim_start().split(':').next().and_then(|x| u32::from_str_radix(x, 16).ok()).filter(|x| *x >= BASE && *x < BASE + SIZE as u32 && line.contains(':') && !line.trim_end().ends_with(">:"));
        match at {
            Some(x) if spent[(x - BASE) as usize / 2] > 0 => { let i = (x - BASE) as usize / 2; out += &format!("{:7.3} {:9} {line}\n", 100.0 * spent[i] as f64 / all as f64, times[i]); }
            _ => out += &format!("{:17} {line}\n", ""),
        }
    }
    out
}

fn told(c: &Chip, names: &HashMap<String, u32>) {
    let mut at: Vec<(u32, &String)> = names.iter().filter(|(n, a)| **a >= BASE && !n.starts_with('.')).map(|(n, a)| (*a, n)).collect();
    at.sort();
    let mut sums: Vec<(u64, &String)> = at.iter().enumerate().map(|(i, (from, name))| {
        let end = at.get(i + 1).map_or(BASE + SIZE as u32, |x| x.0);
        (c.spent[((from - BASE) / 2) as usize..((end - BASE) / 2) as usize].iter().sum(), *name)
    }).collect();
    sums.sort_by(|a, b| b.0.cmp(&a.0));
    for (ticks, name) in sums.iter().take(24) { println!("moving costs {:.1} us a block in {name}", *ticks as f64 / TICKS_A_MICROSECOND / 360.0); }
}

fn main() {
    let a: Vec<String> = std::env::args().collect();
    let image = std::fs::read(&a[1]).unwrap();
    let names: HashMap<String, u32> = std::fs::read_to_string(&a[2]).unwrap().lines().filter_map(|l| {
        let w: Vec<&str> = l.split_whitespace().collect();
        Some((w.last()?.to_string(), u32::from_str_radix(w.first()?, 16).ok()?))
    }).collect();
    if a.len() == 8 && a[5] == "random" {
        let (first, sets) = (a[6].parse::<u32>().unwrap(), a[7].parse::<u32>().unwrap());
        let next = std::sync::atomic::AtomicU32::new(0);
        let kept = std::sync::Mutex::new(vec![]);
        std::thread::scope(|s| for _ in 0..std::thread::available_parallelism().map_or(4, |n| n.get()) { s.spawn(|| loop {
            let seed = next.fetch_add(1, std::sync::atomic::Ordering::Relaxed);
            if seed >= sets { break; }
            let mut out = String::new();
            let scene = (seed + 9 * SCENE_SETS).saturating_sub(sets) / SCENE_SETS;
            let set = if scene > 0 { sets - 8 * SCENE_SETS + seed % SCENE_SETS } else { seed };
            let r = random(&mut chip(&image, &names), 1000 + 7919 * (first + set), scene, &mut out);
            kept.lock().unwrap().push((r, out));
        }); });
        let all = kept.into_inner().unwrap();
        let mut out = String::new();
        for (_, o) in &all { out += o; }
        std::fs::write(&a[4], out).unwrap();
        println!("random {} sets of 700 blocks: longest {:.0} us, count too low by at most {:.0} us", all.len(), all.iter().map(|x| x.0.0).fold(0.0, f64::max), all.iter().map(|x| x.0.1).fold(-999.0, f64::max));
        return;
    }
    let given: Vec<f64> = a.iter().skip(5).map(|x| x.parse().unwrap()).collect();
    let look = (given.len() == 5).then(|| Look { part: given[3] as usize, over: given[4] });
    let jobs: Vec<(u32, u32, u32, u32)> = if look.is_some() { vec![(given[0] as u32, given[1] as u32, given[2] as u32, SETTLED)] } else {
        (0..STYLES).map(|s| (s, 1, 4, SETTLED)).chain((0..6).map(|s| (s, 1, 12, SETTLED))).chain([(0, 0, 0, SETTLED)]).chain((0..6).map(|s| (s, 2, 12, SETTLED))).chain((0..6).map(|s| (s, 1, 4, CHOSEN))).chain((0..6).map(|s| (s, 2, 12, CHANGING))).chain((0..STYLES).map(|s| (s, 2, 12, HELD))).chain((0..STYLES).map(|s| (s, 1, 4, HELD))).chain((0..STYLES).map(|s| (s, 2, 12, HELD_BRIGHT))).chain((0..STYLES).map(|s| (s, 2, 12, BRIGHT))).chain((0..STYLES).map(|s| (s, 1, 4, BRIGHT))).chain((0..STYLES).map(|s| (s, 1, 12, MOVING_ALONE))).chain((0..STYLES).map(|s| (s, 1, 12, MOVING))).chain((0..STYLES).map(|s| (s, 1, 12, JUMPS))).collect()
    };
    for (name, slots, each) in [("no loop shaped", 0u32, 0u32), ("16 loops, GATE each", 16, 2), ("16 loops, one effect each, all kinds", 16, 256), ("16 loops, three effects each", 16, 0b1000011), ("16 loops and 5 live, all eight each", 21, 255)] {
        let mut c = chip(&image, &names);
        c.call("bench_setup", &[0, 0]);
        c.call("bench_shape", &[slots, each]);
        for at in 0..100 { c.call("bench_shapes", &[21, at]); }
        let took: Vec<f64> = (0..2194).map(|at| c.call("bench_shapes", &[21, at])).collect();
        println!("shapes, {name}: {:.1} us a block, most {:.1}", took.iter().sum::<f64>() / took.len() as f64, took.iter().copied().fold(0.0, f64::max));
    }
    for (name, which) in [("none", 0u32), ("press, strike, puff, bend", 1), ("band", 2), ("squelch", 4), ("vary, wander, grow", 8), ("vowel", 16), ("all", 31), ("dials of a loop", 32), ("dirt", 64)] {
        let mut c = chip(&image, &names);
        c.call("bench_setup", &[4, 0]);
        c.call("bench_fields", &[which]);
        c.call("bench_notes", &[0]);
        let mut took = [0.0f64; 4];
        for _ in 0..300 { for part in 0..4 { took[part as usize] += c.call("bench_track", &[part]) / 300.0; } }
        println!("fields, {name}: bass {:.1} lead {:.1} stab {:.1} pad {:.1} us, one, one, four and five voices", took[0], took[1], took[2], took[3]);
    }
    for (name, which) in [("none", 0u32), ("shimmer", 1), ("noise", 2), ("filter over all", 4), ("low cut", 8), ("pump", 16), ("chop", 32), ("cloud", 64), ("all", 127)] {
        let mut c = chip(&image, &names);
        c.call("bench_setup", &[2, 1]);
        c.call("bench_shared", &[which]);
        c.call("bench_notes", &[4]);
        let (mut effects, mut mix) = (0.0, 0.0);
        for number in 0..300 { for part in 0..5 { c.call("bench_track", &[part]); } let long = c.call("bench_effects", &[]); let end = c.call("bench_mix", &[]); if number >= 100 { effects += long / 200.0; mix += end / 200.0; } }
        println!("shared, {name}: effects {effects:.1} us, mix {mix:.1} us");
    }
    let mut moving = String::new();
    for (name, which) in [("nothing", 32u32), ("filter", 0), ("delay", 1), ("reverb", 2), ("decay", 3), ("drive", 4), ("all five", 5)] {
        let mut c = chip(&image, &names);
        c.call("bench_setup", &[0, 0]);
        c.call("bench_loops_play", &[12]);
        let mut took = [0.0f64; 5];
        for at in 0..360 {
            if at % 60 == 0 { c.call("bench_loops_play", &[12]); }
            c.call("bench_move", &[at, which]);
            c.counting = which == 5;
            for part in 0..5 { took[part as usize] += c.call("bench_track", &[part]) / 360.0; }
            c.counting = false;
            c.call("bench_effects", &[]);
            c.call("bench_mix", &[]);
        }
        if which == 5 { told(&c, &names); moving = written(&a[3], &c.spent, &c.times) + "\n=== ordinary set\n"; }
        println!("moving on 16 loops, {name}: bass {:.1} lead {:.1} stab {:.1} pad {:.1} drums {:.1} us", took[0], took[1], took[2], took[3], took[4]);
    }
    for (name, on) in [("room", 0u32), ("spring", 1)] {
        let mut c = chip(&image, &names);
        c.call("bench_setup", &[2, 1]);
        c.call("bench_spring", &[on]);
        c.call("bench_notes", &[4]);
        let mut took = 0.0;
        for number in 0..300 { for part in 0..5 { c.call("bench_track", &[part]); } let long = c.call("bench_effects", &[]); if number >= 100 { took += long / 200.0; } c.call("bench_mix", &[]); }
        println!("effects with the {name}: {took:.1} us");
    }
    let next = std::sync::atomic::AtomicUsize::new(0);
    let kept: Vec<_> = jobs.iter().map(|_| std::sync::Mutex::new(None)).collect();
    std::thread::scope(|s| for _ in 0..std::thread::available_parallelism().map_or(4, |n| n.get()) { s.spawn(|| loop {
        let i = next.fetch_add(1, std::sync::atomic::Ordering::Relaxed);
        if i >= jobs.len() { break; }
        let (style, busy, drums, way) = jobs[i];
        let mut c = chip(&image, &names);
        let r = play(&mut c, style, busy, drums, way, i == 0, &look);
        *kept[i].lock().unwrap() = Some((r, c.spent, c.times));
    }); });
    let done: Vec<_> = kept.into_iter().map(|x| x.into_inner().unwrap().unwrap()).collect();
    let mut ordinary = 0;
    let mut worst: HashMap<(u32, bool), f64> = HashMap::new();
    for ((style, busy, drums, way), (t, ..)) in jobs.iter().zip(&done) {
        let most = worst.entry((*way, *drums > 4)).or_insert(0.0);
        *most = most.max(t.longest);
        let when = WHEN[*way as usize];
        let text: Vec<String> = (0..7).map(|i| format!("{} {:.0}/{:.0}", PARTS[i], t.mean[i], t.most[i])).collect();
        println!("chip style {style} busy {busy} drums {drums:2}{when}: {} | all {:.0} us, both cores {:.0}/{:.0} us of 725.6; in the longest block {:.0} us of work, {:.0} us of taking and waiting", text.join(", "), t.mean.iter().sum::<f64>(), t.whole, t.longest, t.sum, t.idle);
        if t.half + t.slim + t.shed > 0 { println!("gave way: {} tails, {} blocks at half the rate, {} with thinner stacks", t.shed, t.half, t.slim); }
        if *drums == 4 && (*way == SETTLED || *way == HELD) { ordinary += t.half + t.slim + t.shed; }
        println!("jobs {}", t.jobs.iter().map(|x| format!("{x:.0}")).collect::<Vec<_>>().join(" "));
    }
    println!("chip worst {:.0} us with 4 drums, {:.0} with 12, {:.0} just chosen, {:.0} as kit and sounds change, aim 362", worst.get(&(SETTLED, false)).unwrap_or(&0.0), worst.get(&(SETTLED, true)).unwrap_or(&0.0), worst.get(&(CHOSEN, false)).unwrap_or(&0.0), worst.get(&(CHANGING, true)).unwrap_or(&0.0));
    for (way, many, name) in [(HELD, false, "chords held first, then all on, 4 drums"), (HELD, true, "chords held first, then all on, 12 drums"), (HELD_BRIGHT, true, "the same with bright sounds"), (BRIGHT, false, "bright sounds, 4 drums"), (BRIGHT, true, "bright sounds, 12 drums"), (MOVING_ALONE, true, "16 loops with 96 moves, 12 drums, before 195 of the controls"), (MOVING, true, "the same with every note and every shared effect"), (JUMPS, true, "16 loops to rest and back in one block, 12 drums")] { if let Some(t) = worst.get(&(way, many)) { println!("chip worst {t:.0} us {name}"); } }
    let (spent, times) = (&done[0].1, &done[0].2);
    std::fs::write(&a[4], moving + &written(&a[3], spent, times)).unwrap();
    println!("ordinary heavy sets gave way {ordinary} times");
    if ordinary > 0 { std::process::exit(1); }
}

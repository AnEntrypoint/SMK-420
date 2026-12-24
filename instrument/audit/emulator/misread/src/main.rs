use fm1_core::{Bus, Jumps};
use fm1_soc::flaky::{FlakyCore1, Seen};
use fm1_soc::machine::LoopSkip;
use smk37::keyboard::Keyboard;
use smk37_audit::*;
use std::collections::{BTreeMap, BTreeSet};
use std::fmt::Write as _;
use std::io::Write as _;
use std::panic::{catch_unwind, panic_any, AssertUnwindSafe};
use std::sync::mpsc::{sync_channel, SyncSender};

const RAM: u32 = 0x01C0_0000;
const JUMPS_BEFORE_THE_HALT: u64 = 400;
const EVERY_CALL_FOR: u64 = 3000;
const THEN_EVERY: u64 = 200;
const SEEN_BIT: u32 = 21;

struct Halted;

struct Tour<'a> { calls: u64, each: &'a mut dyn FnMut(&mut Keyboard, u64) }

impl Tour<'_> {
    fn wait(&mut self, k: &mut Keyboard, ms: u64) {
        let until = k.microseconds() + ms * 1000;
        while k.microseconds() < until {
            self.calls += 1;
            let went = k.m.run(1000);
            (self.each)(k, self.calls);
            if went.is_err() { panic_any(Halted); }
            k.m.soc.usb.events.clear();
            k.m.soc.usb.midi_take();
        }
    }

    fn sounds(&mut self, k: &mut Keyboard, channel: u8, note: u8) -> u32 {
        k.forget();
        k.send(&[0x90 | channel, note, 110]);
        self.wait(k, 300);
        k.send(&[0x80 | channel, note, 0]);
        let peak = k.loudest();
        self.wait(k, 200);
        peak
    }

    fn parts(&mut self, k: &mut Keyboard) -> Vec<u32> { [(0, 60), (1, 60), (2, 60), (3, 36), (4, 36)].iter().map(|&(c, n)| self.sounds(k, c, n)).collect() }

    fn as_judged(&mut self, k: &mut Keyboard) {
        self.wait(k, 3000);
        random_playing_with(k, &mut Dice(5), 15_000, &mut |k, ms| self.wait(k, ms), &mut |_, _| {});
        self.wait(k, 12_400);
        self.parts(k);
    }
}

struct Stage { package: Vec<u8>, folder: String, all: Vec<Listed> }

impl Stage {
    fn on(&self, label: &str) -> Keyboard {
        let mut k = Keyboard::on(&self.package, label, &self.folder, false, None);
        k.m.soc.cpu1_survives = true;
        k
    }
    fn code(&self, at: u32) -> String { named(&self.all, at, true) }
    fn data(&self, at: u32) -> String { if within(&self.all, at, true).is_some() { self.code(at) } else { named(&self.all, at, false) } }
    fn symbol(&self, name: &str) -> u32 { at_of(&self.all, name).unwrap_or_else(|| panic!("no symbol {name}")) }
}

fn told(s: &Stage, m: &Seen) -> String {
    format!("load {} at cycle {}: {} bytes at {:#010x} ({}), right {:#010x}, read {:#010x}, code from {} on, next instruction {} ({:#010x})", m.load, m.cycle, m.size, m.addr, s.data(m.addr), m.right, m.wrong, s.code(m.from), s.code(m.after), m.after)
}

fn registers(k: &Keyboard, core: usize) -> String {
    let Some(c) = (if core == 0 { Some(&k.m.cpu) } else { k.m.cpu1.as_ref() }) else { return "not running".into() };
    format!("pc {:#010x} rets {:#010x} sp {:#010x} ssp {:#010x} usp {:#010x} levels {:?}\n    r0..r15 {}", c.pc, c.rets, c.sp, c.get_ssp(), c.get_usp(), c.irq_levels, c.regs.iter().map(|r| format!("{r:08x}")).collect::<Vec<_>>().join(" "))
}

fn memory(k: &Keyboard) -> Vec<u8> { (0..k.m.soc.ram.len() as u32).map(|at| k.m.soc.ram.read8(at)).collect() }

fn word_of(ram: &[u8], at: usize) -> u32 { u32::from_le_bytes(ram[at..at + 4].try_into().unwrap()) }

fn far_enough(call: u64, first: u64) -> bool { call >= first && (call < first + EVERY_CALL_FOR || (call - first) % THEN_EVERY == 0) }

struct Found { halted: Option<(u64, String)>, first: Option<u64>, seen: Vec<Seen> }

fn finds(s: &Stage, rate: f64, seed: u64) -> Found {
    let mut k = s.on("finds");
    k.m.soc.flaky_core1 = Some(FlakyCore1::new(rate, seed));
    let (mut first, mut last) = (None, 0);
    let mut each = |k: &mut Keyboard, call: u64| {
        last = call;
        if first.is_none() && k.m.soc.flaky_core1.as_ref().is_some_and(|f| !f.seen.is_empty()) { first = Some(call); }
    };
    let went = catch_unwind(AssertUnwindSafe(|| Tour { calls: 0, each: &mut each }.as_judged(&mut k)));
    println!("first pass: {last} calls of run, halted {:?}, core 1's fault {:?}, {} resets, {} loads", k.m.halted(), k.m.soc.cpu1_fault, k.m.soc.resets, k.m.soc.flaky_core1.as_ref().unwrap().loads);
    if went.is_err() && k.m.halted().is_none() { panic!("the tour stopped by itself"); }
    Found { halted: k.m.halted().map(|why| (last, why.to_string())), first, seen: k.m.soc.flaky_core1.as_ref().unwrap().seen.clone() }
}

fn wild(s: &Stage, stores: &[(u32, u32, u32, u32)]) -> String {
    let mut by: BTreeMap<(String, String), (u32, u32, u32, u32, u32)> = BTreeMap::new();
    for &(at, addr, _, value) in stores {
        let code = within(&s.all, at, true).map_or(format!("{at:#x}"), |f| f.name.clone());
        let data = within(&s.all, addr, false).map_or(format!("{:#x} and on", addr & !0xFFF), |d| d.name.clone());
        let e = by.entry((code, data)).or_insert((0, addr, addr, value, at));
        e.0 += 1;
        e.1 = e.1.min(addr);
        e.2 = e.2.max(addr);
    }
    let mut text = String::new();
    for ((code, data), (count, low, high, value, at)) in by { writeln!(text, "    {code} -> {data}: {count} stores, {low:#010x} to {high:#010x}, first value {value:#010x} by {at:#010x}").unwrap(); }
    text
}

fn retells(s: &Stage, first: u64, halt: Option<u64>, seen_rate: (f64, u64), to: SyncSender<Option<Vec<u8>>>) -> String {
    let mut text = String::new();
    let mut k = s.on(if seen_rate.0 > 0.0 { "misreads" } else { "reads right" });
    k.m.soc.flaky_core1 = Some(FlakyCore1::new(seen_rate.0, seen_rate.1));
    let steps_from = halt.map_or(u64::MAX, |h| h.saturating_sub(JUMPS_BEFORE_THE_HALT).max(first + 1));
    let faulty = seen_rate.0 > 0.0;
    let mut each = |k: &mut Keyboard, call: u64| {
        if halt.is_some_and(|h| call > h + 1) || (halt.is_none() && call > first + 400_000) { panic_any(Halted); }
        if far_enough(call, first) || halt.is_some_and(|h| call + 40 >= h) { let _ = to.send(Some(memory(k))); }
        if !faulty { return; }
        if call == first {
            k.m.soc.flaky_core1.as_mut().unwrap().stores = Some(vec![]);
            if let Some(c1) = k.m.cpu1.as_mut() { c1.jumps = Some(Jumps::default()); }
        }
        if call == first + EVERY_CALL_FOR {
            let stores = k.m.soc.flaky_core1.as_mut().unwrap().stores.take().unwrap_or_default();
            writeln!(text, "  core 1 stored in the {EVERY_CALL_FOR} calls after the misread:\n{}", wild(s, &stores)).unwrap();
        }
        if call == steps_from {
            k.m.soc.loop_skip = LoopSkip::new(false);
            k.m.cpu.jumps = Some(Jumps::default());
        }
    };
    let went = catch_unwind(AssertUnwindSafe(|| Tour { calls: 0, each: &mut each }.as_judged(&mut k)));
    let _ = to.send(None);
    if !faulty { return text; }
    if let Some(stores) = k.m.soc.flaky_core1.as_mut().unwrap().stores.take() { writeln!(text, "  core 1 stored from the misread to the end, {} stores:\n{}", stores.len(), wild(s, &stores)).unwrap(); }
    writeln!(text, "second pass: stopped {}, halted {:?}, {} resets, core 1's fault {:?}", went.is_err(), k.m.halted(), k.m.soc.resets, k.m.soc.cpu1_fault).unwrap();
    for core in 0..2 {
        writeln!(text, "  core {core}: {}", registers(&k, core)).unwrap();
        let (pc, sp, jumps) = {
            let Some(c) = (if core == 0 { Some(&k.m.cpu) } else { k.m.cpu1.as_ref() }) else { continue };
            (c.pc, c.sp, c.jumps.clone())
        };
        writeln!(text, "    at {}", s.code(pc)).unwrap();
        if let Some(jumps) = jumps {
            for (from, to, sp, times) in jumps.list.iter().rev().take(64).rev() { writeln!(text, "    {} ({from:#010x}) -> {} ({to:#010x}), sp {sp:#010x}{}", s.code(*from), s.code(*to), if *times > 1 { format!(", {times} times") } else { String::new() }).unwrap(); }
        }
        for i in 0..80u32 {
            let at = (sp & !3).wrapping_sub(128).wrapping_add(4 * i);
            if !(RAM..RAM + 0x7FF00).contains(&at) { continue; }
            let word = k.word(at);
            if word != 0 { writeln!(text, "    stack {at:#010x} (sp{:+}) = {word:08x}{}", at.wrapping_sub(sp) as i32, within(&s.all, word, true).map(|f| format!(" {}+{:#x}", f.name, word - f.at)).unwrap_or_default()).unwrap(); }
        }
    }
    text
}

fn replay(s: &Stage, rate: f64, seed: u64) {
    let found = finds(s, rate, seed);
    for m in &found.seen { println!("  misread, {}", told(s, m)); println!("    core 1 after it: sp {:#010x} rets {:#010x} r0..r15 {}", m.sp, m.rets, m.regs.iter().map(|r| format!("{r:08x}")).collect::<Vec<_>>().join(" ")); }
    let Some(first) = found.first else { println!("no misread at all"); return };
    let halt = found.halted.as_ref().map(|h| h.0);
    println!("the first misread fell in call {first}, the halt in {halt:?}");
    let (text, spread) = std::thread::scope(|scope| {
        let (to_a, a) = sync_channel(1);
        let (to_b, b) = sync_channel(1);
        let wrong = scope.spawn(move || retells(s, first, halt, (rate, seed), to_a));
        let right = scope.spawn(move || retells(s, first, halt, (0.0, seed), to_b));
        let mut spread = String::new();
        let (mut known, mut lines, mut rounds): (BTreeSet<usize>, usize, u64) = (BTreeSet::new(), 0, 0);
        while let (Ok(Some(a)), Ok(Some(b))) = (a.recv(), b.recv()) {
            rounds += 1;
            let mut by: BTreeMap<String, (usize, usize, u32, u32)> = BTreeMap::new();
            for at in (0..a.len() - 3).step_by(4) {
                let (wrong, right) = (word_of(&a, at), word_of(&b, at));
                if wrong == right || !known.insert(at) { continue; }
                let name = within(&s.all, RAM + at as u32, false).map_or(format!("{:#010x} and on", (RAM + at as u32) & !0xFF), |d| d.name.clone());
                by.entry(name).or_insert((0, at, wrong, right)).0 += 1;
            }
            for (name, (count, at, wrong, right)) in by {
                lines += 1;
                if lines <= 400 { writeln!(spread, "  look {rounds}: {name}, {count} words newly differ, first {:#010x} ({}): {wrong:08x} instead of {right:08x}", RAM + at as u32, s.data(RAM + at as u32)).unwrap(); }
            }
        }
        drop((a, b));
        let _ = right.join();
        (wrong.join().expect("the second pass"), spread)
    });
    println!("where memory differs from a run that reads right, look by look (each call for {EVERY_CALL_FOR}, then every {THEN_EVERY}):\n{spread}");
    println!("{text}");
}

extern "C" {
    fn fork() -> i32;
    fn waitpid(which: i32, status: *mut i32, options: i32) -> i32;
    fn _exit(code: i32) -> !;
}

fn apart(work: impl FnOnce()) -> i32 {
    std::io::stdout().flush().unwrap();
    let child = unsafe { fork() };
    assert!(child >= 0, "no room for another process");
    if child == 0 {
        let went = catch_unwind(AssertUnwindSafe(work));
        unsafe { _exit(if went.is_ok() { 0 } else { 3 }) }
    }
    child
}

fn one_ends() -> i32 {
    let mut status = 0;
    unsafe { waitpid(-1, &mut status, 0) }
}

#[derive(Clone)]
struct Place { nth: u64, pc: u32, addr: u32, size: u32, value: u32, moment: usize }

const MOMENTS: [&str; 6] = ["chords and drums held", "as notes and drums start", "random playing, 1", "random playing, 2", "quiet", "random playing, 3"];
const WINDOW_CALLS: u64 = 9000;

fn moment(s: &Stage, which: usize) -> Keyboard {
    let mut k = s.on("sweep");
    k.m.soc.flaky_core1 = Some(FlakyCore1::new(0.0, 1));
    let mut nothing = |_: &mut Keyboard, _: u64| {};
    let mut tour = Tour { calls: 0, each: &mut nothing };
    tour.wait(&mut k, 2500);
    let notes = [[0x90, 36, 120], [0x91, 60, 120], [0x91, 64, 120], [0x92, 60, 120], [0x92, 64, 120], [0x92, 67, 120], [0x92, 71, 120], [0x93, 48, 120], [0x93, 55, 120], [0x93, 60, 120], [0x93, 64, 120], [0x93, 67, 120]];
    match which {
        0 | 1 => {
            if which == 0 { for note in notes { k.send(&note); } tour.wait(&mut k, 700); }
            if which == 1 { for note in notes { k.send(&note); } }
            for drum in 0..12 { k.send(&[0x94, 36 + drum, 120]); }
            tour.wait(&mut k, if which == 0 { 60 } else { 1 });
        }
        4 => tour.wait(&mut k, 500),
        _ => random_playing_with(&mut k, &mut Dice(which as u64 + 40), 3500, &mut |k, ms| tour.wait(k, ms), &mut |_, _| {}),
    }
    k
}

const BAD_ENDS: &str = include_str!("../bad.txt");
const LIKE_ONE_BAD_END: usize = 8;

struct Bad { moment: usize, function: String, pc: u32, size: u32, nth: u64, value: u32, mask: u32, silent: bool }

fn bad_ends(which: usize) -> Vec<Bad> {
    let all = BAD_ENDS.lines().map(|line| {
        let w: Vec<&str> = line.split(' ').collect();
        let n = |i: usize| w[i].parse::<u64>().expect("a number in bad.txt");
        Bad { moment: n(0) as usize, function: w[1].into(), pc: n(2) as u32, size: n(3) as u32, nth: n(4), value: n(5) as u32, mask: n(6) as u32, silent: w[7] == "silent" }
    });
    all.filter(|b| b.moment == which).collect()
}

fn like(s: &Stage, bad: &Bad, seen: &[Place], reads: &BTreeMap<String, u64>, dice: &mut Dice) -> (Vec<Place>, bool) {
    if let Some(same) = seen.iter().find(|p| p.nth == bad.nth && p.pc == bad.pc && p.value == bad.value) { return (vec![same.clone()], true); }
    let holds = |p: &&Place| p.size == bad.size && p.value == bad.value;
    let mut by: BTreeMap<u32, Vec<Place>> = BTreeMap::new();
    let within_it = |p: &&Place| within(&s.all, p.pc, true).is_some_and(|f| f.name == bad.function);
    for p in seen.iter().filter(holds).filter(within_it) { by.entry(p.pc).or_default().push(p.clone()); }
    let ran = reads.get(&bad.function).copied().unwrap_or(0);
    if by.is_empty() {
        for p in seen.iter().filter(holds) { by.entry(p.pc).or_default().push(p.clone()); }
        println!("  {:#x} is read nowhere any more in {}, where core 1 made {ran} reads{}; read at {} places elsewhere", bad.value, bad.function, if ran == 0 { ": NOT PROVEN, it did not run here" } else { "" }, by.len());
    }
    let mut found: Vec<Place> = by.into_values().map(|all| all[dice.roll(all.len() as u64) as usize].clone()).collect();
    for i in (1..found.len()).rev() { found.swap(i, dice.roll(i as u64 + 1) as usize); }
    found.truncate(LIKE_ONE_BAD_END);
    (found, ran > 0)
}

fn another_bit(place: &Place, dice: &mut Dice) -> u32 {
    let lane = 8 * (place.addr & 3);
    loop {
        let bit = dice.roll(8 * place.size as u64) as u32;
        if bit + lane != SEEN_BIT { return 1 << bit; }
    }
}

fn surveyed(s: &Stage, k: &mut Keyboard, which: usize) -> (Vec<Place>, Vec<Place>, BTreeMap<String, u64>) {
    let file = format!("{}/survey-{which}", s.folder);
    let child = apart(|| {
        let f = k.m.soc.flaky_core1.as_mut().unwrap();
        *f = FlakyCore1::new(0.0, 1);
        f.survey = Some(vec![]);
        k.m.cpu1.as_mut().expect("core 1 runs").jumps = Some(Jumps::default());
        for _ in 0..WINDOW_CALLS { k.m.run(1000).expect("it goes on"); }
        let all = k.m.soc.flaky_core1.as_mut().unwrap().survey.take().unwrap();
        let (mut times, mut text): (BTreeMap<(u32, u32), u32>, String) = (BTreeMap::new(), String::new());
        for (i, &(pc, addr, size, value)) in all.iter().enumerate() {
            let n = times.entry((pc, size)).or_insert(0);
            *n += 1;
            if n.is_power_of_two() { writeln!(text, "{} {pc} {addr} {size} {value} {n}", i + 1).unwrap(); }
        }
        let mut reads: BTreeMap<String, u64> = BTreeMap::new();
        for (&(pc, _), &n) in &times { if let Some(f) = within(&s.all, pc, true) { *reads.entry(f.name.clone()).or_insert(0) += n as u64; } }
        std::fs::write(format!("{file}-reads"), reads.iter().map(|(name, n)| format!("{n} {name}\n")).collect::<String>()).unwrap();
        std::fs::write(&file, text).unwrap();
    });
    assert_eq!(one_ends(), child);
    let mut dice = Dice(which as u64 + 7);
    let mut by: BTreeMap<(u32, u32), Vec<Place>> = BTreeMap::new();
    for line in std::fs::read_to_string(&file).expect("the survey").lines() {
        let n: Vec<u64> = line.split(' ').map(|x| x.parse().unwrap()).collect();
        by.entry((n[1] as u32, n[3] as u32)).or_default().push(Place { nth: n[0], pc: n[1] as u32, addr: n[2] as u32, size: n[3] as u32, value: n[4] as u32, moment: which });
    }
    let seen = by.values().flatten().cloned().collect();
    let reads = std::fs::read_to_string(format!("{file}-reads")).expect("the reads of each function");
    let reads = reads.lines().filter_map(|line| line.split_once(' ')).map(|(n, name)| (name.to_string(), n.parse().unwrap())).collect();
    (seen, by.into_values().map(|all| all[dice.roll(all.len() as u64) as usize].clone()).collect(), reads)
}

fn mask(place: &Place, round: usize) -> (u32, &'static str) {
    let lane = 8 * (place.addr & 3);
    let field = 1u32 << SEEN_BIT >> lane & [0, 0xFF, 0xFFFF, 0, u32::MAX][place.size as usize];
    match (round, place.size) {
        (0, 4) => (field, "bit 21"),
        (0, _) if field != 0 => (field, "bit 21"),
        (0, _) => (0, ""),
        (1, 1) => (0x80, "high"),
        (1, 2) => (0x4000, "high"),
        (1, _) => (0x4000_0000, "high"),
        (2, 1) => (0x01, "low"),
        (2, 2) => (0x02, "low"),
        (2, _) => (0x04, "low"),
        (_, 1) => (0x10, "middle"),
        (_, 2) => (0x100, "middle"),
        (_, _) => (0x1000, "middle"),
    }
}

const HEARD: u32 = 30;
const EARLY_WINDOWS: u64 = 30;
const WINDOW_MS: u64 = 50;
const A_SECOND_MS: u64 = 1000;
const WATCHED_MS: u64 = 12_000;
const MANY_LATE: u64 = 500;
const NEW_NOTES: [(u8, u8); 5] = [(0, 36), (1, 60), (2, 60), (3, 48), (4, 36)];

#[derive(Clone, Default)]
struct Usual { peaks: Vec<u32>, loudest: u32 }

impl Usual {
    fn wrong(&self, peaks: &[u32]) -> Option<&'static str> {
        if peaks.iter().zip(&self.peaks).any(|(&p, &u)| u >= HEARD && 2 * p < u) { return Some("silent"); }
        peaks.iter().zip(&self.peaks).any(|(&p, &u)| u >= HEARD && p > 3 * u).then_some("too loud")
    }
}

fn listed(numbers: &[u32]) -> String { numbers.iter().map(u32::to_string).collect::<Vec<_>>().join(" ") }

fn early(tour: &mut Tour, k: &mut Keyboard) -> Vec<u32> {
    (0..EARLY_WINDOWS).map(|window| {
        if window % 6 == 0 { for (channel, note) in NEW_NOTES { k.send(&[0x90 | channel, note, 110]); } }
        if window % 6 == 4 { for (channel, note) in NEW_NOTES { k.send(&[0x80 | channel, note, 0]); } }
        k.forget();
        tour.wait(k, WINDOW_MS);
        k.loudest()
    }).collect()
}

fn judged(s: &Stage, k: &mut Keyboard, aim: Option<(u64, u32)>, usual: Option<&Usual>) -> String {
    let online = s.symbol("audio_worker_online");
    let late = k.starved();
    let f = k.m.soc.flaky_core1.as_mut().unwrap();
    *f = FlakyCore1::new(0.0, 1);
    f.aim = aim;
    k.m.cpu1.as_mut().expect("core 1 runs").jumps = Some(Jumps::default());
    let mut struck = false;
    for _ in 0..WINDOW_CALLS {
        if k.m.run(1000).is_err() { break; }
        if !k.m.soc.flaky_core1.as_ref().unwrap().seen.is_empty() { struck = true; break; }
    }
    if let Some(c1) = k.m.cpu1.as_mut() { c1.jumps = None; }
    k.m.soc.flaky_core1 = None;
    let from = k.microseconds();
    let since = |k: &Keyboard| (k.microseconds() - from) / 1000;
    let mut nothing = |_: &mut Keyboard, _: u64| {};
    let (mut windows, mut rounds): (Vec<u32>, Vec<(u64, Vec<u32>)>) = (vec![], vec![]);
    let _ = catch_unwind(AssertUnwindSafe(|| {
        let mut tour = Tour { calls: 0, each: &mut nothing };
        windows = early(&mut tour, k);
        for channel in 0..4u8 { for note in 24..96 { k.send(&[0x80 | channel, note, 0]); } if channel % 2 == 1 { tour.wait(k, 60); } }
        tour.wait(k, 700);
        let peaks = tour.parts(k);
        rounds.push((since(k), peaks));
        let Some(usual) = usual else { return };
        if usual.wrong(&rounds[0].1).is_none() && k.starved() - late < MANY_LATE { return; }
        while since(k) < WATCHED_MS && k.m.soc.resets == 0 { let peaks = tour.parts(k); rounds.push((since(k), peaks)); }
    }));
    let given_up = k.word(online) == 0;
    let late = k.starved() - late;
    let fault = k.m.soc.cpu1_fault.clone().unwrap_or_default();
    let Some(usual) = usual else { return format!("{};{};{}", listed(&rounds[0].1), windows.iter().max().unwrap(), windows.iter().min().unwrap()) };
    let bad_until = windows.iter().rposition(|&w| w < HEARD || w > 3 * usual.loudest).map_or(0, |at| (at as u64 + 1) * WINDOW_MS);
    let mut end = rounds.iter().map(|(at, peaks)| format!("until {at} ms {}", listed(peaks))).collect::<Vec<_>>().join(", ");
    if bad_until > 0 { write!(end, "; right again in the first windows from {bad_until} ms on").unwrap(); }
    let last = rounds.last().and_then(|r| usual.wrong(&r.1));
    let kind = if let Some(why) = k.m.halted() { write!(end, "; HALT after {} ms, {why}", since(k)).unwrap(); "core 0 halts" }
        else if k.m.soc.resets > 0 { write!(end, "; {} resets within {} ms", k.m.soc.resets, since(k)).unwrap(); "restart" }
        else if !struck { "not struck" }
        else if rounds.is_empty() { "not judged" }
        else if late >= LASTING_LATE { "no more blocks" }
        else if last == Some("silent") { "silent for good" }
        else if last.is_some() { "too loud for good" }
        else if rounds.len() > 1 || bad_until > A_SECOND_MS { "back only after more than a second" }
        else if bad_until > 0 { "back within a second" }
        else if !fault.is_empty() { "core 1 halts, core 0 plays on" }
        else if given_up { "core 1 given up, core 0 plays on" }
        else { "plays on" };
    format!("{kind}|{}|{late}|{fault}|{end}", if given_up { "given up" } else { "" })
}

const FINE: [&str; 3] = ["plays on", "core 1 given up, core 0 plays on", "core 1 halts, core 0 plays on"];
const ALLOWED: [&str; 2] = ["back within a second", "not struck"];
const LASTING_LATE: u64 = 3000;

struct Asked { place: Place, mask: u32, what: &'static str, file: String }

fn sweep(s: &Stage, minutes: u64, again: bool) -> u32 {
    let from = std::time::Instant::now();
    let share = std::time::Duration::from_secs(minutes * 60 / MOMENTS.len() as u64);
    let mut ends: BTreeMap<(String, &str), u32> = BTreeMap::new();
    let mut lines: Vec<String> = vec![];
    let (mut done, mut red, mut repeated, mut bad_again, mut unproven) = (0u32, 0u32, 0u32, 0u32, 0u32);
    for which in 0..MOMENTS.len() {
        let mut k = moment(s, which);
        let (seen, mut places, reads) = surveyed(s, &mut k, which);
        let mut dice = Dice(which as u64 + 91);
        for i in (1..places.len()).rev() { places.swap(i, dice.roll(i as u64 + 1) as usize); }
        let plain_file = format!("{}/plain-{which}", s.folder);
        apart(|| std::fs::write(&plain_file, judged(s, &mut k, None, None)).unwrap());
        one_ends();
        let plain = std::fs::read_to_string(&plain_file).expect("the run that reads right");
        println!("{}: {} different places in the code where core 1 loads from memory; reading right: {plain}", MOMENTS[which], places.len());
        let told: Vec<&str> = plain.split(';').collect();
        let usual = Usual { peaks: told[0].split(' ').filter_map(|x| x.parse().ok()).collect(), loudest: told[1].parse().expect("the loudest window") };
        assert!(told[2].parse::<u32>().expect("the quietest window") >= 4 * HEARD, "the new notes are too quiet to judge silence by");
        let mut asked: Vec<Asked> = vec![];
        if again {
            let mut dice = Dice(which as u64 + 23);
            for bad in bad_ends(which) {
                let (found, ran) = like(s, &bad, &seen, &reads, &mut dice);
                unproven += !ran as u32;
                for place in found { asked.push(Asked { mask: bad.mask, what: "again", file: format!("{}/one-{which}-{}", s.folder, asked.len()), place }); }
            }
            repeated += asked.len() as u32;
            println!("  {} misreads like the bad ends of patch3 come first", asked.len());
            for place in &places { asked.push(Asked { place: place.clone(), mask: another_bit(place, &mut dice), what: "another bit", file: format!("{}/one-{which}-{}", s.folder, asked.len()) }); }
        }
        for round in 0..4 {
            for place in &places {
                let (mask, what) = mask(place, round);
                if mask != 0 { asked.push(Asked { place: place.clone(), mask, what, file: format!("{}/one-{which}-{}", s.folder, asked.len()) }); }
            }
        }
        let cores = std::thread::available_parallelism().map_or(2, |n| n.get());
        let (mut running, mut begun) = (0, 0);
        for one in &asked {
            if one.what != "again" && from.elapsed() > share * (which as u32 + 1) { break; }
            if running == cores { one_ends(); running -= 1; }
            apart(|| std::fs::write(&one.file, judged(s, &mut k, Some((one.place.nth, one.mask)), Some(&usual))).unwrap());
            running += 1;
            begun += 1;
        }
        while running > 0 { one_ends(); running -= 1; }
        println!("  {begun} of {} tried", asked.len());
        for one in &asked[..begun] {
            let said = std::fs::read_to_string(&one.file).unwrap_or("not judged||0||the emulator itself broke".into());
            let _ = std::fs::remove_file(&one.file);
            let parts: Vec<&str> = said.splitn(5, '|').collect();
            let (kind, late, end) = (parts[0], parts[2], parts[4]);
            *ends.entry((kind.to_string(), one.what)).or_insert(0) += 1;
            done += 1;
            let bad = !FINE.contains(&kind) && !ALLOWED.contains(&kind);
            red += bad as u32;
            bad_again += (bad && one.what == "again") as u32;
            if !FINE.contains(&kind) {
                let p = &one.place;
                lines.push(format!("{kind}: {} ({:#010x}) reads {} bytes at {} ({:#010x}), {:#010x} becomes {:#010x} ({}); {}; load {}; {late} late {} {}; {end}", s.code(p.pc), p.pc, p.size, s.data(p.addr), p.addr, p.value, p.value ^ one.mask, one.what, MOMENTS[p.moment], p.nth, parts[1], parts[3]));
            }
        }
    }
    println!("{done} single misreads:");
    for ((kind, what), count) in &ends { println!("  {kind}, {what}: {count}"); }
    lines.sort();
    for line in lines.iter().take(700) { println!("{line}"); }
    if lines.len() > 700 { println!("and {} more", lines.len() - 700); }
    if again {
        println!("{bad_again} of {repeated} misreads like the bad ends of patch3 end badly");
        println!("{} every bad end of patch3 is tried or its function ran without that read: {unproven} did not run", if unproven == 0 && repeated > 0 { "ok  " } else { "FAIL" });
        println!("{} no single misread stops the firmware or costs a sound for more than a second: {red} of {done} do", if red == 0 { "ok  " } else { "FAIL" });
    }
    if again && (red > 0 || unproven > 0 || repeated == 0) { 1 } else { 0 }
}

const WRONG_FOR: usize = 400;
const RIGHT_FOR: usize = 1600;
const SOON_MS: u64 = 20;
const A_BLOCK_AFTER_US: u64 = 50;
const NO_BLOCK_US: u64 = 5000;
const SPREADS_SHOWN: usize = 40;
const PERIPHERALS: u32 = 0x01E0_0000;

struct Rig { at: u32, places: BTreeMap<String, u32> }

impl Rig {
    fn of(s: &Stage) -> Rig {
        let told = std::fs::read_to_string(format!("{}/../rig.txt", s.folder)).expect("rig.txt from places.sh");
        Rig { at: s.symbol("rig"), places: told.lines().filter_map(|l| l.split_once(' ')).map(|(name, at)| (name.to_string(), at.trim().parse().expect("a number"))).collect() }
    }
    fn get(&self, name: &str) -> u32 { *self.places.get(name).unwrap_or_else(|| panic!("no place {name}")) }
    fn members(&self) -> Vec<(String, u32, u32)> {
        let mut all: Vec<(String, u32)> = self.places.iter().filter(|(name, _)| !name.starts_with("size_") && !name.starts_with("in_")).map(|(name, &at)| (name.clone(), at)).collect();
        all.sort_by_key(|m| m.1);
        let ends: Vec<u32> = all.iter().skip(1).map(|m| m.1).chain([self.get("size_rig")]).collect();
        let mut parted = vec![];
        for ((name, from), to) in all.into_iter().zip(ends) {
            let size = match name.as_str() { "part" | "past" => self.get("size_part"), "voices" => self.get("size_voice"), _ => 0 };
            if size == 0 { parted.push((name, from, to)); continue; }
            for (i, at) in (from..to).step_by(size as usize).enumerate() { parted.push((format!("{name}[{i}]"), at, (at + size).min(to))); }
        }
        parted
    }
    fn named(&self, s: &Stage, addr: u32) -> String {
        if addr >= PERIPHERALS { return format!("{addr:#010x}, outside the RAM"); }
        let off = addr.wrapping_sub(self.at);
        if off >= self.get("size_rig") { return format!("{addr:#010x} {}", s.data(addr)); }
        self.members().iter().find(|m| (m.1..m.2).contains(&off)).map_or(format!("{addr:#010x} rig+{off:#x}"), |m| format!("{addr:#010x} rig.{}+{:#x}", m.0, off - m.1))
    }
}

type Touched = (u32, u32, u32, u32);

fn keeps(file: &str, sections: &[Vec<u32>]) {
    let mut bytes = vec![];
    for section in sections {
        bytes.extend((section.len() as u32).to_le_bytes());
        for word in section { bytes.extend(word.to_le_bytes()); }
    }
    std::fs::write(file, bytes).unwrap();
}

fn kept(file: &str) -> Vec<Vec<u32>> {
    let Ok(bytes) = std::fs::read(file) else { return vec![] };
    let words: Vec<u32> = bytes.chunks_exact(4).map(|b| u32::from_le_bytes(b.try_into().unwrap())).collect();
    let (mut at, mut sections) = (0, vec![]);
    while at < words.len() {
        let length = words[at] as usize;
        sections.push(words[at + 1..at + 1 + length].to_vec());
        at += 1 + length;
    }
    sections
}

fn rig_words(k: &mut Keyboard, rig: &Rig) -> Vec<u32> { (0..rig.get("size_rig") / 4).map(|i| k.word(rig.at + 4 * i)).collect() }

fn before_the_limiter(s: &Stage, k: &mut Keyboard, rig: &Rig) -> Vec<u32> {
    let (level, front) = (rig.at + rig.get("limiter"), rig.at + rig.get("front"));
    let sides = [s.symbol("rig_left"), s.symbol("rig_right")];
    k.m.soc.loop_skip = LoopSkip::new(false);
    let (began, was) = (k.microseconds(), byte(k, front));
    while byte(k, front) == was { if k.m.run(1).is_err() || k.microseconds() > began + NO_BLOCK_US { return vec![]; } }
    let mixed = k.microseconds();
    while k.microseconds() < mixed + A_BLOCK_AFTER_US { if k.m.run(1).is_err() { return vec![]; } }
    let (known, side) = (k.word(level), byte(k, front));
    while k.word(level) == known && byte(k, front) == side { if k.m.run(1).is_err() || k.microseconds() > mixed + NO_BLOCK_US { return vec![]; } }
    sides.iter().flat_map(|&at| (0..32).map(move |i| at + 4 * i)).map(|at| k.word(at)).collect()
}

fn followed(s: &Stage, k: &mut Keyboard, rig: &Rig, nth: u64, mask: u32, file: &str) {
    let late = k.starved();
    let calls = if mask == 0 { RIGHT_FOR } else { WRONG_FOR };
    let f = k.m.soc.flaky_core1.as_mut().unwrap();
    *f = FlakyCore1::new(0.0, 1);
    f.aim = Some((nth, mask));
    f.stores = Some(vec![]);
    f.survey = Some(vec![]);
    k.m.cpu1.as_mut().expect("core 1 runs").jumps = Some(Jumps::default());
    let mut left = None;
    for _ in 0..WINDOW_CALLS + RIGHT_FOR as u64 {
        if k.m.run(1000).is_err() { break; }
        let f = k.m.soc.flaky_core1.as_mut().unwrap();
        if left.is_none() {
            if f.seen.is_empty() {
                f.stores.as_mut().unwrap().clear();
                f.survey.as_mut().unwrap().clear();
                continue;
            }
            left = Some(RIGHT_FOR);
        }
        let more = left.unwrap() - 1;
        left = Some(more);
        if more == RIGHT_FOR - calls { keeps(&format!("{file}-touched"), &[flat(f.stores.take()), flat(f.survey.take())]); }
        if more == 0 { break; }
    }
    if let Some(c1) = k.m.cpu1.as_mut() { c1.jumps = None; }
    k.m.soc.flaky_core1 = None;
    let from = k.microseconds();
    let (mut soon, mut text) = (vec![], String::new());
    let mut nothing = |_: &mut Keyboard, _: u64| {};
    let _ = catch_unwind(AssertUnwindSafe(|| {
        let mut tour = Tour { calls: 0, each: &mut nothing };
        tour.wait(k, SOON_MS);
        soon = rig_words(k, rig);
        for channel in 0..4u8 { for note in 24..96 { k.send(&[0x80 | channel, note, 0]); } if channel % 2 == 1 { tour.wait(k, 60); } }
        tour.wait(k, 700);
        while k.microseconds() - from < WATCHED_MS * 1000 { let peaks = tour.parts(k); write!(text, "{} | ", listed(&peaks)).unwrap(); }
        for (channel, note) in NEW_NOTES { k.send(&[0x90 | channel, note, 110]); }
        tour.wait(k, 100);
    }));
    let samples = before_the_limiter(s, k, rig);
    let end = rig_words(k, rig);
    write!(text, "{} blocks late, {} resets, halt {:?}, core 1's fault {:?}", k.starved() - late, k.m.soc.resets, k.m.halted(), k.m.soc.cpu1_fault).unwrap();
    std::fs::write(format!("{file}-text"), text).unwrap();
    keeps(file, &[soon, end, samples]);
}

fn flat(all: Option<Vec<Touched>>) -> Vec<u32> { all.unwrap_or_default().into_iter().flat_map(|t| [t.0, t.1, t.2, t.3]).collect() }

fn shown(word: u32) -> String {
    let x = f32::from_bits(word);
    if word == 0 { "0".into() }
    else if !x.is_finite() { format!("NOT A NUMBER {word:#010x}") }
    else if (1e-9..1e9).contains(&x.abs()) { format!("{x:.6}") }
    else { format!("{word:#x}") }
}

fn only_wrong(s: &Stage, rig: &Rig, wrong: &[u32], right: &[u32], what: &str) -> String {
    let usual: BTreeSet<(u32, u32)> = right.chunks_exact(4).map(|t| (t[0], t[1])).collect();
    let mut by: BTreeMap<(u32, String), Vec<(u32, u32)>> = BTreeMap::new();
    let mut order: Vec<(u32, String)> = vec![];
    for t in wrong.chunks_exact(4).filter(|t| !usual.contains(&(t[0], t[1]))) {
        let name = rig.named(s, t[1]);
        let area = name.split_once(' ').map_or(name.as_str(), |n| n.1).split('+').next().unwrap_or("").to_string();
        let key = (t[0], area);
        if !by.contains_key(&key) { order.push(key.clone()); }
        by.entry(key).or_default().push((t[1], t[3]));
    }
    let mut text = format!("  {what} the right run does not make: {} at {} places\n", by.values().map(Vec::len).sum::<usize>(), by.len());
    for key in order.iter().take(SPREADS_SHOWN) {
        let all = &by[key];
        let (low, high) = (all.iter().map(|x| x.0).min().unwrap(), all.iter().map(|x| x.0).max().unwrap());
        writeln!(text, "    {} ({:#010x}): {} times, {} to {:#010x}, values {}", s.code(key.0), key.0, all.len(), rig.named(s, low), high, all.iter().take(4).map(|x| shown(x.1)).collect::<Vec<_>>().join(", ")).unwrap();
    }
    if order.len() > SPREADS_SHOWN { writeln!(text, "    and {} places more", order.len() - SPREADS_SHOWN).unwrap(); }
    text
}

fn state(rig: &Rig, wrong: &[u32], right: &[u32], full: bool) -> String {
    if wrong.is_empty() || right.is_empty() { return "    no state: the run ended before\n".into(); }
    let mut text = String::new();
    let part_size = rig.get("size_part");
    let mut fields: Vec<(String, u32, u32)> = rig.members().into_iter().filter(|m| ["limiter", "loud", "stop", "duck", "ducked", "front", "healed", "steps", "level", "level_heard", "position", "beat"].contains(&m.0.as_str())).collect();
    for p in 0..4 { for (name, long) in [("in_level", 8), ("in_level_heard", 8), ("in_voices", 4), ("in_count", 4)] { let at = rig.get("part") + p * part_size + rig.get(name); fields.push((format!("part[{p}].{}", &name[3..]), at, at + long)); } }
    if full {
        for (name, from, to) in fields {
            if name.ends_with(".count") || name == "front" {
                let one = |words: &[u32]| words[from as usize / 4].to_le_bytes()[from as usize % 4];
                writeln!(text, "    {name}: {}, right {}{}", one(wrong), one(right), if one(wrong) == one(right) { "" } else { "  DIFFERS" }).unwrap();
                continue;
            }
            let (a, b) = (&wrong[from as usize / 4..to as usize / 4], &right[from as usize / 4..to as usize / 4]);
            let list = |words: &[u32]| words.iter().map(|&w| shown(w)).collect::<Vec<_>>().join(" ");
            writeln!(text, "    {name}: {}{}", list(a), if a == b { "  the same".into() } else { format!("  DIFFERS, right {}", list(b)) }).unwrap();
        }
    }
    let broken = |w: u32| w & 0x7F80_0000 == 0x7F80_0000;
    let (mut differ, mut numbers) = (vec![], vec![]);
    for (name, from, to) in rig.members() {
        let (first, last) = (from as usize / 4, (to as usize / 4).max(from as usize / 4 + 1).min(wrong.len()));
        let other = (first..last).filter(|&i| wrong[i] != right[i]).count();
        if other > 0 { differ.push(format!("{name} {other} of {}", last - first)); }
        let bad: Vec<usize> = (first..last).filter(|&i| broken(wrong[i]) && !broken(right[i])).collect();
        if let Some(&at) = bad.first() { numbers.push(format!("{name} {} words, first +{:#x} = {:#010x}", bad.len(), 4 * at as u32 - from, wrong[at])); }
    }
    writeln!(text, "    not a number, but one in the right run: {}", if numbers.is_empty() { "nothing".into() } else { numbers.join("; ") }).unwrap();
    writeln!(text, "    words that differ: {}", differ.join(", ")).unwrap();
    text
}

fn silent(s: &Stage) {
    let rig = Rig::of(s);
    let mut told: Vec<(bool, String)> = vec![];
    for which in 0..MOMENTS.len() {
        let cases: Vec<Bad> = bad_ends(which).into_iter().filter(|b| b.silent).collect();
        if cases.is_empty() { continue; }
        let mut k = moment(s, which);
        let cores = std::thread::available_parallelism().map_or(2, |n| n.get());
        for right in [true, false] {
            let mut running = 0;
            for (i, case) in cases.iter().enumerate() {
                if running == cores { one_ends(); running -= 1; }
                let file = format!("{}/followed-{which}-{i}-{right}", s.folder);
                apart(|| followed(s, &mut k, &rig, case.nth, if right { 0 } else { case.mask }, &file));
                running += 1;
            }
            while running > 0 { one_ends(); running -= 1; }
        }
        for (i, case) in cases.iter().enumerate() {
            let file = |right: bool| format!("{}/followed-{which}-{i}-{right}", s.folder);
            let (wrong, right) = (kept(&file(false)), kept(&file(true)));
            let (touched, usual) = (kept(&format!("{}-touched", file(false))), kept(&format!("{}-touched", file(true))));
            let line = |right: bool| std::fs::read_to_string(format!("{}-text", file(right))).unwrap_or("the emulator itself broke".into());
            let mut text = format!("CASE {} ({:#010x}): {:#010x} becomes {:#010x}; {}; load {}\n  peaks of the five sounds, round by round: {}\n  reading right: {}\n", s.code(case.pc), case.pc, case.value, case.value ^ case.mask, MOMENTS[which], case.nth, line(false), line(true));
            if touched.len() == 2 && usual.len() == 2 {
                text += &only_wrong(s, &rig, &touched[0], &usual[0], "writes of core 1");
                text += &only_wrong(s, &rig, &touched[1], &usual[1], "reads of core 1");
            }
            if wrong.len() == 3 && right.len() == 3 {
                text += &format!("  rig {SOON_MS} ms after {RIGHT_FOR} calls:\n{}  rig at the end:\n{}", state(&rig, &wrong[0], &right[0], false), state(&rig, &wrong[1], &right[1], true));
                let side = |words: &[u32], from: usize| words.iter().skip(from).take(32).map(|&w| shown(w)).collect::<Vec<_>>().join(" ");
                for (name, from) in [("left", 0), ("right", 32)] { text += &format!("  before the limiter, {name}: {}\n    reading right: {}\n", side(&wrong[2], from), side(&right[2], from)); }
            }
            told.push((case.function != "snd_part_open", text));
        }
    }
    told.sort_by_key(|one| one.0);
    println!("{} silent ends of patch3 followed", told.len());
    for (_, text) in told { println!("{text}"); }
}

fn main() {
    let arguments: Vec<String> = std::env::args().skip(1).collect();
    let folder = format!("{}/misread", arguments[1]);
    std::fs::create_dir_all(&folder).unwrap();
    std::panic::set_hook(Box::new(|why| if why.payload().downcast_ref::<Halted>().is_none() { eprintln!("{why}"); }));
    let s = Stage { package: std::fs::read(format!("{}/package.fwsc", arguments[1])).expect("package"), folder, all: symbols(&arguments[1]) };
    let number = |i: usize, usual: &str| arguments.get(i).cloned().unwrap_or(usual.into());
    match arguments[0].as_str() {
        "replay" => replay(&s, number(2, "0.0000001").parse().unwrap(), number(3, "11").parse().unwrap()),
        "sweep" => std::process::exit(sweep(&s, number(2, "60").parse().unwrap(), number(3, "") == "again") as i32),
        "silent" => silent(&s),
        what => panic!("no such run: {what}"),
    }
}

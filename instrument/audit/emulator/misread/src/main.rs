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

fn surveyed(s: &Stage, k: &mut Keyboard, which: usize) -> Vec<Place> {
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
        std::fs::write(&file, text).unwrap();
    });
    assert_eq!(one_ends(), child);
    let mut dice = Dice(which as u64 + 7);
    let mut by: BTreeMap<(u32, u32), Vec<Place>> = BTreeMap::new();
    for line in std::fs::read_to_string(&file).expect("the survey").lines() {
        let n: Vec<u64> = line.split(' ').map(|x| x.parse().unwrap()).collect();
        by.entry((n[1] as u32, n[3] as u32)).or_default().push(Place { nth: n[0], pc: n[1] as u32, addr: n[2] as u32, size: n[3] as u32, value: n[4] as u32, moment: which });
    }
    by.into_values().map(|all| all[dice.roll(all.len() as u64) as usize].clone()).collect()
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

fn judged(s: &Stage, k: &mut Keyboard, aim: Option<(u64, u32)>) -> String {
    let online = s.symbol("audio_worker_online");
    let from = k.microseconds();
    let late = k.starved();
    let f = k.m.soc.flaky_core1.as_mut().unwrap();
    *f = FlakyCore1::new(0.0, 1);
    f.aim = aim;
    k.m.cpu1.as_mut().expect("core 1 runs").jumps = Some(Jumps::default());
    let mut struck = None;
    for _ in 0..WINDOW_CALLS {
        if k.m.run(1000).is_err() { break; }
        if let Some(m) = k.m.soc.flaky_core1.as_ref().unwrap().seen.first() { struck = Some(m.clone()); break; }
    }
    if let Some(c1) = k.m.cpu1.as_mut() { c1.jumps = None; }
    k.m.soc.flaky_core1 = None;
    let mut nothing = |_: &mut Keyboard, _: u64| {};
    let mut peaks = vec![];
    let _ = catch_unwind(AssertUnwindSafe(|| {
        let mut tour = Tour { calls: 0, each: &mut nothing };
        tour.wait(k, 700);
        for channel in 0..4u8 { for note in 24..96 { k.send(&[0x80 | channel, note, 0]); } if channel % 2 == 1 { tour.wait(k, 60); } }
        tour.wait(k, 700);
        peaks = tour.parts(k);
    }));
    let halted = k.m.halted().map(str::to_string);
    let after = (k.microseconds() - from) / 1000;
    let end = match (&halted, k.m.soc.resets) {
        (Some(why), _) => format!("HALT after {after} ms, {why}"),
        (_, n) if n > 0 => format!("RESET {n} times"),
        _ => format!("on {}", peaks.iter().map(u32::to_string).collect::<Vec<_>>().join(" ")),
    };
    format!("{}|{}|{}|{}|{end}", struck.is_some() as u8, if k.word(online) == 0 { "given up" } else { "" }, k.starved() - late, k.m.soc.cpu1_fault.clone().unwrap_or_default())
}

struct Asked { place: Place, mask: u32, what: &'static str, file: String }

fn sweep(s: &Stage, minutes: u64) {
    let from = std::time::Instant::now();
    let share = std::time::Duration::from_secs(minutes * 60 / MOMENTS.len() as u64);
    let mut ends: BTreeMap<(String, &str), u32> = BTreeMap::new();
    let mut lines: Vec<String> = vec![];
    let mut done = 0u32;
    for which in 0..MOMENTS.len() {
        let mut k = moment(s, which);
        let mut places = surveyed(s, &mut k, which);
        let mut dice = Dice(which as u64 + 91);
        for i in (1..places.len()).rev() { places.swap(i, dice.roll(i as u64 + 1) as usize); }
        let plain_file = format!("{}/plain-{which}", s.folder);
        apart(|| std::fs::write(&plain_file, judged(s, &mut k, None)).unwrap());
        one_ends();
        let plain = std::fs::read_to_string(&plain_file).expect("the run that reads right");
        println!("{}: {} different places in the code where core 1 loads from memory; reading right: {plain}", MOMENTS[which], places.len());
        let usual: Vec<u32> = plain.rsplit("|on ").next().unwrap_or("").split(' ').filter_map(|x| x.parse().ok()).collect();
        let mut asked: Vec<Asked> = vec![];
        for round in 0..4 {
            for place in &places {
                let (mask, what) = mask(place, round);
                if mask != 0 { asked.push(Asked { place: place.clone(), mask, what, file: format!("{}/one-{which}-{}", s.folder, asked.len()) }); }
            }
        }
        let cores = std::thread::available_parallelism().map_or(2, |n| n.get());
        let (mut running, mut begun) = (0, 0);
        for one in &asked {
            if from.elapsed() > share * (which as u32 + 1) { break; }
            if running == cores { one_ends(); running -= 1; }
            apart(|| std::fs::write(&one.file, judged(s, &mut k, Some((one.place.nth, one.mask)))).unwrap());
            running += 1;
            begun += 1;
        }
        while running > 0 { one_ends(); running -= 1; }
        println!("  {begun} of {} tried", asked.len());
        for one in &asked[..begun] {
            let said = std::fs::read_to_string(&one.file).unwrap_or("0||0||the emulator itself broke".into());
            let _ = std::fs::remove_file(&one.file);
            let parts: Vec<&str> = said.splitn(5, '|').collect();
            let (end, late) = (parts[4], parts[2].parse::<u64>().unwrap_or(0));
            let kind = if parts[0] == "0" { "not struck" }
                else if end.starts_with("HALT") { "core 0 halts" }
                else if end.starts_with("RESET") { "restart" }
                else {
                    let peaks: Vec<u32> = end.trim_start_matches("on ").split(' ').filter_map(|x| x.parse().ok()).collect();
                    if peaks.len() != usual.len() { "no sound to judge" }
                    else if peaks.iter().zip(&usual).any(|(&p, &u)| u >= 30 && 2 * p < u) { "a part stays quiet" }
                    else if peaks.iter().zip(&usual).any(|(&p, &u)| u >= 30 && p > 3 * u) { "a part stays loud" }
                    else if !parts[3].is_empty() { "core 1 halts, core 0 plays on" }
                    else if parts[1] == "given up" { "core 1 given up, core 0 plays on" }
                    else { "plays on" }
                };
            *ends.entry((kind.to_string(), one.what)).or_insert(0) += 1;
            done += 1;
            if !matches!(kind, "plays on" | "core 1 given up, core 0 plays on" | "core 1 halts, core 0 plays on") {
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
        "sweep" => sweep(&s, number(2, "60").parse().unwrap()),
        what => panic!("no such run: {what}"),
    }
}

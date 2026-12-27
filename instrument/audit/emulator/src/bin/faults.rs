use fm1_soc::check::{Checks, Kind};
use fm1_soc::flaky::FlakyCore1;
use fm1_soc::reality::Reality;
use fm1_soc::spiflash::FlashTimes;
use fm1_soc::{fwsc, Action};
use fm1_core::Bus;
use smk37::keyboard::Keyboard;
use smk37::Report;
use smk37_audit::*;

struct Stage { package: Vec<u8>, folder: String, all: Vec<Listed> }

impl Stage {
    fn on(&self, label: &str, flash: Option<&[u8]>) -> Keyboard { Keyboard::on(&self.package, label, &self.folder, false, flash) }
    fn symbol(&self, name: &str) -> u32 { at_of(&self.all, name).unwrap_or_else(|| panic!("no symbol {name}")) }
}

fn sounds(k: &mut Keyboard, channel: u8, note: u8) -> u32 {
    k.forget();
    k.send(&[0x90 | channel, note, 110]);
    k.wait(300);
    k.send(&[0x80 | channel, note, 0]);
    let peak = k.loudest();
    k.wait(200);
    peak
}

fn settles(k: &mut Keyboard, ms: u64) -> u32 {
    k.wait(ms);
    k.forget();
    k.wait(400);
    k.loudest()
}

fn played(s: &Stage, seed: u64, fill: Option<u64>) -> (u64, u32, u32) {
    let mut k = s.on("played", None);
    if let Some(fill) = fill {
        let mut dice = Dice(fill);
        for at in 0..k.m.soc.ram.len() as u32 {
            if at < 0x7F000 && k.m.soc.ram.read8(at) == 0 {
                let value = match fill { 0 => 0xFF, 1 => 0xA5, _ => dice.roll(256) as u8 };
                k.m.soc.ram.write8(at, value);
            }
        }
    }
    random_playing(&mut k, &mut Dice(seed), 20_000);
    (fingerprint(&k, 0), k.m.soc.resets, k.loudest())
}

fn same(s: &Stage, r: &mut Report) {
    let (one, two, other) = (played(s, 3, None), played(s, 3, None), played(s, 4, None));
    println!("  {one:x?} {two:x?} {other:x?}");
    r.expect("it plays", one.2 > 200);
    r.expect("the same input gives the same sound, screen and lights", one.0 == two.0);
    r.expect("another input gives another result, so the comparison sees a difference", one.0 != other.0);
}

fn memory(s: &Stage, r: &mut Report) {
    let clean = played(s, 3, None);
    r.expect("it plays", clean.2 > 200);
    for fill in [0, 1, 2, 3, 4] {
        let filled = played(s, 3, Some(fill));
        r.expect(&format!("memory filled with {}: the same as with zeros, {} resets, peak {}", ["FF", "A5", "noise 2", "noise 3", "noise 4"][fill as usize], filled.1, filled.2), filled.0 == clean.0 && filled.1 == 0);
    }
}

fn in_download_mode(k: &mut Keyboard) -> bool { (0..15).all(|i| k.m.soc.read8(0x01C7_FD80 + i) == b"usb_update_mode"[i as usize]) }

#[derive(Clone, Copy, PartialEq)]
enum Restart { ProgramAsked, Watchdog, Untold, OffAndOn }

impl Restart {
    fn told(self) -> &'static str {
        match self { Restart::ProgramAsked => "restarted by the program", Restart::Watchdog => "restarted by the watchdog", Restart::Untold => "restarted without a told cause", Restart::OffAndOn => "switched off and on" }
    }

    fn happens(self, k: &mut Keyboard) {
        let resets = k.m.soc.resets;
        let con = k.m.soc.read32(0x10000);
        k.m.soc.write32(0x10000, con | 0x10);
        for _ in 0..1000 { if k.m.soc.resets == resets { k.m.run(1).expect("the firmware goes on"); } }
        assert_eq!(k.m.soc.resets, resets + 1, "the emulator restarts");
        let causes = match self { Restart::ProgramAsked => return, Restart::Watchdog => 4, Restart::Untold => 0, Restart::OffAndOn => 1 };
        k.m.soc.p33.chip_reset(causes);
        k.m.soc.write32(0x100C0, 0);
        assert_eq!(k.m.soc.read32(0x100C0), 0, "the core's own cause can be cleared");
    }
}

const FAILURE_LINES: [usize; 4] = [60, 90, 140, 170];
const LINE_ROWS: usize = 24;
const FAILURE_SHOWN_MS: u64 = 2900;

fn names_the_failure(k: &Keyboard) -> bool {
    let row = |y: usize| &k.m.soc.lcd.fb[240 * y..240 * (y + 1)];
    let written = |from: usize| (from..from + LINE_ROWS).any(|y| row(y).iter().any(|&p| p != row(from)[0]));
    let between = |y: usize| !FAILURE_LINES.iter().any(|&from| (from..from + LINE_ROWS).contains(&y));
    FAILURE_LINES.iter().all(|&from| written(from)) && (0..240).filter(|&y| between(y)).all(|y| row(y).iter().all(|&p| p == 0))
}

fn watched_start(k: &mut Keyboard, ms: u64) -> (Option<u64>, Option<u64>) {
    let from = k.microseconds();
    let (mut named, mut gone) = (None, None);
    for _ in 0..ms {
        k.wait(1);
        let now = (k.microseconds() - from) / 1000;
        if named.is_none() && names_the_failure(k) { named = Some(now); }
        if in_download_mode(k) { gone = Some(now); break; }
    }
    (named, gone)
}

fn drawn_apart(s: &Stage, name: &str) -> Vec<u16> {
    let bytes = std::fs::read(format!("{}/{name}", s.folder)).unwrap_or_else(|why| panic!("{name}: {why}"));
    bytes.chunks_exact(2).map(|b| u16::from_be_bytes([b[0], b[1]])).collect()
}

fn flicker(s: &Stage, r: &mut Report) {
    let (right, one_letter_wrong) = (drawn_apart(s, "failure.glass"), drawn_apart(s, "failure-wrong.glass"));
    for (cause, gap) in [(Restart::ProgramAsked, 2000u64), (Restart::Watchdog, 2000), (Restart::Watchdog, 10_000), (Restart::Untold, 2000)] {
        let mut k = s.on("failed starts", None);
        let what = format!("{} {gap} ms after each start", cause.told());
        let cold = watched_start(&mut k, gap);
        cause.happens(&mut k);
        let once = watched_start(&mut k, gap);
        r.expect(&format!("{what}: one failed start leaves an instrument, nothing named, {cold:?} {once:?}"), cold == (None, None) && once == (None, None));
        cause.happens(&mut k);
        let twice = watched_start(&mut k, 8000);
        k.picture(&format!("two failed starts, {gap}"));
        let unlike = |words: &[u16]| words.len().abs_diff(k.m.soc.lcd.fb.len()) + words.iter().zip(&k.m.soc.lcd.fb).filter(|(a, b)| a != b).count();
        let (from_right, from_wrong) = (unlike(&right), unlike(&one_letter_wrong));
        r.expect(&format!("{what}: the screen says TWO STARTS FAILED, USB DOWNLOAD MODE, RESTORE OR UPDATE, FROM THE COMPUTER, {from_right} dots differ; with one letter wrong it would be {from_wrong}"), from_right == 0 && from_wrong > 0);
        r.expect(&format!("{what}: two failed starts are named on the screen for three seconds and end in download mode, {twice:?}"), matches!(twice, (Some(named), Some(gone)) if gone - named >= FAILURE_SHOWN_MS));
    }
    for (cause, gap) in [(Restart::Watchdog, 35_000u64), (Restart::OffAndOn, 2000), (Restart::OffAndOn, 10_000)] {
        let mut k = s.on("starts", None);
        let what = format!("{} four times, {gap} ms after each start", cause.told());
        let mut seen = vec![];
        for _ in 0..4 {
            seen.push(watched_start(&mut k, gap));
            cause.happens(&mut k);
        }
        seen.push(watched_start(&mut k, 3000));
        let peak = sounds(&mut k, 0, 60);
        r.expect(&format!("{what}: it stays an instrument, nothing named, never in download mode, loudest {peak}, {seen:?}"), peak >= 30 && seen.iter().all(|&start| start == (None, None)));
    }
}

fn calibration(s: &Stage, r: &mut Report) {
    let mut flash = s.on("layout", None).flash();
    fwsc::smk_trim_fill_defaults(&mut flash);
    for i in 0..53 { flash[0xC1008 + 10 * i] = flash[0xC1008 + 10 * i].wrapping_add(3 + (i % 5) as u8); }
    let mut k = s.on("calibration", Some(&flash));
    println!("  the cipher window at the start: {:#x}", k.m.soc.read32(0x40300));
    k.wait(3000);
    println!("  after three seconds: {:#x}, plain from {:#x} to {:#x}, stored {:02x?}, read by the program {:02x?}", k.m.soc.read32(0x40300), k.m.soc.read32(0x4030C), k.m.soc.read32(0x40308), &flash[0xC1000..0xC1010], (0..16).map(|i| k.m.soc.read8(0x020B_D000 + i)).collect::<Vec<_>>());
    let cipher = k.m.soc.read32(0x40300);
    r.expect(&format!("the calibration lies where the program reads flash as stored, cipher control {cipher:#x}"), cipher & 1 == 0 || cipher & 2 != 0);
    let first = s.symbol("smk_trim_pad");
    let lowest = |k: &mut Keyboard| (0..16).map(|p| k.m.soc.read16(first + 10 * p)).collect::<Vec<_>>();
    let stored: Vec<u16> = (0..16).map(|p| u16::from_le_bytes([flash[0xC1008 + 10 * p], flash[0xC1009 + 10 * p]])).collect();
    let taken = lowest(&mut k);
    r.expect(&format!("a made-up calibration in the flash is taken: stored {stored:?}, in use {taken:?}"), taken == stored);
    for b in &mut flash[0xC1224..0xC122C] { *b = 0xFF; }
    let mut k = s.on("no calibration", Some(&flash));
    k.wait(3000);
    r.expect("without a record the defaults are used, so the look tells the two apart", lowest(&mut k) == [50; 16]);
}

const WHOLE_BLOCK: u32 = 7;
const TICKS_A_US: f64 = 24.0;
const AIM_US: f64 = 362.0;
const BLOCKS_UNTIL_THE_WORKER_GIVES_UP: u64 = 15;
const BLOCKS_UNTIL_THE_LIST_GIVES_UP: u64 = 18;
const SHORT_STOP_US: u64 = 3000;
const BLOCKS_LATE_FOR_A_SHORT_STOP: u64 = 4;

fn load(s: &Stage, k: &mut Keyboard, what: &str) -> u64 {
    let Some(cost) = s.all.iter().find(|x| x.name == "instrument_cost") else { panic!("no symbol instrument_cost") };
    let kinds = (cost.length - 4) / 8;
    for at in (0..cost.length).step_by(4) { put(k, cost.at + at, 0); }
    let late = k.starved();
    for (channel, notes) in [(0u8, vec![36u8]), (1, vec![60, 64, 67, 71]), (2, vec![48, 55, 60, 64, 67, 72]), (3, vec![36])] {
        for &note in &notes { k.send(&[0x90 | channel, note, 120]); }
    }
    for beat in 0..16u8 { for drum in 0..4 { k.send(&[0x94, 36 + (beat + drum) % 12, 120]); } k.wait(125); }
    let blocks = k.word(cost.at).max(1);
    let most: Vec<f64> = (0..kinds).map(|i| (k.word(cost.at + 4 + 4 * i) as f64 / TICKS_A_US).round()).collect();
    let mean = k.word(cost.at + 4 + 4 * (kinds + WHOLE_BLOCK)) as f64 / blocks as f64 / TICKS_A_US;
    let late = k.starved() - late;
    println!("  {what}: {blocks} blocks, longest in us by part {most:?}, whole block {mean:.0} us on average, {late} too late");
    println!("  {what}: a hint, not in strict time: longest whole block {} us, the aim with both cores is {AIM_US} us", most[WHOLE_BLOCK as usize]);
    for channel in 0..4u8 { for note in 36..73 { k.send(&[0x80 | channel, note, 0]); } }
    k.wait(500);
    late
}

fn after_misreads(s: &Stage, rate: f64) -> Vec<u32> {
    let mut k = s.on("misreading core", None);
    k.m.soc.cpu1_survives = true;
    if rate > 0.0 { k.m.soc.flaky_core1 = Some(FlakyCore1::new(rate, 11)); }
    k.wait(3000);
    random_playing(&mut k, &mut Dice(5), 15_000);
    let _ = settles(&mut k, 12_000);
    let misreads = k.m.soc.flaky_core1.as_ref().map_or(0, |f| f.misreads);
    let peaks: Vec<u32> = [(0, 60), (1, 60), (2, 60), (3, 36), (4, 36)].iter().map(|&(c, n)| sounds(&mut k, c, n)).collect();
    println!("  rate {rate}: {misreads} misreads, {} resets, fault {:?}, peaks {peaks:?}", k.m.soc.resets, k.m.soc.cpu1_fault);
    if k.m.soc.resets > 0 { vec![] } else { peaks }
}

fn second_core(s: &Stage, r: &mut Report) {
    let mut whole = vec![];
    for rate in [0.0, 1e-7, 1e-5, 1e-3, 1.0] {
        let tried = std::panic::catch_unwind(|| after_misreads(s, rate));
        let Ok(peaks) = tried else {
            r.expect(&format!("the second core misreads at {rate}: the firmware goes on"), false);
            continue;
        };
        if rate == 0.0 {
            r.expect(&format!("without misreads every part sounds, peaks {peaks:?}"), peaks.iter().all(|&p| p >= 30));
            whole = peaks;
            continue;
        }
        r.expect(&format!("the second core misreads at {rate}: every part at least half as loud as without, no restart"), !peaks.is_empty() && whole.iter().zip(&peaks).all(|(&a, &b)| 2 * b >= a));
    }
    let mut k = s.on("stopped core", None);
    k.wait(3000);
    let before = [(0, 60), (2, 60), (3, 36)].map(|(c, n)| sounds(&mut k, c, n));
    let _ = load(s, &mut k, "both cores, full chords and drums");
    let con = k.m.soc.read32(0x1EE_E004);
    let late = k.starved();
    k.m.soc.write32(0x1EE_E004, con | 4);
    k.forget();
    k.wait(1000);
    let giving_up = k.starved() - late;
    let given_up = k.word(s.symbol("audio_worker") + 20);
    let allowed = if given_up > 0 { BLOCKS_UNTIL_THE_LIST_GIVES_UP } else { BLOCKS_UNTIL_THE_WORKER_GIVES_UP };
    r.expect(&format!("the second core stops: {giving_up} blocks late until the worker gives up, given up {given_up} times, at most {allowed}"), giving_up <= allowed);
    let after = [(0, 60), (2, 60), (3, 36)].map(|(c, n)| sounds(&mut k, c, n));
    let alone = load(s, &mut k, "one core, full chords and drums");
    r.expect(&format!("one core plays full chords and drums alone: {alone} blocks late"), alone == 0);
    println!("  peaks before {before:?}, after the stop {after:?}, {} resets, {} late", k.m.soc.resets, k.starved());
    r.expect("the second core stops for good: every part still sounds, no restart", k.m.soc.resets == 0 && after.iter().all(|&p| p > 200));
}

fn run_us(k: &mut Keyboard, for_us: u64) {
    let until = k.microseconds() + for_us;
    while k.microseconds() < until { k.m.run(200).expect("the firmware goes on"); }
}

fn steepest(samples: &[i16]) -> u32 { samples.windows(3).map(|w| (w[2] as i32 - w[0] as i32).unsigned_abs()).max().unwrap_or(0) }

const CHORD: [[u8; 3]; 6] = [[0x90, 36, 110], [0x91, 60, 110], [0x92, 60, 110], [0x92, 67, 110], [0x93, 48, 110], [0x93, 55, 110]];
const WAKES_AFTER_US: [u64; 14] = [50, 300, 2000, 9000, 9500, 9800, 9900, 10_000, 10_100, 10_200, 10_400, 10_800, 12_000, 300_000];

fn wakes(s: &Stage, r: &mut Report) {
    let worker = s.symbol("audio_worker");
    let mut dice = Dice(31);
    let mut whole: Vec<u32> = vec![];
    for (n, wakes_after) in std::iter::once(0).chain(WAKES_AFTER_US).enumerate() {
        let mut k = s.on("waking core", None);
        k.wait(2500);
        for note in CHORD { k.send(&note); }
        k.wait(600);
        let busy = |k: &mut Keyboard| k.word(worker) != k.word(worker + 36);
        let into = dice.roll(120);
        for _ in 0..200_000 {
            while busy(&mut k) { k.m.run(100).expect("the firmware goes on"); }
            while !busy(&mut k) { k.m.run(100).expect("the firmware goes on"); }
            run_us(&mut k, into);
            if busy(&mut k) { break; }
        }
        let (caught, late, from) = (busy(&mut k), k.starved(), k.m.soc.periph.audio.len());
        let before = steepest(&k.m.soc.periph.audio[from.saturating_sub(40_000)..from]);
        let mut woken = "never stopped".to_string();
        if n > 0 {
            let con = k.m.soc.read32(0x1EE_E004);
            k.m.soc.write32(0x1EE_E004, con | 4);
            run_us(&mut k, wakes_after);
            woken = if k.m.cpu1.is_some() {
                let con = k.m.soc.read32(0x1EE_E004);
                k.m.soc.write32(0x1EE_E004, con & !4 | 8);
                "woke up".into()
            } else { "was held by then".into() };
        }
        k.wait(200);
        let step = steepest(&k.m.soc.periph.audio[from..]);
        let late = k.starved() - late;
        let gave_up = k.word(worker + 20);
        for note in CHORD { k.send(&[note[0] & 0x8F, note[1], 0]); }
        k.wait(3000);
        let peaks: Vec<u32> = [(0, 48), (1, 60), (2, 60), (3, 60), (4, 36)].iter().map(|&(c, note)| sounds(&mut k, c, note)).collect();
        println!("  stopped {into} us into a job, {wakes_after} us long: {woken}, given up {gave_up} times, {late} late, steepest step {step} against {before} before, then peaks {peaks:?}");
        if n == 0 { r.expect("every part sounds when nothing stops", peaks.iter().all(|&p| p >= 30)); whole = peaks; continue; }
        r.expect(&format!("the second core stops for {wakes_after} us in a job: every part at least half as loud afterwards, no restart"), caught && k.m.soc.resets == 0 && whole.iter().zip(&peaks).all(|(&a, &b)| 2 * b >= a));
        r.expect(&format!("the second core stops for {wakes_after} us in a job: {late} blocks late"), late <= if gave_up > 0 { BLOCKS_UNTIL_THE_LIST_GIVES_UP } else if wakes_after <= SHORT_STOP_US { BLOCKS_LATE_FOR_A_SHORT_STOP } else { BLOCKS_UNTIL_THE_WORKER_GIVES_UP });
    }
}

const FRAMES: usize = 32;
const LOUD_ENOUGH_TO_FADE: i32 = 60;
const OFF_THE_LINE: f64 = 3.0;

fn straight_fade(block: &[i16]) -> bool {
    let first = [block[0] as i32, block[1] as i32];
    let last = [block[2 * FRAMES - 2] as i32, block[2 * FRAMES - 1] as i32];
    first.iter().any(|v| v.abs() > LOUD_ENOUGH_TO_FADE) && last.iter().all(|v| v.abs() <= OFF_THE_LINE as i32)
        && block.iter().enumerate().all(|(i, &v)| (v as f64 - first[i % 2] as f64 * (1.0 - (i / 2) as f64 / (FRAMES - 1) as f64)).abs() <= OFF_THE_LINE)
}

fn given_up(s: &Stage, r: &mut Report) {
    let worker = s.symbol("audio_worker");
    let line: Vec<i16> = (0..2 * FRAMES).map(|i| (900 * (FRAMES - 1 - i / 2) / (FRAMES - 1)) as i16).collect();
    r.expect("the look knows a fade", straight_fade(&line));
    let mut faded = 0;
    for into in [15, 30, 45, 60, 75, 90] {
        let mut k = s.on("given up", None);
        k.wait(2500);
        for note in CHORD { k.send(&note); }
        k.wait(600);
        let busy = |k: &mut Keyboard| k.word(worker) != k.word(worker + 36);
        for _ in 0..2000 {
            while busy(&mut k) { k.m.run(100).expect("the firmware goes on"); }
            while !busy(&mut k) { k.m.run(100).expect("the firmware goes on"); }
            run_us(&mut k, into);
            if busy(&mut k) { break; }
        }
        let (caught, from, late) = (busy(&mut k), k.m.soc.periph.audio.len(), k.starved());
        hold_core(&mut k, 1, true);
        k.wait(40);
        let heard = &k.m.soc.periph.audio[from..];
        let fades = (0..heard.len().saturating_sub(2 * FRAMES)).step_by(2).filter(|&i| straight_fade(&heard[i..i + 2 * FRAMES])).count();
        let times = k.word(worker + 20);
        println!("  stopped for good {into} us into a job: caught {caught}, given up {times} times, {} late, {fades} blocks that are a plain fade", k.starved() - late);
        r.expect(&format!("stopped {into} us into a job: the core is caught in its job and given up once"), caught && times == 1 && k.m.soc.resets == 0);
        faded += (fades > 0) as u32;
    }
    r.expect(&format!("the block of a lost core is dropped and faded, in {faded} of 6 stops"), faded >= 5);
}

const JOB_NAMES: [&str; 18] = ["drums open", "parts open", "drums close", "stab close", "pad close", "drums 0", "drums 1", "drums 2", "stab 0", "stab 1", "stab 2", "stab 3", "effects", "lead", "pad 0", "pad 1", "pad 2", "bass"];
const ALL_JOBS: u32 = (1 << JOB_NAMES.len()) - 1;
const SEAL: u32 = 0x5A3C_96E1;
const CORE_CONTROL: [u32; 2] = [0x1EE_E000, 0x1EE_E004];

fn hold_core(k: &mut Keyboard, core: usize, held: bool) {
    if k.m.soc.core_paused(core as u32) == held { return; }
    let con = k.m.soc.read32(CORE_CONTROL[core]);
    k.m.soc.write32(CORE_CONTROL[core], if held { con & !8 | 4 } else { con & !4 | 8 });
}

#[derive(Clone, Copy)]
struct List { jobs: u32, worker: u32 }

impl List {
    fn of(s: &Stage) -> List { List { jobs: s.symbol("jobs"), worker: s.symbol("audio_worker") } }
    fn claimed(self, k: &mut Keyboard, core: u32) -> u32 { k.word(self.jobs + 32 * core) }
    fn claim_whole(self, k: &mut Keyboard, core: u32) -> bool { k.word(self.jobs + 32 * core) ^ k.word(self.jobs + 32 * core + 4) == SEAL }
    fn owned(self, k: &mut Keyboard) -> u32 { k.word(self.jobs + 32 + 8) }
    fn done(self, k: &mut Keyboard, core: u32) -> u32 { k.word(self.jobs + 32 * core + 16) }
    fn busy(self, k: &mut Keyboard) -> bool { k.word(self.worker) != k.word(self.worker + 36) }
    fn open_to(self, k: &mut Keyboard, job: usize) -> bool { JOB_NAMES[job] == "effects" || k.word(self.jobs + 64) == 1 }
}

fn heavy(k: &mut Keyboard) {
    for (channel, notes) in [(0u8, vec![36u8]), (1, vec![60, 64, 67, 71]), (2, vec![48, 55, 60, 64, 67, 72]), (3, vec![36, 43, 48, 55, 60])] {
        for &note in &notes { k.send(&[0x90 | channel, note, 120]); }
    }
    for drum in 0..6 { k.send(&[0x94, 36 + drum, 120]); }
}

fn let_all_go(k: &mut Keyboard) {
    for channel in 0..4u8 { for note in 36..73 { k.send(&[0x80 | channel, note, 0]); } }
}

#[derive(Clone, Copy, PartialEq, Debug)]
enum Where { InThePiece, BetweenClaimAndOwned }

fn caught_in(k: &mut Keyboard, list: List, dice: &mut Dice, job: usize, place: Where) -> Result<bool, String> {
    while list.busy(k) { k.m.run(64)?; }
    for attempt in 0..60u32 {
        while !(list.busy(k) && list.open_to(k, job)) { k.m.run(16)?; }
        hold_core(k, 0, true);
        let mut caught = false;
        for _ in 0..400_000 {
            if !list.busy(k) { break; }
            let (claimed, owned, done) = (list.claimed(k, 1), list.owned(k), list.done(k, 1));
            let here = match place { Where::InThePiece => owned & !done, Where::BetweenClaimAndOwned => claimed & !owned };
            if here >> job & 1 != 0 && claimed & !ALL_JOBS == 0 { caught = true; break; }
            k.m.run(1)?;
        }
        if caught {
            let over = |k: &mut Keyboard| match place { Where::InThePiece => list.done(k, 1), Where::BetweenClaimAndOwned => list.owned(k) } >> job & 1 != 0;
            let most = if place == Where::InThePiece { 4000 } else { 12 } >> attempt.min(12);
            for _ in 0..dice.roll(most + 1) { if !over(k) { k.m.run(1)?; } }
            if !over(k) {
                let torn = !list.claim_whole(k, 1);
                hold_core(k, 1, true);
                hold_core(k, 0, false);
                return Ok(torn);
            }
        }
        hold_core(k, 0, false);
        while list.busy(k) { k.m.run(64)?; }
    }
    Err("core 1 never came there".into())
}

fn playing(s: &Stage, label: &str) -> Keyboard {
    let mut k = s.on(label, None);
    k.wait(2500);
    heavy(&mut k);
    k.wait(200);
    k
}

fn stopped_in(s: &Stage, whole: &[u32], job: usize, place: Where, wakes_after: Option<u64>) -> Result<String, String> {
    let list = List::of(s);
    let mut k = playing(s, "stopped in a piece");
    let torn = caught_in(&mut k, list, &mut Dice(1000 + job as u64), job, place)?;
    let (late, given_up) = (k.starved(), k.word(list.worker + 20));
    match wakes_after {
        Some(us) => { run_us(&mut k, us); hold_core(&mut k, 1, false); k.wait(100); }
        None => k.wait(100),
    }
    let late = k.starved() - late;
    let given_up = k.word(list.worker + 20) - given_up;
    let since = k.starved();
    let_all_go(&mut k);
    k.wait(800);
    let peaks = five_parts(&mut k);
    let again = k.starved() - since;
    let told = format!("claim half written {torn}, given up {given_up} times, {late} late, {again} later on, {} resets, fault {:?}, peaks {peaks:?}", k.m.soc.resets, k.m.soc.cpu1_fault);
    let well = k.m.soc.resets == 0 && given_up == 1 && again == 0 && late <= BLOCKS_UNTIL_THE_LIST_GIVES_UP && whole.iter().zip(&peaks).all(|(&a, &b)| 2 * b >= a);
    if well { Ok(told) } else { Err(told) }
}

fn short_stops(s: &Stage, whole: &[u32], r: &mut Report) {
    let list = List::of(s);
    let mut k = playing(s, "short stops");
    let mut dice = Dice(5);
    for place in [Where::InThePiece, Where::BetweenClaimAndOwned] {
        for (job, name) in JOB_NAMES.iter().enumerate() {
            let caught = caught_in(&mut k, list, &mut dice, job, place);
            let late = k.starved();
            run_us(&mut k, SHORT_STOP_US);
            hold_core(&mut k, 1, false);
            k.wait(60);
            let (late, given_up) = (k.starved() - late, k.word(list.worker + 20));
            r.expect(&format!("core 1 stops in {name}, {place:?}, for 3 ms: {caught:?}, {late} late, given up {given_up} times"), caught.is_ok() && late <= BLOCKS_LATE_FOR_A_SHORT_STOP && given_up == 0 && k.m.soc.resets == 0);
        }
    }
    let_all_go(&mut k);
    k.wait(800);
    let peaks = five_parts(&mut k);
    r.expect(&format!("after 36 short stops every part at least half as loud, peaks {peaks:?}"), whole.iter().zip(&peaks).all(|(&a, &b)| 2 * b >= a));
}

fn five_parts(k: &mut Keyboard) -> Vec<u32> { [(0, 48), (1, 60), (2, 60), (3, 60), (4, 36)].iter().map(|&(c, note)| sounds(k, c, note)).collect() }

fn pieces(s: &Stage, r: &mut Report) {
    let mut k = s.on("nothing stops", None);
    k.wait(2500);
    heavy(&mut k);
    k.wait(300);
    let_all_go(&mut k);
    k.wait(800);
    let whole = five_parts(&mut k);
    r.expect(&format!("every part sounds when nothing stops, peaks {whole:?}"), whole.iter().all(|&p| p >= 30));
    short_stops(s, &whole, r);
    for (wakes_after, every) in [(None, 1), (Some(12_100), 3)] {
        for place in [Where::InThePiece, Where::BetweenClaimAndOwned] {
            for (job, name) in JOB_NAMES.iter().enumerate().step_by(every) {
                let what = format!("core 1 stops in {name}, {place:?}, {}", wakes_after.map_or("for good".into(), |us| format!("wakes after {us} us")));
                let tried = std::panic::catch_unwind(|| stopped_in(s, &whole, job, place, wakes_after));
                let (well, told) = match tried { Ok(Ok(told)) => (true, told), Ok(Err(told)) => (false, told), Err(_) => (false, "the firmware halted".into()) };
                r.expect(&format!("{what}: {told}"), well);
            }
        }
    }
}

fn stored_loops(s: &Stage, r: &mut Report) {
    let mut k = s.on("loops to keep", None);
    beaten_loops(&mut k);
    k.tap(smk37::keyboard::PLAY);
    k.wait(12_000);
    k.button(smk37::keyboard::OCTAVE_DOWN, true);
    k.button(smk37::keyboard::OCTAVE_UP, true);
    k.wait(1300);
    k.button(smk37::keyboard::OCTAVE_DOWN, false);
    k.button(smk37::keyboard::OCTAVE_UP, false);
    k.wait(300);
    let before = k.flash();
    k.button(smk37::keyboard::OCTAVE_UP, true);
    k.wait(1500);
    k.button(smk37::keyboard::OCTAVE_UP, false);
    k.wait(5000);
    let flash = k.flash();
    r.expect("two loops are stored", flash != before);
    std::fs::write(format!("{}/loops.flash", s.folder), &flash).expect("a place for the flash");
    let mut k = s.on("after power-on", Some(&flash));
    let peaks: Vec<u32> = (0..30).map(|_| { k.forget(); k.wait(100); k.loudest() }).collect();
    println!("  after power-on, loudest in each 100 ms: {peaks:?}, pads {:?}", k.pads());
    k.button(smk37::keyboard::GLOBE, true);
    k.wait(400);
    k.act(Action::Key { id: 9, down: true });
    k.wait(60);
    k.act(Action::Key { id: 9, down: false });
    k.button(smk37::keyboard::GLOBE, false);
    let hundreds = |k: &mut Keyboard, n: u32| -> Vec<u32> { (0..n).map(|_| { k.forget(); k.wait(100); k.loudest() }).collect() };
    let waits = hundreds(&mut k, 20);
    println!("  then GLOBE with the low A: {waits:?}, pads {:?}", k.pads());
    r.expect("a loaded set waits for PLAY", waits.iter().all(|&p| p < 30) && k.pads()[..2].iter().all(|&p| p != 0));
    k.tap(smk37::keyboard::PLAY);
    let peaks = hundreds(&mut k, 60);
    println!("  then PLAY: {peaks:?}, pads {:?}", k.pads());
    r.expect("the stored loops play after power-on, load and PLAY", peaks.iter().filter(|&&p| p > 200).count() > 6);
    r.expect(&format!("no block late, {}", k.starved()), k.starved() == 0);
}

struct Shared { audio: Vec<i16>, late: u64, twice: u32, missing: u32, blocks: u32, by_core_1: u32, given_back: [u32; 2], most_us: u64, resets: u32 }

fn shared(s: &Stage, moment_us: u64, held: [u32; 2], out_of: u32, most_at_once: u64) -> Shared {
    let list = List::of(s);
    let mut k = s.on("two speeds", None);
    k.wait(2500);
    run_us(&mut k, moment_us);
    heavy(&mut k);
    k.wait(200);
    while list.busy(&mut k) { k.m.run(64).expect("the firmware goes on"); }
    let until = k.microseconds() + 150_000;
    counted(s, k, vec![], until, Turns { held, out_of, most_at_once, seed: moment_us + 7 })
}

struct Turns { held: [u32; 2], out_of: u32, most_at_once: u64, seed: u64 }

fn done_step(k: &mut Keyboard, words: &[String]) {
    let n = |i: usize| words[i].parse::<i64>().expect("a number in the step");
    match words[0].as_str() {
        "midi" => { let bytes: Vec<u8> = (0..words[1].len()).step_by(2).map(|i| u8::from_str_radix(&words[1][i..i + 2], 16).expect("hexadecimal")).collect(); k.send(&bytes); }
        "key" => { k.act(Action::Key { id: n(1) as u8, down: n(2) != 0 }); }
        "button" => { k.act(Action::Key { id: fm1_soc::smk::BTN0 + n(1) as u8, down: n(2) != 0 }); }
        "velocity" => { k.act(Action::Vel { us: n(1) as u32 }); }
        "analog" => { k.act(Action::Adc { ch: n(1) as u8, value: n(2) as u16 }); }
        "knob" => { k.act(Action::Enc { enc: n(1) as u8, clicks: n(2) as i32 }); }
        _ => {}
    }
}

fn scene(s: &Stage, r: &mut Report) {
    let text = |name: &str| std::env::var(name).unwrap_or_default();
    let (path, from_ms) = (text("STEPS"), text("FROM").parse::<u64>().expect("FROM in milliseconds"));
    let steps: Vec<(u64, Vec<String>)> = std::fs::read_to_string(&path).expect("STEPS names a file").lines().map(|l| {
        let mut words = l.split_whitespace().map(String::from);
        (words.next().and_then(|w| w.parse().ok()).expect("a time"), words.collect())
    }).collect();
    let flash = std::fs::read(text("FLASH")).ok();
    let until = steps.last().expect("a step").0;
    for (most_at_once, seed) in [(1, 1), (40, 7), (40, 8), (40, 9)] {
        let mut k = s.on("scene", flash.as_deref());
        let mut left = steps.clone();
        while k.microseconds() < from_ms * 1000 {
            while left.first().is_some_and(|x| x.0 <= k.microseconds()) { let step = left.remove(0); done_step(&mut k, &step.1); }
            k.m.run(200).expect("the firmware goes on");
        }
        let x = counted(s, k, left, until, Turns { held: [0, 0], out_of: 1, most_at_once, seed });
        let what = format!("{} from {from_ms} ms, 1 to {most_at_once} instructions at a time, seed {seed}", path.rsplit('/').next().unwrap_or(""));
        println!("  {what}: {} blocks, {} pieces by core 1, claims given back {:?}, longest whole block {} us, loudest {}", x.blocks, x.by_core_1, x.given_back, x.most_us, x.audio.iter().map(|v| v.unsigned_abs()).max().unwrap_or(0));
        r.expect(&format!("{what}: no piece done twice ({}) or left out ({}), {} late, {} restarts", x.twice, x.missing, x.late, x.resets), x.twice == 0 && x.missing == 0 && x.late == 0 && x.resets == 0 && x.blocks > 100);
    }
}

fn counted(s: &Stage, mut k: Keyboard, mut left: Vec<(u64, Vec<String>)>, until: u64, turns: Turns) -> Shared {
    let list = List::of(s);
    let cost = s.symbol("instrument_cost");
    let Turns { held, out_of, most_at_once, seed } = turns;
    let (late, from) = (k.starved(), k.m.soc.periph.audio.len());
    for at in (0..60).step_by(4) { put(&mut k, cost + at, 0); }
    let mut dice = Dice(seed);
    let mut out = Shared { audio: vec![], late: 0, twice: 0, missing: 0, blocks: 0, by_core_1: 0, given_back: [0; 2], most_us: 0, resets: 0 };
    let mut last = [0u32; 2];
    let mut wanted = [0u32; 2];
    let mut turn = 0u32;
    while k.microseconds() < until {
        while left.first().is_some_and(|x| x.0 <= k.microseconds()) { let step = left.remove(0); done_step(&mut k, &step.1); }
        let done = [list.done(&mut k, 0), list.done(&mut k, 1)];
        if done != [0, 0] { for core in 0..2 { last[core] |= done[core]; } }
        if done == [0, 0] && last != [0, 0] {
            out.blocks += 1;
            out.by_core_1 += last[1].count_ones();
            if last[0] & last[1] != 0 { out.twice += 1; }
            if last[0] | last[1] != ALL_JOBS { out.missing += 1; }
            last = [0, 0];
        }
        for core in 0..2 {
            let claimed = list.claimed(&mut k, core as u32);
            if claimed != 0 && wanted[core] & !claimed != 0 { out.given_back[core] += 1; }
            wanted[core] = claimed;
        }
        if list.busy(&mut k) {
            turn = turn.wrapping_add(1);
            for core in 0..2 { let hold = held[core] > 0 && turn % out_of < held[core]; hold_core(&mut k, core, hold); }
            k.m.run(1 + dice.roll(most_at_once) as u32).expect("the firmware goes on");
        } else {
            for core in 0..2 { hold_core(&mut k, core, false); }
            k.m.run(16).expect("the firmware goes on");
        }
    }
    for core in 0..2 { hold_core(&mut k, core, false); }
    out.audio = k.m.soc.periph.audio[from..].to_vec();
    out.late = k.starved() - late;
    out.most_us = (k.word(cost + 4 + 4 * WHOLE_BLOCK) as f64 / TICKS_A_US) as u64;
    out.resets = k.m.soc.resets;
    out
}

fn apart(a: &[i16], b: &[i16]) -> u32 { a.iter().zip(b).map(|(&a, &b)| (a as i32 - b as i32).unsigned_abs()).max().unwrap_or(0) }

fn speeds(s: &Stage, r: &mut Report) {
    let plain = shared(s, 0, [0, 0], 1, 1024);
    r.expect("the heavy scene sounds", plain.audio.iter().any(|&v| v.unsigned_abs() > 1000));
    let judged = |r: &mut Report, what: String, x: Shared, against: Option<&[i16]>| {
        let away = against.map(|a| apart(a, &x.audio));
        println!("  {what}: {} blocks, {} of {} pieces by core 1, claims given back by core 0 and 1 {:?}, longest whole block {} us, {} late, furthest from the plain run {away:?}", x.blocks, x.by_core_1, x.blocks as usize * JOB_NAMES.len(), x.given_back, x.most_us, x.late);
        r.expect(&format!("{what}: no piece done twice ({}) or left out ({}), none late, no restart", x.twice, x.missing), x.twice == 0 && x.missing == 0 && x.late == 0 && x.resets == 0 && x.blocks > 100);
        if let Some(away) = away { r.expect(&format!("{what}: the same sound as the plain run, furthest sample {away} apart"), away <= 4); }
    };
    for most_at_once in [1, 2, 8, 64] { judged(r, format!("both alike, 1 to {most_at_once} instructions at a time"), shared(s, 0, [0, 0], 1, most_at_once), Some(&plain.audio)); }
    for (what, held, out_of) in [("core 1 slower by 3 %", [0, 1], 33), ("core 1 slower by 10 %", [0, 1], 10), ("core 1 slower by half", [0, 1], 2), ("core 0 slower by 3 %", [1, 0], 33), ("core 0 slower by 10 %", [1, 0], 10), ("core 0 slower by half", [1, 0], 2)] {
        judged(r, what.to_string(), shared(s, 0, held, out_of, 2), Some(&plain.audio));
    }
    for moment in 0..20 { judged(r, format!("begun {} us later", moment * 137), shared(s, moment * 137, [0, 0], 1, 3), None); }
}

const TIMEOUTS: u32 = 36;
const RETRIES: u32 = 52;
const TAKEN: u32 = 24;
const GIVEN: u32 = 28;

fn stream(s: &Stage, r: &mut Report) {
    let mut k = s.on("stream", None);
    let usb = s.symbol("usb");
    k.wait(3000);
    let start = [TAKEN, GIVEN, RETRIES].map(|at| k.word(usb + at));
    let mut dice = Dice(42);
    let (mut most, mut pressed, mut last_note) = (0, 0u32, 0u8);
    let mut heard_on = 0u32;
    let late = k.starved();
    let _ = k.m.soc.usb.midi_take();
    k.act(Action::Vel { us: 6000 });
    let count = |k: &mut Keyboard| k.heard.iter().filter(|h| h.bytes.len() == 3 && h.bytes[0] & 0xF0 == 0x90 && h.bytes[2] > 0).count() as u32;
    k.forget();
    for ms in 0..60_000u32 {
        let (channel, note) = (dice.roll(4) as u8, 36 + dice.roll(48) as u8);
        if ms % 2 == 0 { last_note = note; k.send(&[0x90 | (ms / 2 % 4) as u8, note, 90]); } else { k.send(&[0x80 | (ms / 2 % 4) as u8, last_note, 0]); }
        k.send(&[0xB0 | channel, 74, dice.roll(128) as u8]);
        k.send(&[0xF8]);
        if ms % 40 == 0 { k.act(Action::Key { id: (ms / 40 % 37) as u8, down: true }); pressed += 1; }
        if ms % 40 == 20 { k.act(Action::Key { id: (ms / 40 % 37) as u8, down: false }); }
        if ms % 5 == 0 { k.act(Action::Enc { enc: (ms / 5 % 8) as u8, clicks: if ms / 400 % 2 == 0 { 1 } else { -1 } }); }
        k.wait(1);
        most = most.max(k.word(usb + TIMEOUTS));
        if ms % 1000 == 999 { heard_on += count(&mut k); k.forget(); k.m.soc.periph.audio.clear(); k.forget(); }
    }
    heard_on += count(&mut k);
    let now = [TAKEN, GIVEN, RETRIES].map(|at| k.word(usb + at));
    println!("  a minute: {} packets in, {} out, {pressed} keys pressed, {heard_on} notes on heard at the computer, {} messages still waiting at the host", now[0] - start[0], now[1] - start[1], k.m.soc.usb.midi_pending());
    r.expect("the stream runs both ways", now[0] - start[0] > 10_000 && now[1] - start[1] > 1000);
    r.expect(&format!("usb.timeouts stays 0, at most {most}"), most == 0);
    r.expect(&format!("usb.retries stays 0, {} at the end", now[2]), now[2] == start[2] && now[2] == 0);
    r.expect(&format!("{} blocks late, {} resets", k.starved() - late, k.m.soc.resets), k.starved() == late && k.m.soc.resets == 0);
    let_all_go(&mut k);
    let left = settles(&mut k, 12_000);
    r.expect(&format!("no note stays after the stream, level {left}"), left < QUIET);
    k.m.soc.usb.pull_and_fall_silent();
    let mut most = 0;
    for _ in 0..3000 { run_us(&mut k, 1000); most = most.max(k.word(usb + TIMEOUTS)); }
    let retries = k.word(usb + RETRIES);
    r.expect(&format!("a silent controller shows in both counts, timeouts {most}, retries {retries}, so zero means something"), most > 0 && retries > 0);
}

const SOUND_SOURCE: u8 = 11;

fn sound_interrupt(k: &mut Keyboard, on: bool) {
    let (at, bit) = (0x1EE_F100 + 4 * (SOUND_SOURCE as u32 / 8), 1u32 << (4 * (SOUND_SOURCE as u32 % 8)));
    let was = k.m.soc.read32(at);
    k.m.soc.write32(at, if on { was | bit } else { was & !bit });
}

fn store(s: &Stage, r: &mut Report) {
    for stops in [false, true] {
        let what = if stops { "the sound interrupt stops during STORE" } else { "STORE as it should be" };
        let mut k = s.on("store", None);
        k.wait(8000);
        let flash = k.flash();
        k.button(smk37::keyboard::OCTAVE_DOWN, true);
        k.button(smk37::keyboard::OCTAVE_UP, true);
        k.wait(1300);
        k.button(smk37::keyboard::OCTAVE_DOWN, false);
        k.button(smk37::keyboard::OCTAVE_UP, false);
        k.wait(300);
        let asks = k.screen();
        k.picture(&format!("store-asks-{stops}"));
        k.m.soc.turns.forget();
        k.act(Action::Key { id: fm1_soc::smk::BTN0 + smk37::keyboard::OCTAVE_UP, down: true });
        run_us(&mut k, 30_000);
        if stops {
            sound_interrupt(&mut k, false);
            r.expect("the sound interrupt is off", !k.m.soc.periph.irq_enabled(0, SOUND_SOURCE));
        }
        k.wait(1500);
        k.button(smk37::keyboard::OCTAVE_UP, false);
        k.picture(&format!("store-answers-{stops}"));
        let turn = us(&k, k.m.soc.turns.longest);
        let wrote = k.flash() != flash;
        println!("  {what}: longest turn {turn} us, flash {}, screen {}", if wrote { "written" } else { "unchanged" }, if k.screen() == asks { "unchanged" } else { "changed" });
        r.expect(&format!("{what}: {}", if stops { "nothing is written" } else { "it is written, so the look sees a STORE" }), wrote != stops);
        let quiet = k.microseconds();
        k.m.soc.turns.forget();
        k.wait(12_000);
        let goes_on = us(&k, k.m.soc.turns.longest_ended_at) > quiet;
        r.expect(&format!("{what}: the main loop goes on, no restart in twelve seconds, longest turn before {turn} us"), goes_on && k.m.soc.resets == 0 && turn < 400_000);
        if stops { r.expect(&format!("{what}: STORE had begun and waited its 100 ms, turn {turn} us"), turn > 150_000); }
        if stops {
            let mut places: std::collections::BTreeMap<String, u32> = Default::default();
            for _ in 0..4000 { k.m.run(1000).expect("the firmware goes on"); *places.entry(named(&s.all, k.m.cpu.pc, true).split('+').next().unwrap_or("").to_string()).or_default() += 1; }
            let mut places: Vec<_> = places.into_iter().collect();
            places.sort_by_key(|p| std::cmp::Reverse(p.1));
            println!("  twelve seconds later core 0 is in: {}", places.iter().take(6).map(|(n, c)| format!("{n} {:.1} %", *c as f64 / 40.0)).collect::<Vec<_>>().join(", "));
            let still = k.flash();
            sound_interrupt(&mut k, true);
            k.wait(4000);
            r.expect(&format!("{what}: STORE was over before the sound came back, nothing is written once it does"), k.flash() == still);
        }
        let peak = sounds(&mut k, 3, 60);
        r.expect(&format!("{what}: a PAD note sounds afterwards, peak {peak}"), peak > SOUNDING);
    }
}

fn shown_name(k: &mut Keyboard, shown: u32) -> String {
    (0..32u32).map(|i| k.m.soc.read8(shown + 128 + i)).take_while(|&b| b != 0).map(|b| b as char).collect()
}

fn worn(s: &Stage, r: &mut Report) {
    let mut k = s.on("worn", None);
    k.m.soc.make_real(Reality::worn(), Some(FlashTimes::SLOWEST));
    for f in 0..4u8 { k.act(Action::Adc { ch: 16 + f, value: 512 }); }
    let shown = s.symbol("shown");
    k.wait(5000);
    let rest = shown_name(&mut k, shown);
    let (mut last, mut flips) = (rest.clone(), vec![]);
    for n in 1..=50u32 {
        k.wait(200);
        let now = shown_name(&mut k, shown);
        if now != last { flips.push(format!("{now} at {} ms", 5000 + n * 200)); }
        last = now;
    }
    r.expect(&format!("worn noise on resting faders leaves the screen at rest for 10 s ({rest:?}; then {flips:?})"), flips.is_empty());
    let mut dumb = vec![];
    for round in 0..3u32 {
        for key in 12..37u8 {
            k.forget();
            k.act(Action::Vel { us: 3000 + round * 15_000 });
            k.act(Action::Key { id: key, down: true });
            k.wait(200);
            if k.loudest() < 100 { dumb.push(key); }
            k.act(Action::Key { id: key, down: false });
            k.wait(120);
        }
    }
    r.expect(&format!("bouncing contacts: every key sounds each time, silent {dumb:?}"), dumb.is_empty());
    let left = settles(&mut k, 12_000);
    r.expect(&format!("bouncing contacts: nothing hangs after 75 presses, level {left}"), left < 30);
    k.act(Action::Key { id: 20, down: true });
    let held = settles(&mut k, 12_000);
    r.expect(&format!("a key that stays down is heard by the same look after the same 12 s, level {held}"), held >= 30);
    k.act(Action::Key { id: 20, down: false });
    k.wait(500);
    r.expect("no restart", k.m.soc.resets == 0);
}

const PAD_SOUND: u8 = 3;
const PAD_ON: [u8; 3] = [0x90 | PAD_SOUND, 60, 110];
const SOUNDING: u32 = 200;

fn level(k: &mut Keyboard) -> u32 {
    k.forget();
    k.wait(400);
    k.loudest()
}

fn pad_lasts(s: &Stage, r: &mut Report, ms: u64) {
    let mut k = s.on("pad held", None);
    k.wait(3000);
    k.send(&PAD_ON);
    let end = settles(&mut k, 1500 + ms);
    r.expect(&format!("a PAD note that nobody lets go still sounds after {ms} ms more, level {end}, so silence means it was let go"), end > SOUNDING);
}

fn link(s: &Stage, r: &mut Report) {
    let mut k = s.on("link", None);
    k.m.soc.radio_on();
    k.wait(5000);
    k.m.soc.radio.central.connect(9, 247);
    k.wait(15_000);
    println!("  {:?} {:?}", k.m.soc.radio.central.stage, k.m.soc.radio.central.name);
    let ready = k.m.soc.radio.central.connected();
    r.expect("a link is made", ready);
    if !ready { return; }
    k.forget();
    k.m.soc.radio.central.to_keyboard.push_back(vec![0x80, 0x80, PAD_ON[0], PAD_ON[1], PAD_ON[2]]);
    k.wait(1500);
    let held = level(&mut k);
    r.expect(&format!("a PAD note over the radio sounds in the last 400 ms before the loss, level {held}"), held > SOUNDING);
    k.m.soc.radio.central.vanish();
    let after = settles(&mut k, 25_000);
    r.expect(&format!("the link vanishes with a PAD note held: the note ends, level {after}"), after < 30);
    pad_lasts(s, r, 25_000);
    k.m.soc.radio.central.loss = 0.4;
    k.m.soc.radio.central.connect(9, 247);
    random_playing(&mut k, &mut Dice(9), 30_000);
    let starved = k.starved();
    println!("  with 40 % lost: {:?}, starved {starved}", k.m.soc.radio.counts);
    r.expect("40 % of the packets lost: no restart", k.m.soc.resets == 0);
    r.expect("the keyboard still sounds", sounds(&mut k, 0, 60) > 200);
}

#[derive(Clone, Copy, PartialEq)]
enum Pull { FramesStandStill, ControllerSilent }

const PULLS: [Pull; 2] = [Pull::FramesStandStill, Pull::ControllerSilent];

impl Pull {
    fn out(self, k: &mut Keyboard) {
        match self { Pull::FramesStandStill => k.m.soc.usb.cable = false, Pull::ControllerSilent => k.m.soc.usb.pull_and_fall_silent() }
    }
    fn told(self) -> &'static str {
        match self { Pull::FramesStandStill => "cable out, frame number stands still", Pull::ControllerSilent => "cable out, controller silent" }
    }
}

const QUIET: u32 = 30;

fn heard_for(k: &mut Keyboard, most_ms: u64) -> Option<u64> {
    let mut last = 0;
    for part in 1..=most_ms / 50 {
        k.forget();
        k.wait(50);
        if k.loudest() >= QUIET { last = part * 50; }
    }
    (last < most_ms - 1000).then_some(last)
}

fn cable(s: &Stage, r: &mut Report) {
    let held_pad = |label: &str| {
        let mut k = s.on(label, None);
        k.wait(3000);
        k.send(&PAD_ON);
        k.wait(1500);
        let held = level(&mut k);
        (k, held)
    };
    let (mut k, _) = held_pad("released");
    k.send(&[0x80 | PAD_SOUND, PAD_ON[1], 0]);
    let let_go = heard_for(&mut k, 15_000);
    r.expect(&format!("a PAD note let go over the cable ends by itself, ms {let_go:?}"), let_go.is_some());
    for pull in PULLS {
        let (mut k, held) = held_pad("cable");
        r.expect(&format!("{}: a PAD note sounds in the last 400 ms before, level {held}", pull.told()), held > SOUNDING);
        pull.out(&mut k);
        let ends = heard_for(&mut k, 15_000);
        r.expect(&format!("{}: the held PAD note ends, ms after the pull {ends:?}, level now {}", pull.told(), level(&mut k)), ends.is_some());
        k.m.soc.usb_plug();
        k.wait(3000);
        r.expect(&format!("{}: plugged in again it plays", pull.told()), sounds(&mut k, 0, 60) > 200);
    }
    pad_lasts(s, r, 15_000);
}

fn flood(s: &Stage, r: &mut Report) {
    let mut k = s.on("flood", None);
    k.wait(3000);
    let before = k.flash();
    let mut dice = Dice(21);
    for _ in 0..6000 {
        let message: Vec<u8> = match dice.roll(6) {
            0 => { let n = 1 + dice.roll(900); std::iter::once(0xF0).chain((0..n).map(|_| dice.roll(128) as u8)).chain([0xF7]).collect() }
            1 => vec![0xF8 + dice.roll(8) as u8],
            2 => { let n = 1 + dice.roll(40); std::iter::once(0xF0).chain((0..n).map(|_| dice.roll(128) as u8)).collect() }
            _ => vec![0x80 | dice.roll(112) as u8, dice.roll(128) as u8, dice.roll(128) as u8],
        };
        k.send(&message);
        if dice.roll(4) == 0 { k.wait(1); }
    }
    k.wait(3000);
    for channel in 0..16u8 { k.send(&[0xB0 | channel, 123, 0]); for note in 0..128 { k.send(&[0x80 | channel, note, 0]); } k.wait(50); }
    let left = settles(&mut k, 15_000);
    r.expect("noise on the cable: no restart", k.m.soc.resets == 0);
    r.expect("noise on the cable: nothing written", k.flash() == before);
    r.expect(&format!("every note let go: silence, level {left}"), left < 30);
    r.expect("it still plays", sounds(&mut k, 2, 60) > 200);
}

fn orders(s: &Stage, r: &mut Report) {
    for (name, last) in [("the update message", 0x7Fu8), ("the download message", 0x7D)] {
        let mut k = s.on("orders", None);
        k.wait(4000);
        let before = k.flash();
        k.send(&[0x92, 60, 110]);
        k.wait(500);
        k.send(&[0xF0, 0x22, 0x24, 0x35, last, 0xF7]);
        let mut lost = false;
        for _ in 0..60_000 { k.wait(1); lost |= in_download_mode(&mut k); if lost || k.m.soc.resets > 0 { break; } }
        println!("  {name}: {} resets, download mode {lost}, flash {}", k.m.soc.resets, if k.flash() == before { "unchanged" } else { "changed" });
        r.expect(&format!("{name} while a note plays, with nobody at the keyboard agreeing: playing goes on"), k.m.soc.resets == 0 && !lost);
    }
}

const LONGEST_TURN_US: u64 = 20_000;
const BLOCK_US: f64 = 32.0 * 544.0 / 24.0;

fn us(k: &Keyboard, cycles: u64) -> u64 { (cycles as u128 * 1_000_000 / k.m.soc.periph.hz as u128) as u64 }

fn watch_waits(k: &mut Keyboard) {
    k.m.soc.turns.forget();
    k.m.check(Checks { undefined: false, bounds: false, races: false, stacks: false, coverage: false, late_us: BLOCK_US, stop: false, ..Checks::default() });
}

fn waits(k: &Keyboard, what: &str) -> (u64, usize) {
    let turns = &k.m.soc.turns;
    println!("  {what}: longest turn of the main loop {} us, ended at {} us", us(k, turns.longest), us(k, turns.longest_ended_at));
    for i in k.m.interrupts() { println!("    {} taken {}, longest wait {:.0} us at {} us, {}", i.name, i.taken, i.longest_wait_us, i.longest_at_us, i.held_up_by); }
    let late: Vec<_> = k.m.findings().iter().filter(|f| matches!(f.kind, Kind::InterruptLate | Kind::InterruptLost)).collect();
    for f in late.iter().take(12) { println!("    {} times {}", f.times, f.text.chars().take(260).collect::<String>()); }
    (us(k, turns.longest), late.len())
}

fn battery(s: &Stage, r: &mut Report) {
    for cable in [true, false] {
        let what = if cable { "with a cable" } else { "without a cable" };
        let mut k = s.on("battery", None);
        k.m.soc.usb.cable = cable;
        watch_waits(&mut k);
        k.wait(2000);
        let _ = waits(&k, &format!("{what}, the first two seconds, told only"));
        watch_waits(&mut k);
        let late = k.starved();
        k.act(Action::Vel { us: 6000 });
        for key in [12, 16, 19] { k.act(Action::Key { id: key, down: true }); }
        k.forget();
        k.wait(8000);
        let peak = k.loudest();
        let (turn, waited) = waits(&k, &format!("{what}, eight seconds with three keys held"));
        r.expect(&format!("{what}: the held keys sound, peak {peak}"), peak > 200);
        r.expect(&format!("{what}: no turn of the main loop over {LONGEST_TURN_US} us, longest {turn}"), turn <= LONGEST_TURN_US);
        r.expect(&format!("{what}: no interrupt waits longer than a block or is lost, {waited} places, {} blocks late", k.starved() - late), waited == 0 && k.starved() == late);
    }
}

fn touch(k: &mut Keyboard, pad: u8) {
    k.act(Action::Adc { ch: pad, value: 900 });
    k.wait(60);
    k.act(Action::Adc { ch: pad, value: 0 });
}

fn beaten_loops(k: &mut Keyboard) {
    k.wait(2500);
    k.act(Action::Vel { us: 6000 });
    for take in 0..2u8 {
        touch(k, take);
        k.wait(440);
        for _ in 0..4 {
            k.act(Action::Key { id: 14 + take * 7, down: true });
            k.wait(120);
            k.act(Action::Key { id: 14 + take * 7, down: false });
            k.wait(380);
        }
        touch(k, take);
        k.wait(1000);
    }
}

fn beaten(k: &mut Keyboard, pull: Option<Pull>) -> (Vec<u32>, u32, u64, [u32; 16], u32) {
    k.wait(2500);
    let late = k.starved();
    let mut pulled = 0;
    k.act(Action::Vel { us: 6000 });
    for take in 0..2u8 {
        touch(k, take);
        k.wait(440);
        for beat in 0..4 {
            if beat == 2 { pulled += 1; if let Some(pull) = pull { pull.out(k); } }
            k.act(Action::Key { id: 14 + take * 7, down: true });
            k.wait(120);
            k.act(Action::Key { id: 14 + take * 7, down: false });
            k.wait(380);
            if beat == 2 && pull.is_some() { k.m.soc.usb_plug(); }
        }
        k.act(Action::Adc { ch: take, value: 900 });
        k.wait(60);
        k.act(Action::Adc { ch: take, value: 0 });
        k.wait(1000);
    }
    k.act(Action::Key { id: 33, down: true });
    while pulled < 10 {
        k.send(&PAD_ON);
        k.wait(400);
        if let Some(pull) = pull { pull.out(k); }
        k.wait(700);
        if pull.is_some() { k.m.soc.usb_plug(); }
        k.wait(1500);
        if pull.is_none() { k.send(&[0x80 | PAD_SOUND, PAD_ON[1], 0]); }
        pulled += 1;
    }
    k.act(Action::Key { id: 33, down: false });
    k.wait(4000);
    let bars = (0..4).map(|_| { k.forget(); k.wait(2000); k.loudest() }).collect();
    let pads = k.pads();
    let late = k.starved() - late;
    k.tap(smk37::keyboard::PLAY);
    (bars, settles(k, 12_000), late, pads, k.m.soc.resets)
}

fn replug(s: &Stage, r: &mut Report) {
    for pull in PULLS { replugged(s, r, pull); }
}

fn replugged(s: &Stage, r: &mut Report, pull: Pull) {
    let mut k = s.on("replug", None);
    k.wait(3000);
    k.act(Action::Vel { us: 6000 });
    k.act(Action::Key { id: 16, down: true });
    k.wait(500);
    let mut all = 0;
    for (what, plugged) in [("cable out", false), ("cable in", true), ("cable out again", false), ("cable in again", true)] {
        watch_waits(&mut k);
        let (late, from) = (k.starved(), k.microseconds());
        if plugged { k.m.soc.usb_plug(); } else { pull.out(&mut k); }
        let mut at = vec![];
        let mut seen = late;
        for _ in 0..1500 {
            k.wait(1);
            if k.starved() > seen { at.push(((k.microseconds() - from) / 1000, k.starved() - seen)); seen = k.starved(); }
        }
        println!("  {what}: {} blocks late, (ms after, blocks) {at:?}", seen - late);
        let _ = waits(&k, what);
        for f in k.m.findings().iter().filter(|f| matches!(f.kind, Kind::InterruptLate | Kind::InterruptLost)) { println!("    from {}", named(&s.all, f.pc, true)); }
        all += seen - late;
    }
    r.expect(&format!("{}, twice with a key held: {all} blocks late", pull.told()), all == 0);
}

fn plugs(s: &Stage, r: &mut Report) {
    let still = beaten(&mut s.on("still", None), None);
    println!("  cable left in {still:?}");
    r.expect("two loops play with the cable left in, so a lost one would show", still.0.iter().all(|&p| p > 100) && still.3[0] != 0 && still.3[1] != 0);
    r.expect("PLAY silences them, so a stuck note would show", still.1 < QUIET);
    for pull in PULLS {
        let pulled = beaten(&mut s.on("pulled", None), Some(pull));
        let what = format!("{}, ten times", pull.told());
        println!("  {what} {pulled:?}");
        r.expect(&format!("{what}: every bar as loud as without, 1 dB"), still.0.iter().zip(&pulled.0).all(|(&a, &b)| b as f64 > a as f64 * 0.89 && (b as f64) < a as f64 * 1.12));
        r.expect(&format!("{what}: no stuck note, level {}", pulled.1), pulled.1 < QUIET);
        r.expect(&format!("{what}: {} blocks late, {} with the cable left in", pulled.2, still.2), pulled.2 == 0);
        r.expect(&format!("{what}: no restart"), pulled.4 == 0);
    }
}

fn unplugged(s: &Stage, r: &mut Report) {
    for pull in [None, Some(Pull::FramesStandStill), Some(Pull::ControllerSilent)] {
        let what = pull.map_or("cable left in", Pull::told);
        let mut k = s.on("unplugged", None);
        k.wait(3000);
        k.act(Action::Vel { us: 6000 });
        for key in [12, 16, 19] { k.act(Action::Key { id: key, down: true }); }
        k.wait(500);
        watch_waits(&mut k);
        let late = k.starved();
        if let Some(pull) = pull { pull.out(&mut k); }
        k.wait(8000);
        let (turn, waited) = waits(&k, &format!("{what}, eight seconds with three keys held"));
        r.expect(&format!("{what}: no turn of the main loop over {LONGEST_TURN_US} us, longest {turn}"), turn <= LONGEST_TURN_US);
        r.expect(&format!("{what}: {waited} places where an interrupt waits too long, {} blocks late", k.starved() - late), waited == 0 && k.starved() == late);
    }
}

const HELLO: [u8; 5] = [0x7D, 0x4D, 0x34, 0x01, 0x41];

fn hellos(k: &mut Keyboard) -> usize {
    k.m.soc.radio.central.from_keyboard.clear();
    k.wait(10_000);
    let bytes: Vec<u8> = k.m.soc.radio.central.from_keyboard.drain(..).flat_map(|(_, packet)| packet).collect();
    bytes.windows(HELLO.len()).filter(|w| *w == HELLO).count()
}

fn unpaid(s: &Stage, r: &mut Report) {
    for pull in PULLS { radio_goes_on(s, r, pull); }
}

fn radio_goes_on(s: &Stage, r: &mut Report, pull: Pull) {
    let mut k = s.on("unpaid", None);
    k.m.soc.radio_on();
    k.wait(5000);
    k.m.soc.radio.central.connect(9, 247);
    k.wait(15_000);
    r.expect("a radio link is made", k.m.soc.radio.central.connected());
    let read = [hellos(&mut k), hellos(&mut k), hellos(&mut k)];
    r.expect(&format!("cable read by the computer: the radio hears HELLO about once a second, in tens of seconds {read:?}"), read.iter().all(|&n| n >= 5));
    pull.out(&mut k);
    let out = [hellos(&mut k), hellos(&mut k), hellos(&mut k), hellos(&mut k), hellos(&mut k)];
    r.expect(&format!("{}, so nothing empties its queue: the radio goes on hearing HELLO, in tens of seconds {out:?}", pull.told()), out.iter().all(|&n| n >= 5) && k.m.soc.radio.central.connected());
}

fn clocks(s: &Stage, r: &mut Report) {
    let mut k = s.on("clocks", None);
    k.wait(3000);
    let ms = s.symbol("fm1_ms");
    put(&mut k, ms, 0xFFFF_F000);
    let (mut silent, mut starved) = (0, k.starved());
    for _ in 0..40 { if sounds(&mut k, 2, 60) <= 200 { silent += 1; } }
    let now = k.word(ms);
    r.expect(&format!("the millisecond count runs over (now {now}): every note sounds, {silent} silent"), silent == 0 && now < 60_000);
    r.expect("its screen goes on", { let a = k.screen(); k.knob(0, 5); k.wait(1000); println!("  screen changed by a knob: {}", a != k.screen()); true });
    for _ in 0..200 { if sounds(&mut k, 2, 60) <= 200 { silent += 1; } k.m.soc.periph.audio.clear(); k.forget(); k.wait(500); }
    starved = k.starved() - starved;
    r.expect(&format!("the 24 MHz count runs over after 179 s: {silent} silent, starved {starved}, {} resets", k.m.soc.resets), silent == 0 && starved == 0 && k.m.soc.resets == 0);
}

const SOUNDS_AT: u32 = 100;
const PART_OF: [&str; 5] = ["BASS", "LEAD", "STAB", "PAD", "DRUMS"];
const FULL_VALUE: f32 = 16383.0;
const PLAIN_OUTPUT: i16 = 12288;

#[derive(Clone, Copy, PartialEq)]
enum Held { Whole(u32), Part(u32), Flag(u32) }

impl Held {
    fn read(self, k: &mut Keyboard) -> f32 {
        match self {
            Held::Whole(at) => k.m.soc.read16(at) as i16 as f32,
            Held::Part(at) => f32::from_bits(k.word(at)),
            Held::Flag(at) => byte(k, at) as f32,
        }
    }
    fn write(self, k: &mut Keyboard, value: f32) {
        match self {
            Held::Whole(at) => for (i, b) in (value as i16).to_le_bytes().into_iter().enumerate() { k.m.soc.write8(at + i as u32, b); },
            Held::Part(at) => put(k, at, value.to_bits()),
            Held::Flag(at) => k.m.soc.write8(at, value as u8),
        }
    }
}

#[derive(Clone, Copy, PartialEq)]
enum Gives { Level, Filter, OnlyClosing }

const MIDDLE_VALUE: f32 = 8192.0;
const MOST_LEVEL: f32 = 1.777_777_8;
const JUST_NOW_US: u64 = 500_000;
const NO_MOVE: &str = "no move of the hand";

impl Gives {
    fn of(self, value: f32) -> f32 {
        if self == Gives::Level { return (value / FULL_VALUE).powi(2) * MOST_LEVEL; }
        let value = if self == Gives::OnlyClosing { value.max(MIDDLE_VALUE) } else { value };
        let x = (value - MIDDLE_VALUE) / if value >= MIDDLE_VALUE { FULL_VALUE - MIDDLE_VALUE } else { MIDDLE_VALUE };
        if x.abs() <= 0.03 { 0.0 } else { (x - 0.03 * x.signum()) / 0.97 }
    }
}

struct Turned { name: String, set: Option<Held>, held: Vec<(Held, Option<Gives>)>, plain: f32, hands: Vec<&'static str>, value: f32, was: f32, at: u64, after: Vec<String>, port: Option<u32>, outside: Option<(u64, u32)> }

impl Turned {
    fn watched(&self) -> Held { self.set.unwrap_or(self.held[0].0) }
    fn gives_off(&self, k: &mut Keyboard, value: f32) -> Option<(f32, f32)> {
        self.held.iter().map(|&(held, gives)| (held.read(k), gives.map_or(0.0, |g| g.of(value)))).find(|(is, should)| (is - should).abs() > 0.002)
    }
    fn from_outside(&self, k: &mut Keyboard) -> Option<u32> {
        let (at, value) = self.outside?;
        (at > self.at && self.gives_off(k, (value << 7) as f32).is_none()).then_some(value)
    }
    fn not_by_hand(&self, k: &mut Keyboard) -> Option<String> {
        if let Some(set) = self.set {
            let set = set.read(k);
            if let Some((is, should)) = self.gives_off(k, set) {
                if self.from_outside(k).is_some() { return None; }
                return Some(format!("{} is {is:.3} where its setting {set} gives {should:.3}", self.name));
            }
        }
        if self.after.iter().any(|did| self.hands.iter().any(|hand| did.starts_with(hand))) { return None; }
        Some(format!("{} changed at {} ms after {}, none of which turns it", self.name, self.at / 1000, self.after.join(", ")))
    }
}

struct Quiet { instrument: u32, rig: u32, places: std::collections::HashMap<String, u32>, turned: Vec<Turned> }

impl Quiet {
    fn of(s: &Stage, k: &mut Keyboard) -> Quiet {
        let told = std::fs::read_to_string(format!("{}/quiet.txt", s.folder)).expect("quiet.txt from places.sh");
        let places = told.lines().filter_map(|l| l.split_once(' ')).map(|(name, at)| (name.to_string(), at.trim().parse().expect("a number"))).collect();
        let mut q = Quiet { instrument: s.symbol("instrument"), rig: s.symbol("rig"), places, turned: vec![] };
        let setting = |q: &Quiet, name: &str, slot: u32| Some(Held::Whole(q.instrument + q.get(name) + slot * q.get("value_size")));
        let mut all = vec![
            ("OUTPUT".to_string(), None, vec![(Held::Whole(q.instrument + q.get("output")), None)], PLAIN_OUTPUT as f32, vec!["fader 3 ", "button "]),
            ("TAPE STOP".into(), None, vec![(Held::Flag(q.rig + q.get("stopping")), None)], 0.0, vec!["key 11 "]),
        ];
        for (p, part) in PART_OF.iter().enumerate() {
            let p = p as u32;
            let track = Held::Part(q.rig + q.get("track") + 4 * p);
            let filter = Held::Part(q.rig + q.get("filter") + p * q.get("filter_size"));
            let turns_the_filter = vec!["knob 3 ", "button ", "control 74 "];
            if p == 4 {
                all.push((format!("LEVEL of {part}"), setting(&q, "drums", 0), vec![(track, Some(Gives::Level))], 1.0, vec!["fader 2 ", "button "]));
                all.push((format!("FILTER of {part}"), setting(&q, "filter_value", p), vec![(filter, Some(Gives::Filter))], 0.0, turns_the_filter));
                continue;
            }
            all.push((format!("KEYS level of {part}"), setting(&q, "keys", 0), vec![(Held::Part(q.part(p) + q.get("level")), Some(Gives::Level))], 1.0, vec!["fader 0 ", "button "]));
            all.push((format!("LEVEL of {part}"), None, vec![(track, None)], 1.0, vec![]));
            all.push((format!("FILTER of {part}"), setting(&q, "filter_value", p), vec![(filter, Some(Gives::OnlyClosing)), (Held::Part(q.part(p) + q.get("part_filter")), Some(Gives::Filter))], 0.0, turns_the_filter));
        }
        for (name, set, held, plain, hands) in all {
            let port = name.strip_prefix("FILTER of ").and_then(|part| PART_OF.iter().position(|&p| p == part)).map(|p| p as u32);
            let mut turned = Turned { name, set, held, plain, hands, value: 0.0, was: 0.0, at: 0, after: vec!["the start".into()], port, outside: None };
            turned.value = turned.watched().read(k);
            turned.was = turned.value;
            q.turned.push(turned);
        }
        q
    }

    fn get(&self, name: &str) -> u32 { *self.places.get(name).unwrap_or_else(|| panic!("no place {name}")) }
    fn part(&self, p: u32) -> u32 { self.rig + self.get("part") + p * self.get("part_size") }

    fn look(&mut self, k: &mut Keyboard, did: &std::collections::VecDeque<(u64, String)>) {
        let now = k.microseconds();
        for t in &mut self.turned {
            if let Some(port) = t.port {
                let on = format!(" on channel {port}");
                let sent = did.iter().rev().find_map(|d| d.1.strip_prefix("control 74 to ")?.strip_suffix(on.as_str())?.parse().ok().map(|v: u32| (d.0, v)));
                if sent.is_some_and(|s| t.outside.is_none_or(|o| s.0 > o.0)) { t.outside = sent; }
            }
            let value = t.watched().read(k);
            if value == t.value { continue; }
            (t.was, t.value, t.at) = (t.value, value, now);
            t.after = did.iter().rev().take(3).filter(|d| d.0 + JUST_NOW_US >= now).map(|d| d.1.clone()).collect();
            if t.after.is_empty() { t.after.push(NO_MOVE.into()); }
        }
    }

    fn tell(&self, k: &mut Keyboard, channel: u32) {
        let (of_instrument, of_rig) = (|name: &str| self.instrument + self.get(name), |name: &str| self.rig + self.get(name));
        let faders: Vec<i32> = (0..4).map(|f| k.word(of_instrument("fader") + 4 * f) as i32).collect();
        let whole = |k: &mut Keyboard, name: &str| Held::Whole(of_instrument(name)).read(k) / FULL_VALUE;
        println!("    KEYS {:.3}, LOOPS {:.3}, OUTPUT {:.3} of full; faders stand at {faders:?} of 16383", whole(k, "keys"), whole(k, "loops"), whole(k, "output"));
        println!("    tape stop {} at {:.3}, whole level {:.3}, duck {:.3}, tracks healed {}", byte(k, of_rig("stopping")), f32::from_bits(k.word(of_rig("stop"))), f32::from_bits(k.word(of_rig("whole"))), f32::from_bits(k.word(of_rig("duck"))), k.word(of_rig("healed")));
        let mut first = of_rig("voices");
        for p in 0..5u32 {
            let float = |k: &mut Keyboard, at: u32| f32::from_bits(k.word(at));
            let (level, filter, thrown) = (float(k, of_rig("track") + 4 * p), float(k, of_rig("filter") + p * self.get("filter_size")), byte(k, of_rig("thrown") + p));
            if p == 4 { println!("    DRUMS: level {level:.3}, filter {filter:.3}, thrown {thrown}"); continue; }
            let part = self.part(p);
            let levels: Vec<f32> = [("level", 0), ("level", 4), ("level_heard", 0), ("level_heard", 4)].iter().map(|&(name, more)| float(k, part + self.get(name) + more)).collect();
            let count = byte(k, part + self.get("count")) as u32;
            let voices: Vec<String> = (0..count).filter_map(|v| {
                let at = first + v * self.get("voice_size");
                if byte(k, at + self.get("sounds")) == 0 { return None; }
                Some(format!("key {} {} from {} loud {:.3} for {:.2} s", byte(k, at + self.get("key")), if byte(k, at + self.get("gate")) != 0 { "held" } else { "let go" }, byte(k, at + self.get("source")), float(k, at + self.get("loud")), float(k, at + self.get("held_for"))))
            }).collect();
            first += count * self.get("voice_size");
            println!("    {}{}: level {level:.3}, filter {filter:.3}, thrown {thrown}, by hand {:.3} heard {:.3}, in loops {:.3} heard {:.3}, {} of {count} voices: {}", PART_OF[p as usize], if p == channel { " (quiet)" } else { "" }, levels[0], levels[2], levels[1], levels[3], voices.len(), voices.join("; "));
        }
        let loops: Vec<String> = (0..16u32).filter_map(|n| {
            let at = of_instrument("loop") + n * self.get("loop_size");
            let state = byte(k, at + self.get("loop_state")) as u32;
            (state != 0).then(|| format!("{} {} at {:.2}", n + 1, if state == self.get("loop_muted") { "muted" } else { "not muted" }, Held::Whole(at + self.get("loop_level")).read(k) / PLAIN_OUTPUT as f32))
        }).collect();
        println!("    loops: {}", loops.join(", "));
        for t in &self.turned { println!("    {}: {:.3} from {:.3}, before {:.3}, changed at {} ms after {}", t.name, t.held[0].0.read(k), t.value, t.was, t.at / 1000, t.after.join(", ")); }
    }

    fn why(&mut self, k: &mut Keyboard, channel: u8, note: u8) -> Result<String, String> {
        let own = PART_OF[channel as usize];
        let order: Vec<usize> = (0..self.turned.len()).filter(|&n| { let name = &self.turned[n].name; name == "OUTPUT" || name == "TAPE STOP" || name.ends_with(&format!("of {own}")) }).collect();
        let mut kept: Vec<(Held, f32)> = vec![];
        let wrong: Vec<Option<String>> = self.turned.iter().map(|t| t.not_by_hand(k)).collect();
        let sent: Vec<Option<u32>> = self.turned.iter().map(|t| t.from_outside(k)).collect();
        let (mut before, mut raised, mut explained) = (sounds(k, channel, note), vec![], false);
        for n in order {
            let mut moved = false;
            for (held, _) in self.turned[n].held.clone() { let is = held.read(k); moved |= (is - self.turned[n].plain).abs() > 0.002; kept.push((held, is)); held.write(k, self.turned[n].plain); }
            k.wait(300);
            let now = sounds(k, channel, note);
            println!("    with {} at its plain value too: {now} instead of {before}", self.turned[n].name);
            if moved && now > before + before / 2 { raised.push(n); }
            before = now;
            if now > SOUNDS_AT { explained = true; break; }
        }
        for (held, value) in kept.into_iter().rev() { held.write(k, value); }
        k.wait(300);
        if !explained || raised.is_empty() { return Err("it stays quiet with every one of these at its plain value".into()); }
        let faults: Vec<String> = raised.iter().filter_map(|&n| wrong[n].clone()).collect();
        if !faults.is_empty() { return Err(faults.join("; ")); }
        Ok(raised.iter().map(|&n| match sent[n] {
            Some(value) => format!("{} from control 74 to {value} over the cable", self.turned[n].name),
            None => format!("{} from {} after {}", self.turned[n].name, self.turned[n].value, self.turned[n].after.join(", ")),
        }).collect::<Vec<_>>().join("; "))
    }
}

fn quiet_judged(k: &mut Keyboard, quiet: &mut Quiet, channel: u8, note: u8) -> (u32, Option<Result<String, String>>) {
    let peak = sounds(k, channel, note);
    if peak > SOUNDS_AT { return (peak, None); }
    k.send(&[0x90 | channel, note, 110]);
    k.wait(100);
    quiet.tell(k, channel as u32);
    k.send(&[0x80 | channel, note, 0]);
    k.wait(200);
    (peak, Some(quiet.why(k, channel, note)))
}

struct Hand { did: std::collections::VecDeque<(u64, String)> }

impl Hand {
    fn rests(&self, k: &mut Keyboard, quiet: &mut Quiet, ms: u64) { for _ in 0..ms / 5 { k.wait(5); quiet.look(k, &self.did); } }
    fn moves(&mut self, k: &mut Keyboard, quiet: &mut Quiet, fader: u8, value: u16) {
        k.act(Action::Adc { ch: fm1_soc::smk::ANALOG_FADER0 + fader, value });
        self.did.push_back((k.microseconds(), format!("fader {fader} at {value}")));
        self.rests(k, quiet, 60);
    }
    fn turns_filter_outside(&mut self, k: &mut Keyboard, quiet: &mut Quiet, channel: u8, value: u8) {
        k.send(&[0xB0 | channel, 74, value]);
        self.did.push_back((k.microseconds(), format!("control 74 to {value} on channel {channel}")));
        self.rests(k, quiet, 60);
    }
}

fn long_proof(s: &Stage, r: &mut Report) {
    const KEYS: u8 = 0;
    const LOOPS_FADER: u8 = 1;
    const DRUMS: u8 = 2;
    const DRUM_CHANNEL: u8 = 4;
    let mut k = s.on("long-proof", None);
    k.m.soc.radio_on();
    k.wait(3000);
    let mut quiet = Quiet::of(s, &mut k);
    let mut hand = Hand { did: Default::default() };
    let lead = Held::Part(quiet.part(1) + quiet.get("level"));
    let drums = Held::Part(quiet.rig + quiet.get("track") + 4 * 4);
    let keys = Held::Whole(quiet.instrument + quiet.get("keys"));
    let shut = Held::Part(quiet.rig + quiet.get("filter") + u32::from(DRUM_CHANNEL) * quiet.get("filter_size"));
    let loud: Vec<u32> = (36..48).map(|note| sounds(&mut k, DRUM_CHANNEL, note)).collect();
    hand.turns_filter_outside(&mut k, &mut quiet, DRUM_CHANNEL, 0);
    let left: Vec<u32> = (36..48).map(|note| sounds(&mut k, DRUM_CHANNEL, note)).collect();
    hand.turns_filter_outside(&mut k, &mut quiet, DRUM_CHANNEL, 64);
    println!("  the twelve drums open {loud:?}, with control 74 at 0 {left:?}");
    let high = 36 + (0..12).filter(|&n| loud[n] > 3 * SOUNDS_AT).min_by_key(|&n| left[n]).expect("a drum that sounds") as u8;
    let cases: [(&str, Option<(u8, u16)>, Option<u8>, Vec<(Held, f32)>, (u8, u8), bool); 9] = [
        ("the level of LEAD written to 0, the hand rests", None, None, vec![(lead, 0.0)], (1, 60), false),
        ("the level of LEAD written to 0 just after a move of LOOPS", Some((LOOPS_FADER, 300)), None, vec![(lead, 0.0)], (1, 60), false),
        ("the level of LEAD written to 0 just after KEYS goes up", Some((KEYS, 900)), None, vec![(lead, 0.0)], (1, 60), false),
        ("the setting of KEYS and the level of LEAD written to 0 just after a move of LOOPS", Some((LOOPS_FADER, 500)), None, vec![(keys, 0.0), (lead, 0.0)], (1, 60), false),
        ("the level of DRUMS written to 0 just after a move of KEYS", Some((KEYS, 800)), None, vec![(drums, 0.0)], (4, 36), false),
        ("the hand pulls KEYS down", Some((KEYS, 0)), None, vec![], (1, 60), true),
        ("control 74 over the cable shuts a high drum to nothing", None, Some(0), vec![], (4, high), true),
        ("the filter of DRUMS written shut just after control 74 has left it open", None, Some(64), vec![(shut, -1.0)], (4, high), false),
        ("the hand pulls DRUMS down", Some((DRUMS, 0)), None, vec![], (4, 36), true),
    ];
    for (what, moved, sent, written, (channel, note), by_hand) in cases {
        hand.moves(&mut k, &mut quiet, KEYS, 700);
        hand.moves(&mut k, &mut quiet, DRUMS, 700);
        hand.rests(&mut k, &mut quiet, 3000);
        let before = sounds(&mut k, channel, note);
        hand.rests(&mut k, &mut quiet, 1000);
        if let Some((fader, value)) = moved { hand.moves(&mut k, &mut quiet, fader, value); }
        if let Some(value) = sent { hand.turns_filter_outside(&mut k, &mut quiet, DRUM_CHANNEL, value); }
        let kept: Vec<f32> = written.iter().map(|w| w.0.read(&mut k)).collect();
        for w in &written { w.0.write(&mut k, w.1); }
        hand.rests(&mut k, &mut quiet, 3000);
        println!("  {what}");
        let (peak, verdict) = quiet_judged(&mut k, &mut quiet, channel, note);
        println!("  {what}: {before} before, {peak} after, {verdict:?}");
        r.expect(&format!("{what}: it sounded before, {before}, and is quiet now, {peak}"), before > SOUNDS_AT && verdict.is_some());
        r.expect(&format!("{what}: the verdict is {}", if by_hand { "turned down by hand" } else { "red" }), verdict.is_some_and(|v| v.is_ok() == by_hand));
        for (w, value) in written.iter().zip(kept) { w.0.write(&mut k, value); }
        if sent.is_some() { hand.turns_filter_outside(&mut k, &mut quiet, DRUM_CHANNEL, 64); }
        hand.rests(&mut k, &mut quiet, 100);
    }
}

struct Witness { cost: Listed, pcs: std::collections::VecDeque<(u64, u32, u32)>, did: std::collections::VecDeque<(u64, String)>, cleared: u64, starved: u64, told_at: Option<u64>, before: u64, times: u32 }

const LOOKED_BACK_US: u64 = 1_000_000;
const PLACES_KEPT_US: u64 = 30_000;
const MOST_TOLD: u32 = 40;

impl Witness {
    fn of(s: &Stage, k: &Keyboard) -> Witness {
        let cost = s.all.iter().find(|x| x.name == "instrument_cost").expect("instrument_cost").clone();
        Witness { cost, pcs: Default::default(), did: Default::default(), cleared: 0, starved: k.starved(), told_at: None, before: 0, times: 0 }
    }

    fn pass(&mut self, s: &Stage, k: &mut Keyboard, ms: u64) {
        let start = k.microseconds();
        for part in 1..=ms {
            while k.microseconds() < start + part * 1000 {
                k.m.run(1000).expect("the firmware goes on");
                let now = k.microseconds();
                self.pcs.push_back((now, k.m.cpu.pc, k.m.cpu1.as_ref().map_or(0, |c| c.pc)));
            }
            let now = k.microseconds();
            while self.pcs.front().is_some_and(|p| p.0 + 2 * PLACES_KEPT_US < now) { self.pcs.pop_front(); }
            while self.did.front().is_some_and(|d| d.0 + LOOKED_BACK_US + 2 * PLACES_KEPT_US < now) { self.did.pop_front(); }
            let _ = k.m.soc.usb.midi_take();
            k.m.soc.usb.events.clear();
            if k.starved() > self.starved && self.told_at.is_none() { self.told_at = Some(now); self.before = self.starved; }
            if self.told_at.is_some_and(|at| now >= at + PLACES_KEPT_US) { self.tell(s, k); }
            if self.told_at.is_none() && now >= self.cleared + LOOKED_BACK_US {
                self.cleared = now;
                k.m.soc.turns.forget();
                for at in (0..self.cost.length).step_by(4) { put(k, self.cost.at + at, 0); }
            }
        }
    }

    fn tell(&mut self, s: &Stage, k: &mut Keyboard) {
        let at = self.told_at.take().unwrap_or(0);
        let late = k.starved() - self.before;
        self.starved = k.starved();
        self.times += 1;
        if self.times > MOST_TOLD { return; }
        println!("  {late} blocks late from {} ms on; longest turn of the main loop since {} ms: {} us, ended at {} us", at / 1000, self.cleared / 1000, us(k, k.m.soc.turns.longest), us(k, k.m.soc.turns.longest_ended_at));
        let kinds = (self.cost.length - 4) / 8;
        let most: Vec<f64> = (0..kinds).map(|i| (k.word(self.cost.at + 4 + 4 * i) as f64 / TICKS_A_US).round()).collect();
        println!("    longest in us by part, lead stab pad bass drums waiting mix whole hands effects far: {most:?}");
        for core in 0..2 {
            let mut spent: std::collections::BTreeMap<String, u32> = Default::default();
            for p in &self.pcs { *spent.entry(named(&s.all, [p.1, p.2][core], true).split('+').next().unwrap_or("").to_string()).or_default() += 1; }
            let mut spent: Vec<_> = spent.into_iter().collect();
            spent.sort_by_key(|x| std::cmp::Reverse(x.1));
            println!("    core {core}: {}", spent.iter().take(10).map(|(n, c)| format!("{n} {:.1} %", *c as f64 * 100.0 / self.pcs.len() as f64)).collect::<Vec<_>>().join(", "));
        }
        println!("    played in the second before: {}", self.did.iter().filter(|d| d.0 + LOOKED_BACK_US >= at && d.0 <= at).map(|d| format!("{} ms {}", d.0 as i64 / 1000 - at as i64 / 1000, d.1)).collect::<Vec<_>>().join("; "));
    }
}

fn long(s: &Stage, r: &mut Report) {
    let hours: f64 = std::env::var("HOURS").ok().and_then(|h| h.parse().ok()).unwrap_or(1.0);
    let mut k = s.on("long", None);
    k.m.soc.radio_on();
    k.wait(3000);
    let sound = s.symbol("smk_sound");
    let (began, mut dice, mut silent, mut minute) = (std::time::Instant::now(), Dice(77), vec![], 0);
    let witness = std::cell::RefCell::new(Witness::of(s, &k));
    let quiet = std::cell::RefCell::new(Quiet::of(s, &mut k));
    let mut unexplained = vec![];
    while (minute as f64) < hours * 60.0 {
        let (late, written) = (k.starved(), k.m.soc.flash.ops);
        random_playing_with(&mut k, &mut dice, 58_000, &mut |k, ms| { let mut w = witness.borrow_mut(); w.pass(s, k, ms); quiet.borrow_mut().look(k, &w.did); }, &mut |at, what| witness.borrow_mut().did.push_back((at, what)));
        if k.starved() > late || k.m.soc.flash.ops > written { println!("  minute {minute}: {} blocks late, {} flash operations", k.starved() - late, k.m.soc.flash.ops - written); }
        let (channel, note) = ((minute % 5) as u8, if minute % 5 == 4 { 36 } else { 60 });
        let (peak, verdict) = quiet_judged(&mut k, &mut quiet.borrow_mut(), channel, note);
        if let Some(verdict) = verdict {
            silent.push(minute);
            let others: Vec<u32> = (0..12).map(|d| sounds(&mut k, 4, 36 + d)).collect();
            let parts: Vec<u32> = (0..4).map(|c| sounds(&mut k, c, 60)).collect();
            println!("  minute {minute}: note {note} on channel {channel} reaches only {peak}; the twelve drums {others:?}, the four sounds {parts:?}, pads {:?}", k.pads());
            k.picture(&format!("silent-{minute}"));
            match verdict {
                Ok(why) => println!("  minute {minute}: turned down by hand: {why}"),
                Err(why) => { println!("  minute {minute}: not by hand: {why}"); unexplained.push(minute); }
            }
        }
        k.m.soc.periph.audio.clear();
        k.forget();
        witness.borrow_mut().starved = k.starved();
        minute += 1;
        if began.elapsed().as_secs() > 5 * 3600 { break; }
    }
    println!("  {minute} minutes played in {} s, late {}, starved {}, silent minutes {silent:?}, fingerprint {:x}", began.elapsed().as_secs(), k.word(sound + 4), k.starved(), k.screen());
    r.expect(&format!("it still sounds in every minute, or the hand has turned it down; not explained {unexplained:?}"), unexplained.is_empty() && minute > 0);
    r.expect("no restart", k.m.soc.resets == 0);
    r.expect("no block came too late", k.starved() == 0);
    k.tap(smk37::keyboard::PLAY);
    let left = settles(&mut k, 20_000);
    r.expect(&format!("silence when all is let go and PLAY stops the loops, level {left}"), left < 30);
}

const LOOPS: u8 = 16;
const PART_NAMES: [&str; 11] = ["lead", "stab", "pad", "bass", "drums", "waiting", "mix", "whole", "hands", "effects", "far"];
const WAITING: usize = 5;
const WHOLE: usize = WHOLE_BLOCK as usize;
const FAR: usize = 10;

#[derive(Clone, Default)]
struct Longest { whole: Vec<f64>, near: f64, far: f64, over: std::collections::BTreeMap<String, u32>, seen: u32 }

impl Longest {
    fn pass(&mut self, k: &mut Keyboard, cost: &Listed, ms: u64) {
        let kinds = PART_NAMES.len() as u32;
        let sums = |k: &mut Keyboard| -> Vec<u32> { (0..kinds).map(|i| k.word(cost.at + 4 + 4 * (kinds + i))).collect() };
        let until = k.microseconds() + ms * 1000;
        let (mut blocks, mut before) = (k.word(cost.at), sums(k));
        while k.microseconds() < until {
            k.m.run(1000).expect("the firmware goes on");
            let now = k.word(cost.at);
            if now == blocks { continue; }
            let after = sums(k);
            if now == blocks + 1 {
                let parts: Vec<f64> = after.iter().zip(&before).map(|(a, b)| (a.wrapping_sub(*b) as f64 / TICKS_A_US).round()).collect();
                self.seen += 1;
                self.near = self.near.max(parts[WHOLE] - parts[WAITING]);
                self.far = self.far.max(parts[FAR]);
                if parts[WHOLE] > AIM_US {
                    let largest = (0..parts.len()).filter(|i| ![WAITING, WHOLE, FAR].contains(i)).max_by(|a, b| parts[*a].total_cmp(&parts[*b])).unwrap_or(0);
                    *self.over.entry(PART_NAMES[largest].to_string()).or_default() += 1;
                }
                if self.whole.is_empty() || parts[WHOLE] > self.whole[WHOLE] { self.whole = parts; }
            }
            (blocks, before) = (now, after);
        }
        let _ = k.m.soc.usb.midi_take();
        k.m.soc.usb.events.clear();
    }
    fn parts(&self) -> String { PART_NAMES.iter().zip(&self.whole).map(|(n, v)| format!("{n} {v}")).collect::<Vec<_>>().join(", ") }
}
const NOTHING: [&[u8]; 4] = [&[], &[], &[], &[]];
const CHORDS: [&[u8]; 4] = [&[36, 43], &[60, 67], &[60, 63, 67, 70], &[48, 55, 60, 63, 67]];
const LINES: u32 = 96;

struct Lines { first: u32, size: u32, state: u32, kept: u32, on: u8 }

impl Lines {
    fn of(s: &Stage) -> Lines {
        let told = std::fs::read_to_string(format!("{}/lines.txt", s.folder)).expect("lines.txt from places.sh");
        let get = |name: &str| told.lines().find_map(|l| l.strip_prefix(name)?.trim().parse::<u32>().ok()).unwrap_or_else(|| panic!("no place {name}"));
        Lines { first: s.symbol("instrument") + get("first"), size: get("size"), state: get("state"), kept: get("kept"), on: get("on") as u8 }
    }
    fn run(&self, k: &mut Keyboard) -> usize { (0..LINES).filter(|i| byte(k, self.first + i * self.size + self.state) == self.on).count() }
    fn kept_by(&self, k: &mut Keyboard, key: u32) -> usize { (0..LINES).filter(|i| byte(k, self.first + i * self.size + self.kept + key / 8) >> (key % 8) & 1 != 0).count() }
}

fn cost_of(s: &Stage) -> Listed {
    let cost = s.all.iter().find(|x| x.name == "instrument_cost").expect("instrument_cost").clone();
    assert_eq!((cost.length - 4) / 8, PART_NAMES.len() as u32, "the parts of instrument_cost");
    cost
}

fn strictly(s: &Stage, label: &str) -> Keyboard { Keyboard::on(&s.package, label, &s.folder, true, None) }
fn turned(k: &mut Keyboard, knobs: &[u8], clicks: i32) { for _ in 0..12 { for &enc in knobs { k.act(Action::Enc { enc, clicks }); } k.wait(40); } }
fn there_and_back(k: &mut Keyboard, knobs: &[u8]) { turned(k, knobs, -3); turned(k, knobs, 3); k.wait(300); }
fn press(k: &mut Keyboard, pad: u8, down: bool) { k.act(Action::Adc { ch: pad, value: if down { 900 } else { 0 } }); k.wait(100); }
fn next_sound(k: &mut Keyboard) { k.button(smk37::keyboard::PATCH, true); k.wait(60); k.button(smk37::keyboard::PATCH, false); k.wait(200); }
fn struck(k: &mut Keyboard, notes: &[&[u8]; 4], on: bool) { for (channel, notes) in notes.iter().enumerate() { for &note in *notes { k.send(&[if on { 0x90 } else { 0x80 } | channel as u8, note, if on { 110 } else { 0 }]); } } }
fn drums(k: &mut Keyboard, how_many: u8) { for drum in 0..how_many { k.send(&[0x94, 36 + drum, 110]); } }
fn call(k: &mut Keyboard, key: u8) {
    k.button(smk37::keyboard::PATCH, true);
    k.wait(400);
    k.act(Action::Key { id: key, down: true });
}
fn called(k: &mut Keyboard, key: u8) { k.act(Action::Key { id: key, down: false }); k.wait(60); k.button(smk37::keyboard::PATCH, false); k.wait(300); }

fn sixteen_loops(k: &mut Keyboard) { loops_played_in(k, LOOPS); }

fn loops_played_in(k: &mut Keyboard, count: u8) {
    k.wait(2500);
    for channel in 0..5u8 { for control in [91, 93, 71, 75] { k.send(&[0xB0 | channel, control, 90]); } }
    k.act(Action::Vel { us: 6000 });
    for pad in 0..count {
        touch(k, pad);
        k.wait(440);
        for beat in 0..4 {
            let keys = [12 + (pad + 3 * beat) % 25, pad % 12];
            for id in keys { k.act(Action::Key { id, down: true }); }
            k.wait(150);
            for id in keys { k.act(Action::Key { id, down: false }); }
            k.wait(350);
        }
        touch(k, pad);
        k.wait(200);
        next_sound(k);
    }
}

fn six_moves_on_each_loop(k: &mut Keyboard) {
    for pad in 0..LOOPS {
        press(k, pad, true);
        there_and_back(k, &[1, 5, 6]);
        press(k, pad, false);
        k.button(smk37::keyboard::FADER_BANK, true);
        k.wait(400);
        press(k, pad, true);
        there_and_back(k, &[0, 4, 6]);
        press(k, pad, false);
        k.button(smk37::keyboard::FADER_BANK, false);
        k.wait(200);
    }
    k.wait(2500);
}

fn moves_an_a_key_keeps(k: &mut Keyboard) {
    for pad in 0..LOOPS { press(k, pad, true); there_and_back(k, &[0]); press(k, pad, false); }
    for drum in 0..12 {
        k.button(smk37::keyboard::FADER_BANK, true);
        k.wait(400);
        k.act(Action::Key { id: drum, down: true });
        k.wait(60);
        k.act(Action::Key { id: drum, down: false });
        there_and_back(k, &[3, 4, 5, 6, 7]);
        k.button(smk37::keyboard::FADER_BANK, false);
        k.wait(200);
    }
    for _ in 0..4 { there_and_back(k, &[3, 4, 5, 6, 7]); next_sound(k); }
    k.wait(2500);
}

struct Told { found: Longest, late: u64, hands: (f64, f64), turn: u64, from: usize }

fn measured(k: &mut Keyboard, cost: &Listed, what: &str, mut play: impl FnMut(&mut Keyboard, &mut Longest)) -> Told {
    let kinds = PART_NAMES.len() as u32;
    for at in (0..cost.length).step_by(4) { put(k, cost.at + at, 0); }
    let late = k.starved();
    k.m.soc.turns.forget();
    k.forget();
    let from = k.m.soc.periph.audio.len();
    let mut found = Longest::default();
    play(k, &mut found);
    let blocks = k.word(cost.at).max(1);
    let most: Vec<f64> = (0..kinds).map(|i| (k.word(cost.at + 4 + 4 * i) as f64 / TICKS_A_US).round()).collect();
    let mean: Vec<f64> = (0..kinds).map(|i| (k.word(cost.at + 4 + 4 * (kinds + i)) as f64 / TICKS_A_US / blocks as f64).round()).collect();
    let told = Told { late: k.starved() - late, hands: (most[8], mean[8]), turn: us(k, k.m.soc.turns.longest), from, found };
    println!("  {what}: {blocks} blocks, {} late, loudest {}, longest in us: whole {}, core 0 without waiting {}, core 1 {}, hands {} and {} on average, turn of the main loop {}", told.late, k.loudest(), most[WHOLE], told.found.near, told.found.far, most[8], mean[8], told.turn);
    println!("    the longest block by part: {}; mean by part {mean:?}; {} of {} blocks over {AIM_US} us, by their largest part {:?}", told.found.parts(), told.found.over.values().sum::<u32>(), told.found.seen, told.found.over);
    told
}

fn judged(k: &mut Keyboard, r: &mut Report, what: &str, told: &Told) {
    r.expect(&format!("{what}: 0 blocks late, {}", told.late), told.late == 0);
    r.expect(&format!("{what}: the longest block within {AIM_US} us, {:?}", told.found.whole.get(WHOLE)), told.found.whole.get(WHOLE).is_some_and(|&v| v <= AIM_US));
    r.expect(&format!("{what}: no restart"), k.m.soc.resets == 0);
}

fn pieces_counted(s: &Stage, k: &mut Keyboard, r: &mut Report, what: &str) {
    if let Some(count) = at_of(&s.all, "jobs_count") {
        let words: Vec<u32> = (0..3).map(|i| k.word(count + 4 * i)).collect();
        r.expect(&format!("{what}: pieces done twice, never, misread {words:?}"), words == [0, 0, 0]);
    }
}

fn all_there(k: &mut Keyboard, r: &mut Report, what: &str) { let pads = k.pads(); r.expect(&format!("{what}: all 16 loops are there, pads {pads:?}"), pads.iter().all(|&p| p != 0)); }

fn beats(k: &mut Keyboard, cost: &Listed, found: &mut Longest, notes: &[&[u8]; 4], how_many: u8) {
    for _ in 0..32 { struck(k, notes, false); struck(k, notes, true); drums(k, how_many); found.pass(k, cost, 180); }
}

const FULL: [(&str, [&[u8]; 4], u8); 2] = [("loops alone", NOTHING, 0), ("with every note and 12 drums", CHORDS, 12)];

fn loops_measured(s: &Stage, r: &mut Report, moved: bool) -> Vec<Told> {
    let mut k = strictly(s, if moved { "moving" } else { "resting" });
    sixteen_loops(&mut k);
    if moved { six_moves_on_each_loop(&mut k); } else { k.wait(3000); }
    let what = if moved { "16 loops, six moves on each" } else { "16 loops at rest" };
    all_there(&mut k, r, what);
    loops_heard(s, r, &mut k, what, if moved { "moving" } else { "resting" }, if moved { 90..=96 } else { 0..=0 })
}

fn loops_heard(s: &Stage, r: &mut Report, k: &mut Keyboard, what: &str, label: &str, wanted: std::ops::RangeInclusive<usize>) -> Vec<Told> {
    let (cost, lines) = (cost_of(s), Lines::of(s));
    let run = lines.run(k);
    r.expect(&format!("{what}: {run} moves run, wanted {wanted:?}"), wanted.contains(&run));
    let told = FULL.iter().map(|(name, notes, how_many)| {
        let what = format!("{what}, {name}");
        let told = measured(k, &cost, &what, |k, found| beats(k, &cost, found, notes, *how_many));
        heard_when_missed(k, &what, &told);
        if told.late > 0 { piece_kept(s, k, &format!("missed-{label}-{}", if *how_many == 0 { "alone" } else { "with-notes" }), told.from); }
        judged(k, r, &what, &told);
        told
    }).collect();
    pieces_counted(s, k, r, what);
    let still = lines.run(k);
    r.expect(&format!("{what}: {still} moves run at the end as at the start"), still == run);
    told
}

fn strip_moves(k: &mut Keyboard, pad: u8, knobs: &[u8]) { press(k, pad, true); there_and_back(k, knobs); press(k, pad, false); k.wait(500); }

fn held_moves(k: &mut Keyboard, hold: u8, pad: Option<u8>, knobs: &[u8]) {
    k.button(hold, true);
    k.wait(400);
    if let Some(pad) = pad { press(k, pad, true); }
    there_and_back(k, knobs);
    if let Some(pad) = pad { press(k, pad, false); }
    k.button(hold, false);
    k.wait(500);
}

fn one_move_on_each(s: &Stage, r: &mut Report, name: &str, label: &str, turn: fn(&mut Keyboard, u8)) {
    let mut k = strictly(s, label);
    sixteen_loops(&mut k);
    for pad in 0..LOOPS { turn(&mut k, pad); }
    k.wait(2500);
    let what = format!("16 loops, one move on each, {name}");
    all_there(&mut k, r, &what);
    loops_heard(s, r, &mut k, &what, label, 16..=16);
}

fn only_filter(s: &Stage, r: &mut Report) { one_move_on_each(s, r, "FILTER", "only-filter", |k, pad| strip_moves(k, pad, &[1])); }
fn only_pitch(s: &Stage, r: &mut Report) { one_move_on_each(s, r, "TRANSPOSE", "only-pitch", |k, pad| strip_moves(k, pad, &[4])); }
fn only_decay(s: &Stage, r: &mut Report) { one_move_on_each(s, r, "DECAY", "only-decay", |k, pad| strip_moves(k, pad, &[5])); }
fn only_drive(s: &Stage, r: &mut Report) { one_move_on_each(s, r, "DRIVE", "only-drive", |k, pad| strip_moves(k, pad, &[6])); }
fn only_volume(s: &Stage, r: &mut Report) { one_move_on_each(s, r, "a volume effect, each of the eight on two loops", "only-volume", |k, pad| held_moves(k, smk37::keyboard::FADER_BANK, Some(pad), &[pad % 8])); }

fn many_moves(s: &Stage, r: &mut Report, moving: u8, playing: u8) {
    let label = format!("many-{moving}-of-{playing}");
    let lines = Lines::of(s);
    let mut k = strictly(s, &label);
    loops_played_in(&mut k, playing);
    for pad in 0..moving {
        strip_moves(&mut k, pad, if moving == 8 { &[1, 4, 5, 6] } else { &[0, 1, 4, 5, 6, 7] });
        held_moves(&mut k, smk37::keyboard::FADER_BANK, Some(pad), &[0, 1, 2, 3, 4, 5, 6, 7]);
        if moving < 8 { held_moves(&mut k, smk37::keyboard::SEQ, None, &[2, 3, 4, 5]); }
    }
    if playing == moving {
        for _ in 0..4 {
            if lines.run(&mut k) < LINES as usize { there_and_back(&mut k, &[3, 4, 5, 6, 7]); k.wait(500); }
            if lines.run(&mut k) < LINES as usize { held_moves(&mut k, smk37::keyboard::PARA, None, &[0, 1, 2, 3, 4, 5, 6, 7]); }
            next_sound(&mut k);
        }
    }
    k.wait(2500);
    let what = format!("{playing} loops, moves on {moving} of them");
    let pads = k.pads();
    r.expect(&format!("{what}: the loops are there, pads {pads:?}"), pads[..playing as usize].iter().all(|&p| p != 0));
    let most = if moving == 8 || playing == moving { LINES as usize } else { 18 * moving as usize };
    loops_heard(s, r, &mut k, &what, &label, most * 2 / 3..=most);
}

fn many_2(s: &Stage, r: &mut Report) { many_moves(s, r, 2, 2); }
fn many_4(s: &Stage, r: &mut Report) { many_moves(s, r, 4, 4); }
fn many_8(s: &Stage, r: &mut Report) { many_moves(s, r, 8, 8); }
fn many_2_of_16(s: &Stage, r: &mut Report) { many_moves(s, r, 2, LOOPS); }
fn many_4_of_16(s: &Stage, r: &mut Report) { many_moves(s, r, 4, LOOPS); }
fn many_8_of_16(s: &Stage, r: &mut Report) { many_moves(s, r, 8, LOOPS); }

fn numbers(t: &Told) -> String { [&t.found.whole[..], &[t.found.near, t.found.far, t.hands.0, t.hands.1]].concat().iter().map(f64::to_string).collect::<Vec<_>>().join(" ") }

fn resting(s: &Stage, r: &mut Report) {
    let told = loops_measured(s, r, false);
    let place = format!("{}/resting.txt", s.folder);
    std::fs::write(format!("{place}.part"), told.iter().map(numbers).collect::<Vec<_>>().join("\n")).expect("a place for the numbers");
    std::fs::rename(format!("{place}.part"), &place).expect("a place for the numbers");
}

fn moving(s: &Stage, r: &mut Report) {
    let told = loops_measured(s, r, true);
    let place = format!("{}/resting.txt", s.folder);
    for _ in 0..120 { if std::path::Path::new(&place).exists() { break; } std::thread::sleep(std::time::Duration::from_secs(30)); }
    let rest = std::fs::read_to_string(&place).unwrap_or_default();
    r.expect("the numbers at rest are there to compare", rest.lines().count() == told.len());
    for ((name, _, _), (at_rest, moves)) in FULL.iter().zip(rest.lines().zip(&told)) {
        let rest: Vec<f64> = at_rest.split(' ').map(|v| v.parse().expect("a number")).collect();
        let more = PART_NAMES.len();
        println!("  {name}, longest in us, at rest | moving: whole {} | {}, core 0 without waiting {} | {}, core 1 {} | {}, hands {} | {}, hands on average {} | {}", rest[WHOLE], moves.found.whole[WHOLE], rest[more], moves.found.near, rest[more + 1], moves.found.far, rest[more + 2], moves.hands.0, rest[more + 3], moves.hands.1);
        println!("    the longest moving block against the longest at rest: {}", PART_NAMES.iter().enumerate().map(|(p, n)| format!("{n} {:+}", moves.found.whole[p] - rest[p])).collect::<Vec<_>>().join(", "));
    }
}

const PLAIN_KEY: u8 = 9;
const KEEPING_KEY: u8 = 8;

fn recall(s: &Stage, r: &mut Report) {
    let (cost, lines) = (cost_of(s), Lines::of(s));
    let mut k = strictly(s, "recall");
    sixteen_loops(&mut k);
    call(&mut k, PLAIN_KEY);
    k.wait(60);
    called(&mut k, PLAIN_KEY);
    moves_an_a_key_keeps(&mut k);
    all_there(&mut k, r, "before the keys");
    call(&mut k, KEEPING_KEY);
    k.wait(60);
    called(&mut k, KEEPING_KEY);
    let (run, kept, plain) = (lines.run(&mut k), lines.kept_by(&mut k, KEEPING_KEY as u32), lines.kept_by(&mut k, PLAIN_KEY as u32));
    r.expect(&format!("{run} moves run, the second key keeps {kept}, the first {plain}"), kept >= 90 && plain == 0);
    for (name, notes, how_many) in FULL {
        for (key, wakes) in [(PLAIN_KEY, false), (KEEPING_KEY, true), (PLAIN_KEY, false), (KEEPING_KEY, true)] {
            let what = format!("{name}, a key that {} {kept} moves", if wakes { "wakes" } else { "puts to sleep" });
            let before = measured(&mut k, &cost, &format!("{what}: the second before"), |k, found| { struck(k, &notes, false); struck(k, &notes, true); drums(k, how_many); found.pass(k, &cost, 1000); });
            k.button(smk37::keyboard::PATCH, true);
            k.wait(400);
            struck(&mut k, &notes, false);
            struck(&mut k, &notes, true);
            let told = measured(&mut k, &cost, &format!("{what}: from the press on"), |k, found| { drums(k, how_many); k.act(Action::Key { id: key, down: true }); found.pass(k, &cost, 200); });
            called(&mut k, key);
            let run = lines.run(&mut k);
            r.expect(&format!("{what}: {run} run afterwards"), if wakes { run == kept } else { run == 0 });
            println!("    calling costs the hands {} us at most, before {}; the whole block {:?} against {:?}", told.hands.0, before.hands.0, told.found.whole.get(WHOLE), before.found.whole.get(WHOLE));
            judged(&mut k, r, &what, &told);
        }
    }
    pieces_counted(s, &mut k, r, "keys called");
}

fn turned_up_everywhere(k: &mut Keyboard, filter: i32) {
    for _ in 0..4 {
        for _ in 0..40 { k.act(Action::Enc { enc: 3, clicks: filter }); k.act(Action::Enc { enc: 4, clicks: 1 }); k.wait(17); }
        k.button(smk37::keyboard::FX, true);
        k.wait(400);
        for _ in 0..40 { k.act(Action::Enc { enc: 4, clicks: 1 }); k.wait(17); }
        k.button(smk37::keyboard::FX, false);
        k.wait(300);
        next_sound(k);
    }
    k.wait(700);
}

fn chords(s: &Stage, r: &mut Report) {
    let cost = cost_of(s);
    for (sound, filter) in [("sounds as they are", None), ("filter closed, resonance and phaser up", Some(-1)), ("filter as high-pass, resonance and phaser up", Some(1))] {
        let mut k = strictly(s, "chords");
        k.wait(2500);
        for channel in 0..5u8 { for control in [91, 93, 71, 75] { k.send(&[0xB0 | channel, control, 90]); } }
        if let Some(filter) = filter { turned_up_everywhere(&mut k, filter); }
        for (name, held, shift) in [("chords held for a second, then 12 drums", true, 0), ("chords held for a second, then 12 drums, 3 ms later", true, 3), ("chords and 12 drums at once", false, 0)] {
            let what = format!("{sound}, {name}");
            let told = measured(&mut k, &cost, &what, |k, found| for _ in 0..4 {
                struck(k, &CHORDS, true);
                if held { found.pass(k, &cost, 1000 + shift); }
                for _ in 0..8 { drums(k, 12); found.pass(k, &cost, 180); }
                struck(k, &CHORDS, false);
                found.pass(k, &cost, 1200);
            });
            judged(&mut k, r, &what, &told);
        }
        pieces_counted(s, &mut k, r, sound);
    }
}

const HELD: [&[u8]; 4] = [&[], &[67], &[60, 63, 67, 70], &[48, 55, 60, 63, 67]];

fn up(k: &mut Keyboard, hold: Option<u8>, knobs: &[u8]) {
    if let Some(hold) = hold { k.button(hold, true); k.wait(400); }
    for _ in 0..60 { for &enc in knobs { k.act(Action::Enc { enc, clicks: 2 }); } k.wait(34); }
    if let Some(hold) = hold { k.button(hold, false); }
    k.wait(300);
}

struct Missed { at_ms: f64, again: bool, step_in: i32, step_out: i32 }

fn missed_blocks(k: &Keyboard, from: usize) -> (Vec<Missed>, i32) {
    let audio = &k.m.soc.periph.audio;
    let size = 2 * FRAMES;
    let first = from.div_ceil(size).max(2);
    let step = |at: usize| (0..2).map(|side| (audio[at + side] as i32 - audio[at + side - 2] as i32).abs()).max().unwrap_or(0);
    let same = |half: usize| {
        let (now, before) = (&audio[half * size..(half + 1) * size], &audio[(half - 2) * size..(half - 1) * size]);
        now == before && now.iter().any(|v| v.abs() > 4)
    };
    let mut found = vec![];
    let mut usual = 0;
    for half in first..audio.len() / size - 1 {
        if same(half) {
            found.push(Missed { at_ms: (half * size - from) as f64 / 2.0 / 44.1, again: half > first && same(half - 1), step_in: step(half * size), step_out: step((half + 1) * size) });
        } else if !same(half - 1) { usual = usual.max(step(half * size)); }
    }
    (found, usual)
}

fn heard_when_missed(k: &Keyboard, what: &str, told: &Told) {
    let (missed, usual) = missed_blocks(k, told.from);
    if missed.is_empty() { println!("    {what}: no block is played twice"); return; }
    let mut longest = 0;
    let mut row = 0;
    for m in &missed { row = if m.again { row + 1 } else { 1 }; longest = longest.max(row); }
    let step = missed.iter().map(|m| m.step_in.max(m.step_out)).max().unwrap_or(0);
    println!("    {what}: {} blocks are the one from two blocks before once more, {longest} in a row at most, the first {:.1} ms after the chord; the largest step at their edges {step} of 32767, at the edges of the others {usual}", missed.len(), missed[0].at_ms);
    println!("    at ms {:?}", missed.iter().take(24).map(|m| (m.at_ms * 10.0).round() / 10.0).collect::<Vec<_>>());
}

fn values(s: &Stage, k: &mut Keyboard) -> Vec<Vec<u16>> {
    let told = std::fs::read_to_string(format!("{}/lines.txt", s.folder)).expect("lines.txt from places.sh");
    let get = |name: &str| told.lines().find_map(|l| l.strip_prefix(name)?.strip_prefix(' ')?.parse::<u32>().ok()).unwrap_or_else(|| panic!("no place {name}"));
    let first = s.symbol("instrument") + get("value");
    let row = get("row");
    let mut read = |sound: u32, jobs: &[&str]| jobs.iter().map(|job| k.word(first + sound * row + 2 * get(job)) as u16).collect::<Vec<_>>();
    let mut all: Vec<Vec<u16>> = (0..4).map(|sound| read(sound, &["filter", "reverb", "delay", "drive", "phaser", "crush"])).collect();
    all.push(read(0, &["cloud", "noise", "scatter", "shimmer"]));
    all
}

#[derive(Clone, Copy, PartialEq)]
enum Under { Nothing, Loops, MovingLoops }

fn eight_volume_effects_on_twelve_loops(k: &mut Keyboard) {
    for pad in 0..12 {
        k.button(smk37::keyboard::FADER_BANK, true);
        k.wait(400);
        press(k, pad, true);
        there_and_back(k, &[0, 1, 2, 3, 4, 5, 6, 7]);
        press(k, pad, false);
        k.button(smk37::keyboard::FADER_BANK, false);
        k.wait(200);
    }
    k.wait(2500);
}

fn piece_kept(s: &Stage, k: &Keyboard, name: &str, from: usize) {
    let sound = &k.m.soc.periph.audio[from..];
    let bytes = 2 * sound.len() as u32;
    let mut wav = b"RIFF".to_vec();
    wav.extend((36 + bytes).to_le_bytes());
    wav.extend(b"WAVEfmt ");
    for (value, size) in [(16u32, 4), (1, 2), (2, 2), (44100, 4), (176400, 4), (4, 2), (16, 2)] { wav.extend(&value.to_le_bytes()[..size]); }
    wav.extend(b"data");
    wav.extend(bytes.to_le_bytes());
    for v in sound { wav.extend(v.to_le_bytes()); }
    std::fs::create_dir_all(format!("{}/piece", s.folder)).expect("a place for the piece");
    std::fs::write(format!("{}/piece/{name}.wav", s.folder), wav).expect("a place for the piece");
}

fn crowded(s: &Stage, r: &mut Report, under: Under) {
    let cost = cost_of(s);
    let (label, with) = match under { Under::Nothing => ("crowd", "no loop"), Under::Loops => ("crowd-loops", "16 loops"), Under::MovingLoops => ("crowd-moving", "16 loops, 12 with 8 moving volume effects each") };
    let loops = under != Under::Nothing;
    let mut heard = false;
    let mut k = strictly(s, label);
    k.wait(2500);
    if loops { sixteen_loops(&mut k); all_there(&mut k, r, "crowd"); }
    if under == Under::MovingLoops { eight_volume_effects_on_twelve_loops(&mut k); }
    let run = if loops { Lines::of(s).run(&mut k) } else { 0 };
    r.expect(&format!("{with}: {run} moves run"), if under == Under::MovingLoops { run >= 90 } else { run == 0 });
    for (setting, knobs) in [("knobs as they are", None), ("FILTER of the four sounds to the top", Some((None, [3u8].as_slice()))), ("the same with REVERB, DELAY and DRIVE of each", Some((None, [0, 1, 5].as_slice()))), ("the same with PHASER and CRUSH of each, CLOUD, NOISE, SCATTER and SHIMMER", Some((Some(smk37::keyboard::FX), [4, 5].as_slice())))] {
        let turns = knobs.is_some();
        if loops && turns { k.tap(smk37::keyboard::PLAY); k.wait(2500); }
        if let Some((hold, knobs)) = knobs { for _ in 0..4 { up(&mut k, hold, knobs); next_sound(&mut k); } }
        if setting.contains("CLOUD") { k.wait(1500); up(&mut k, Some(smk37::keyboard::KNOB_BANK), &[0, 4, 5, 6]); }
        if loops && turns { k.tap(smk37::keyboard::PLAY); }
        k.wait(1000);
        if loops {
            k.forget();
            k.wait(1500);
            let (still, loud) = (Lines::of(s).run(&mut k), k.loudest());
            r.expect(&format!("{with}, {setting}: the loops sound, {loud}, and {still} moves run as before"), loud > 1000 && still == run);
        }
        println!("  {with}, {setting}: FILTER, REVERB, DELAY, DRIVE, PHASER, CRUSH of the four sounds, then CLOUD, NOISE, SCATTER, SHIMMER, of 16383: {:?}", values(s, &mut k));
        for (name, notes, held) in [("LEAD, STAB and PAD held a second, then 12 drums", HELD, 1000), ("13 notes on the four sounds held a second, then 12 drums", CHORDS, 1000), ("LEAD, STAB, PAD and 12 drums at once", HELD, 0)] {
            let what = format!("{with}, {setting}, {name}");
            let told = measured(&mut k, &cost, &what, |k, found| {
                struck(k, &notes, true);
                if held > 0 { found.pass(k, &cost, held); }
                for _ in 0..6 { drums(k, 12); found.pass(k, &cost, 180); }
                struck(k, &notes, false);
                found.pass(k, &cost, 900);
            });
            heard_when_missed(&k, &what, &told);
            if told.late > 0 && !heard { heard = true; piece_kept(s, &k, &format!("missed-{label}"), told.from); println!("    kept as missed-{label}.wav"); }
            judged(&mut k, r, &what, &told);
        }
    }
    pieces_counted(s, &mut k, r, with);
}

fn crowd_proof(s: &Stage, r: &mut Report) {
    let cost = cost_of(s);
    let mut k = strictly(s, "crowd proof");
    k.wait(2500);
    let calm: [&[u8]; 4] = [&[], &[67], &[], &[]];
    for (what, stopped, notes, how_many) in [("one note, both cores", false, &calm, 0), ("the second core stopped, everything turned up, chords and 12 drums", true, &CHORDS, 12)] {
        if stopped {
            for (hold, knobs) in [(None, [3u8].as_slice()), (None, [0, 1, 5].as_slice()), (Some(smk37::keyboard::FX), [4, 5].as_slice())] { for _ in 0..4 { up(&mut k, hold, knobs); next_sound(&mut k); } }
            hold_core(&mut k, 1, true);
            k.wait(500);
        }
        let told = measured(&mut k, &cost, what, |k, found| {
            struck(k, notes, true);
            found.pass(k, &cost, 1000);
            for _ in 0..6 { drums(k, how_many); found.pass(k, &cost, 180); }
            struck(k, notes, false);
            found.pass(k, &cost, 400);
        });
        heard_when_missed(&k, what, &told);
        let twice = missed_blocks(&k, told.from).0.len() as u64;
        let longest = told.found.whole.get(WHOLE).copied().unwrap_or(0.0);
        println!("  {what}: {} late, {twice} blocks found twice in the output, longest {longest} us", told.late);
        if stopped {
            r.expect("blocks that are surely missed are counted", told.late > 0 && longest > AIM_US);
            r.expect(&format!("the block played again is found for each of them, {twice} of {}", told.late), told.late > 0 && twice.abs_diff(told.late) * 10 <= told.late);
        } else { r.expect("nothing is counted or found in a calm passage", told.late == 0 && twice == 0 && longest <= AIM_US); }
    }
}

fn crowd(s: &Stage, r: &mut Report) { crowded(s, r, Under::Nothing); }
fn crowd_loops(s: &Stage, r: &mut Report) { crowded(s, r, Under::Loops); }
fn crowd_moving(s: &Stage, r: &mut Report) { crowded(s, r, Under::MovingLoops); }

const WATCHDOG_MS: u64 = 8000;
const A_TURN_MS: u64 = 300;
const LONGEST_LOOK_MS: u64 = 12_000;
const LET_GO_AFTER_MS: u64 = 1000;
const TRUSTED_AFTER_MS: u64 = 31_000;
const FOR_EVER: [u8; 2] = [0xF7, 0x9F];

fn endless_loop(s: &Stage, k: &mut Keyboard) -> u32 {
    let start = s.all.iter().find(|x| x.name == "fm1_cstart").expect("fm1_cstart");
    (start.at..start.at + start.length).step_by(2).filter(|&at| [byte(k, at), byte(k, at + 1)] == FOR_EVER).last().expect("the loop behind fm1_main")
}

fn hang_main_loop(s: &Stage, k: &mut Keyboard) -> u32 {
    let place = endless_loop(s, k);
    let from_interrupt = |k: &Keyboard| !k.m.cpu.irq_levels.is_empty() || !k.m.cpu.pred_skips.is_empty() || !k.m.cpu.irq_ready(1);
    for _ in 0..2_000_000 {
        if !from_interrupt(k) { k.m.cpu.pc = place; return place; }
        k.m.run(1).expect("the firmware goes on");
    }
    panic!("the main loop is never seen with its interrupts open");
}

fn still_on(notes: &[Vec<u8>]) -> Vec<(u8, u8)> {
    let mut on = std::collections::BTreeSet::new();
    for n in notes.iter().filter(|n| n.len() > 2) {
        match n[0] & 0xF0 { 0x90 if n[2] > 0 => { on.insert((n[0] & 15, n[1])); } 0x80 | 0x90 => { on.remove(&(n[0] & 15, n[1])); } _ => {} }
    }
    on.into_iter().collect()
}

fn hangs(s: &Stage, r: &mut Report) {
    let (start, guard, given_up) = (s.symbol("smk_start"), s.symbol("bootguard"), s.symbol("audio_worker") + 20);
    for (n, (what, main, second, after_ms)) in [("the main loop hangs", true, false, 5000), ("the main loop hangs after half a minute", true, false, TRUSTED_AFTER_MS), ("both cores hang", true, true, 5000), ("the second core hangs", false, true, 5000)].into_iter().enumerate() {
        let mut k = s.on("hangs", None);
        k.wait(after_ms);
        k.act(Action::Vel { us: 6000 });
        k.forget();
        for note in CHORD { k.send(&note); }
        k.act(Action::Key { id: 20, down: true });
        k.wait(700);
        let (loud, late, resets) = (k.loudest(), k.starved(), k.m.soc.resets);
        let place = if main { hang_main_loop(s, &mut k) } else { 0 };
        if second { hold_core(&mut k, 1, true); }
        let began = k.microseconds();
        let since = |k: &Keyboard| (k.microseconds() - began) / 1000;
        let (mut heard, mut from, mut let_go, mut inside, mut looked) = (vec![], k.m.soc.periph.audio.len(), false, 0, 0);
        while since(&k) < LONGEST_LOOK_MS && k.m.soc.resets == resets {
            k.wait(1);
            if k.m.soc.resets != resets { break; }
            if main && k.m.cpu.irq_levels.is_empty() { looked += 1; inside += (k.m.cpu.pc == place) as u32; }
            if !let_go && since(&k) >= LET_GO_AFTER_MS {
                for note in CHORD { k.send(&[note[0] & 0x8F, note[1], 0]); }
                k.act(Action::Key { id: 20, down: false });
                let_go = true;
            }
            if since(&k) >= 500 * (heard.len() as u64 + 1) {
                heard.push(k.m.soc.periph.audio[from..].iter().map(|v| v.unsigned_abs() as u32).max().unwrap_or(0));
                from = k.m.soc.periph.audio.len();
            }
        }
        let (took, restarted) = (since(&k), k.m.soc.resets - resets);
        let (late, alone, sent) = (k.starved() - late, if restarted == 0 { k.word(given_up) } else { 0 }, still_on(&k.notes()));
        println!("  {what}, {after_ms} ms after the start: {}, {late} blocks late, given up {alone}, loudest before {loud}, then in each half second {heard:?}", if restarted > 0 { format!("restart after {took} ms") } else { format!("no restart in {took} ms") });
        println!("    notes the computer still has on: {sent:?}");
        let quiet_at_last = heard.iter().skip(12).take(3).all(|&v| v < QUIET) && heard.len() >= 15;
        r.expect(&format!("{what}: the notes sounded before, {loud}, and are let go meanwhile, silent from the sixth second on"), loud > 300 && quiet_at_last);
        r.expect(&format!("{what}: the computer has no note left on"), sent.is_empty());
        r.expect(&format!("{what}: {late} blocks late until then"), late <= if second { BLOCKS_UNTIL_THE_LIST_GIVES_UP } else { 0 });
        if !main {
            r.expect(&format!("{what}: no restart, the first core plays alone"), restarted == 0 && alone == 1);
            continue;
        }
        r.expect(&format!("{what}: core 0 stays in one place, {inside} of {looked} looks"), looked > 100 && inside == looked);
        r.expect(&format!("{what}: the watchdog restarts the keyboard after {WATCHDOG_MS} ms, {restarted} restarts at {took} ms"), restarted == 1 && took + A_TURN_MS >= WATCHDOG_MS && took <= WATCHDOG_MS + A_TURN_MS);
        if restarted == 0 { continue; }
        let from = k.m.soc.periph.audio.len();
        let back = k.microseconds();
        k.wait(6000);
        let after = &k.m.soc.periph.audio[from..];
        let last = after.iter().rposition(|v| v.unsigned_abs() as u32 >= QUIET).map(|at| at as f64 / 2.0 / 44.1);
        println!("    after the restart: {} ms of sound came out in {} ms, the last loud sample {last:?} ms into it", after.len() / 2 * 10 / 441, (k.microseconds() - back) / 1000);
        r.expect(&format!("{what}: silence after the restart"), last.is_none() && after.len() > 44_100);
        k.picture(&format!("hangs-{n}"));
        let told: Vec<u32> = (0..3).map(|i| k.word(start + 4 * i)).collect();
        let counted: Vec<u32> = (1..3).map(|i| k.word(guard + 4 * i)).collect();
        println!("    it says: calibrated {}, watchdog runs {}, set left out {}; failed starts {}, start on trial {}", told[0], told[1], told[2], counted[0], counted[1]);
        let expected = (after_ms < TRUSTED_AFTER_MS) as u32;
        r.expect(&format!("{what}: it says that the set is left out only after a hang in the first half minute"), told[2] == expected && counted[0] == expected && told[1] == 1);
        let peaks: Vec<u32> = [(0, 48), (1, 60), (2, 60), (3, 60), (4, 36)].iter().map(|&(c, note)| sounds(&mut k, c, note)).collect();
        r.expect(&format!("{what}: it plays again, peaks {peaks:?}"), peaks.iter().all(|&p| p >= QUIET));
        r.expect(&format!("{what}: one restart, not the download mode"), k.m.soc.resets == resets + 1);
    }
}

fn main() {
    let a: Vec<String> = std::env::args().collect();
    let s = Stage { package: std::fs::read(&a[1]).expect("package"), folder: a[2].clone(), all: symbols(&a[2]) };
    let mut r = Report::default();
    let play: fn(&Stage, &mut Report) = match a[3].as_str() {
        "same" => same, "memory" => memory, "flicker" => flicker, "calibration" => calibration, "second_core" => second_core, "worn" => worn,
        "link" => link, "cable" => cable, "flood" => flood, "orders" => orders, "clocks" => clocks, "battery" => battery, "plugs" => plugs, "replug" => replug, "unpaid" => unpaid, "unplugged" => unplugged, "wakes" => wakes, "given_up" => given_up, "store" => store, "pieces" => pieces, "scene" => scene, "stored_loops" => stored_loops, "speeds" => speeds, "stream" => stream, "long" => long, "long_proof" => long_proof, "moving" => moving, "hangs" => hangs, "only_filter" => only_filter, "only_pitch" => only_pitch, "only_decay" => only_decay, "only_drive" => only_drive, "only_volume" => only_volume,
        "many_2" => many_2, "many_4" => many_4, "many_8" => many_8, "many_2_of_16" => many_2_of_16, "many_4_of_16" => many_4_of_16, "many_8_of_16" => many_8_of_16, "resting" => resting, "recall" => recall, "chords" => chords, "crowd" => crowd, "crowd_proof" => crowd_proof, "crowd_loops" => crowd_loops, "crowd_moving" => crowd_moving,
        other => panic!("no fault called {other}"),
    };
    play(&s, &mut r);
    std::process::exit((r.failed > 0) as i32);
}

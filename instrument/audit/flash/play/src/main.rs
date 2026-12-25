mod maker;
mod buttons;
mod stages;
mod store;

use fm1_core::Bus;
use fm1_soc::reality::Reality;
use fm1_soc::spiflash::FlashTimes;
use smk37::keyboard::*;
use smk37::update::guard;
use smk37::Report;

const DOWNLOAD: &[u8] = b"usb_update_mode";
const UPDATE: [u8; 6] = [0xF0, 0x22, 0x24, 0x35, 0x7F, 0xF7];
const DOWNLOAD_PLEASE: [u8; 6] = [0xF0, 0x22, 0x24, 0x35, 0x7D, 0xF7];

struct Files { ours: Vec<u8>, stock: Vec<u8>, loader: Vec<u8>, out: String, symbols: String }

struct Watch { k: Keyboard, clock: u32, last: u32, restarts: u32, downloads: u32, lit: usize, started_ops: u32 }

impl Watch {
    fn on(f: &Files, package: &[u8], flash: Option<&[u8]>) -> Watch {
        let mut k = Keyboard::on(package, "audit", &f.out, false, flash);
        guard(&mut k);
        let clock = symbol(&f.symbols, "fm1_ms").expect("fm1_ms");
        let started_ops = k.m.soc.flash.ops;
        Watch { k, clock, last: 0, restarts: 0, downloads: 0, lit: 0, started_ops }
    }
    fn look(&mut self) {
        let now = self.k.word(self.clock);
        if now < self.last {
            self.restarts += 1;
        }
        self.last = now;
        let word: Vec<u8> = (0..15).map(|i| self.k.m.soc.read8(0x01C7FD80 + i)).collect();
        if word == DOWNLOAD {
            self.downloads += 1;
            self.lit = self.k.m.soc.lcd.fb.iter().filter(|&&p| p != 0).count();
            for i in 0..15 { self.k.m.soc.write8(0x01C7FD80 + i, 0); }
        }
    }
    fn wait(&mut self, ms: u64) {
        let until = self.k.microseconds() + ms * 1000;
        while self.k.microseconds() < until {
            if let Err(why) = self.k.m.run(1000) { panic!("halted: {why}"); }
            self.look();
        }
        self.k.wait(0);
    }
    fn ops(&self) -> u32 { self.k.m.soc.flash.ops - self.started_ops }
    fn sounds(&mut self) -> bool {
        self.k.forget();
        self.k.key(20, true);
        self.wait(300);
        let loud = self.k.loudest() > 200;
        self.k.key(20, false);
        loud
    }
    fn hold(&mut self, buttons: &[u8], ms: u64) {
        for down in [true, false] {
            for &b in buttons { self.k.act(fm1_soc::Action::Key { id: fm1_soc::smk::BTN0 + b, down }); }
            self.wait(if down { ms } else { 300 });
        }
    }
    fn plays_a_loop(&mut self) {
        self.k.pad(0, 700);
        self.k.pad(0, 0);
        for _ in 0..3 { self.k.key(20, true); self.wait(200); self.k.key(20, false); self.wait(200); }
        self.k.pad(0, 700);
        self.k.pad(0, 0);
        self.wait(500);
    }
    fn restart(&mut self) { self.k.m.soc.write32(0x10000, 0x10); }
}

fn in_turn<T: Send>(count: usize, does: impl Fn(usize) -> T + Sync) -> Vec<T> {
    let jobs = std::env::var("JOBS").ok().and_then(|n| n.parse().ok()).unwrap_or(1usize).clamp(1, count.max(1));
    if jobs == 1 { return (0..count).map(does).collect(); }
    let (next, done) = (std::sync::atomic::AtomicUsize::new(0), std::sync::Mutex::new(vec![]));
    std::thread::scope(|s| for _ in 0..jobs {
        s.spawn(|| loop {
            let at = next.fetch_add(1, std::sync::atomic::Ordering::Relaxed);
            if at >= count { break; }
            let said = does(at);
            done.lock().unwrap().push((at, said));
        });
    });
    let mut done = done.into_inner().unwrap();
    done.sort_by_key(|d| d.0);
    done.into_iter().map(|d| d.1).collect()
}

fn stream(package: &[u8]) -> Vec<u8> {
    let blocks = fm1_soc::fwsc::container(package).0;
    let mut out: Vec<u8> = (0..blocks).flat_map(|i| package[i * 0x30..i * 0x30 + 0x2F].to_vec()).collect();
    out.extend(&package[blocks * 0x30..]);
    out
}

fn alone(f: &Files, base: &[u8], r: &mut Report) {
    let mut w = Watch::on(f, &f.ours, Some(base));
    w.wait(4000);
    let before = w.k.word(w.clock);
    w.k.confirms = false;
    let end = w.k.serve_update(&stream(&f.ours), 20);
    w.look();
    let after = w.k.word(w.clock);
    r.expect(&format!("A2 the update message alone restarts nothing: clock {before} then {after} ms"), end.is_err() && after > before + 15000);
    r.expect(&format!("A3 the update message alone writes nothing, with a package behind it: {} writes, {end:x?}", w.ops()), w.ops() == 0);
}

fn alone_download(f: &Files, base: &[u8], r: &mut Report) {
    let mut w = Watch::on(f, &f.ours, Some(base));
    w.wait(4000);
    w.k.send(&DOWNLOAD_PLEASE);
    w.wait(3000);
    let loud = w.sounds();
    w.wait(17000);
    r.expect(&format!("A4 the download message alone does nothing: {} times in download mode, {} restarts", w.downloads, w.restarts), w.downloads == 0 && w.restarts == 0);
    r.expect("S1 a key sounds while it asks", loud);
}

fn pressed(f: &Files, base: &[u8], r: &mut Report) {
    let mut w = Watch::on(f, &f.ours, Some(base));
    w.wait(4000);
    w.k.confirms = true;
    let end = w.k.serve_update(&stream(&f.ours), 40);
    r.expect(&format!("W1 the update message, KNOB BANK and REC stage the loader: {end:x?}, {} writes", w.ops()), matches!(end, Ok(at) if at > 0) && w.ops() > 0);
    let now = w.k.flash();
    r.expect("W2 staging touches 0xBB000 to 0xBFFFF only", now[..0xBB000] == base[..0xBB000] && now[0xC0000..] == base[0xC0000..] && w.k.touched.is_empty());
    let mut w = Watch::on(f, &f.ours, Some(base));
    w.wait(4000);
    w.k.send(&DOWNLOAD_PLEASE);
    w.wait(500);
    w.hold(&[KNOB_BANK, REC], 1500);
    w.wait(500);
    r.expect("W3 the download message, KNOB BANK and REC lead to download mode", w.downloads > 0);
}

fn gesture_in_a_set(f: &Files, base: &[u8], r: &mut Report) {
    for (name, message) in [("update", UPDATE), ("download", DOWNLOAD_PLEASE)] {
        for (what, buttons, plays) in [("GLOBE held as for tempo", &[GLOBE][..], false), ("KNOB BANK and REC held while a loop plays", &[KNOB_BANK, REC][..], true), ("KNOB BANK held as for the mix", &[KNOB_BANK][..], false)] {
            let mut w = Watch::on(f, &f.ours, Some(base));
            w.wait(4000);
            if plays { w.plays_a_loop(); }
            w.k.forget();
            w.k.send(&message);
            w.wait(600);
            let sound = w.k.loudest();
            w.hold(buttons, 1500);
            w.wait(18000);
            r.expect(&format!("A8 a stray {name} message, then {what}: {} times in download mode, {} restarts, {} writes, sound meanwhile {sound}", w.downloads, w.restarts, w.ops()), w.downloads == 0 && w.restarts == 0 && w.ops() == 0 && (!plays || sound > 200));
        }
    }
}

fn p33(k: &mut Keyboard, operation: u32, at: u32, value: u32) {
    const CON: u32 = 0x13E08;
    k.m.soc.write32(CON, 0);
    for byte in [operation << 5 | at >> 8 & 3, at & 255, value] {
        k.m.soc.write32(CON + 4, byte);
        k.m.soc.write32(CON, 0x11);
    }
    k.m.soc.write32(CON, 0);
}

fn starts_again(w: &mut Watch, cause: u32) {
    let before = w.k.m.soc.resets;
    p33(&mut w.k, 1, 0xA0, 0x10);
    for _ in 0..1000 {
        w.k.m.run(20).expect("runs");
        if w.k.m.soc.resets != before { break; }
    }
    assert_eq!(w.k.m.soc.resets, before + 1, "one reset");
    p33(&mut w.k, 0, 0x12, cause);
}

fn restarts(f: &Files, base: &[u8], r: &mut Report) {
    for (name, causes, wanted) in [
        ("switched off and on, the memory kept", &[1u32, 1, 1, 1, 1, 1][..], None),
        ("switched off and on, both power bits", &[3, 3, 3, 3, 3, 3][..], None),
        ("the watchdog", &[4, 4, 4][..], Some(2)),
        ("the watchdog, a power bit left standing", &[5, 5, 5][..], Some(2)),
        ("a restart of its own", &[0x40, 0x40, 0x40][..], Some(2)),
        ("no cause told", &[0, 0, 0][..], Some(2)),
        ("switched on in between", &[4, 1, 4, 1, 4][..], Some(3)),
    ] {
        let mut w = Watch::on(f, &f.ours, Some(base));
        w.wait(4000);
        let mut at = None;
        for (turn, &cause) in causes.iter().enumerate() {
            starts_again(&mut w, cause);
            w.wait(4000);
            if w.downloads > 0 { at = Some(turn + 1); break; }
        }
        let sounds = at.is_none() && w.sounds();
        r.expect(&format!("A5 {name}: {} restarts within 30 s each, download mode after {at:?}, sounds {sounds}", causes.len()), at == wanted && (wanted.is_some() || sounds) && w.k.touched.is_empty());
    }
    let mut w = Watch::on(f, &f.ours, Some(base));
    for _ in 0..4 { w.wait(32_000); starts_again(&mut w, 4); }
    w.wait(4000);
    r.expect(&format!("A5 the watchdog four times, 32 s apart: {} times in download mode", w.downloads), w.downloads == 0);
}

fn failed_starts(f: &Files, base: &[u8], r: &mut Report) {
    let mut w = Watch::on(f, &f.ours, Some(base));
    for turn in 1..=3 {
        w.wait(4000);
        w.k.m.soc.lcd.fb.iter_mut().for_each(|p| *p = 0);
        w.restart();
        w.wait(8000);
        println!("  after restart {turn} within 30 s: {} restarts, {} times in download mode, {} lit dots then", w.restarts, w.downloads, w.lit);
        if w.downloads > 0 { break; }
    }
    w.k.picture("failed-starts");
    r.expect(&format!("A5 failed starts end in download mode with words on the screen: {} lit dots", w.lit), w.downloads > 0 && w.lit > 300);
}

const DRIVER_WAITS_US: u64 = 500_000;

fn slow_erase(f: &Files, base: &[u8], sector_us: u64, page_us: u64, seconds: u64, r: &mut Report) -> (u32, u32) {
    let mut flash = base.to_vec();
    flash[0xBB000..0xC0000].fill(0x55);
    let mut w = Watch::on(f, &f.ours, Some(&flash));
    w.k.m.soc.make_real(Reality::default(), Some(FlashTimes { page_us, sector_us, block_us: 2_000_000 }));
    let until = w.k.microseconds() + seconds * 1_000_000;
    let (mut in_driver, mut handed_back) = (0u32, 0u32);
    while w.k.microseconds() < until {
        if let Err(why) = w.k.m.run(200) { println!("  halted: {why}"); break; }
        w.look();
        let busy = w.k.m.soc.periph.cycles < w.k.m.soc.flash.busy_until;
        if busy {
            if w.k.m.soc.read32(0x5101C) & 0x20 != 0 { handed_back += 1 } else { in_driver += 1 }
        }
    }
    println!("  sector {} ms: {} writes, chip seen busy {in_driver} times inside the driver and {handed_back} times handed back, {} restarts, {} times in download mode, {} commands refused by a busy chip", sector_us / 1000, w.ops(), w.restarts, w.downloads, w.k.m.soc.flash.refused_while_busy);
    if seconds < 20 {
        r.expect(&format!("A6 a sector that takes {} ms is never handed back busy", sector_us / 1000), in_driver > 100 && handed_back == 0);
        let left = w.k.flash()[0xBC000..0xC0000].iter().all(|&b| b == 0x55);
        if sector_us > DRIVER_WAITS_US { r.expect("W4 a sector slower than the driver waits is tried once, the others stay for another start", w.ops() == 1 && left); }
        else { r.expect("W4 the damaged staging place is empty afterwards", w.k.flash()[0xBB000..0xC0000].iter().all(|&b| b == 0xFF)); }
    }
    (w.restarts, w.downloads)
}

fn refused(f: &Files, r: &mut Report) {
    let mut flash = maker::layout(&f.ours, &maker::home(f));
    for b in &mut flash[0x3F00..0x3F20] { *b ^= 0x5A; }
    let mut w = Watch::on(f, &f.ours, Some(&flash));
    w.wait(5000);
    w.k.confirms = true;
    let before = w.k.word(w.clock);
    let from = w.k.microseconds();
    let end = w.k.serve_update(&stream(&f.stock), 30);
    let after = w.k.word(w.clock);
    let passed = ((w.k.microseconds() - from) / 1000) as u32;
    r.expect(&format!("A7 V016 is refused by another boot loader without a restart: {end:x?}, {passed} ms passed, the clock went from {before} to {after}"), after + 500 > before + passed);
    r.expect("W5 the refusal writes nothing", w.ops() == 0 && w.k.touched.is_empty());
    w.last = 0;
    r.expect("W6 and it plays on", w.sounds());
}

fn noise(f: &Files, base: &[u8], r: &mut Report) {
    let results: Vec<(u32, u32, u32)> = in_turn(4, |seed| {
            let mut w = Watch::on(f, &f.ours, Some(base));
            w.wait(4000);
            let mut x = 0x9E3779B97F4A7C15u64.wrapping_mul(seed as u64 + 1);
            let mut next = move || { x ^= x << 13; x ^= x >> 7; x ^= x << 17; (x >> 16) as u32 };
            for turn in 0..700u32 {
                let message: Vec<u8> = match next() % 4 {
                    0 => vec![0xF0, 0x22, 0x24, 0x35, (turn % 128) as u8, 0xF7],
                    1 => std::iter::once(0xF0).chain((0..next() % 60).map(|_| (next() & 127) as u8)).chain(std::iter::once(0xF7)).collect(),
                    2 => vec![0xF8 | (next() & 7) as u8],
                    _ => vec![0x80 | (next() & 0x3F) as u8, (next() & 127) as u8, (next() & 127) as u8],
                };
                w.k.send(&message);
                w.wait(20);
            }
            w.wait(16000);
            (w.ops(), w.restarts, w.downloads)
    });
    r.expect(&format!("W7 2800 messages, every last byte of the maker's six among them: writes, restarts, download mode {results:?}"), results.iter().all(|&(a, b, c)| a + b + c == 0));
}

fn wear(f: &Files, base: &[u8], r: &mut Report) {
    let mut flash = base.to_vec();
    let mut each = vec![];
    for _ in 0..4 {
        let mut w = Watch::on(f, &f.ours, Some(&flash));
        w.wait(5000);
        each.push(w.ops());
        flash = w.k.flash();
    }
    r.expect(&format!("D6 a start writes nothing: {each:?} writes in four starts"), each.iter().all(|&n| n == 0));
    flash[0xBB000..0xC0000].fill(0x55);
    let mut each = vec![];
    for _ in 0..3 {
        let mut w = Watch::on(f, &f.ours, Some(&flash));
        w.wait(5000);
        each.push(w.ops());
        flash = w.k.flash();
    }
    r.expect(&format!("D6 a damaged staging place is cleaned once: {each:?} writes in three starts"), each[0] > 0 && each[0] <= 5 && each[1] + each[2] == 0);
}

fn staging_cut(f: &Files, base: &[u8], r: &mut Report) {
    let mut k = Keyboard::on(&f.ours, "clean", &f.out, false, Some(base));
    k.wait(4000);
    let first = k.m.soc.flash.ops;
    k.confirms = true;
    let mut states: Vec<Vec<u8>> = vec![];
    let end = k.serve_update_seen(&stream(&f.ours), 40, &mut |now| states.push(now[0xBB000..0xC0000].to_vec()));
    let operations = k.m.soc.flash.ops - first;
    let mut cut: Vec<Vec<u8>> = in_turn(12, |i| {
            let mut k = Keyboard::on(&f.ours, "cut", &f.out, false, Some(base));
            k.wait(4000);
            k.confirms = true;
            k.m.soc.flash.cut_at = Some(k.m.soc.flash.ops + 1 + i as u32 * operations / 12);
            let _ = k.serve_update(&stream(&f.ours), 6);
            k.flash()[0xBB000..0xC0000].to_vec()
    });
    println!("  staging: {end:x?}, {operations} writes, {} states and {} writes cut half way", states.len(), cut.len());
    states.append(&mut cut);
    let fine: Vec<bool> = in_turn(states.len(), |i| {
                let mut flash = base.to_vec();
                flash[0xBB000..0xC0000].copy_from_slice(&states[i]);
                let mut w = Watch::on(f, &f.ours, Some(&flash));
                w.wait(3500);
                let fine = w.sounds() && w.restarts == 0 && w.downloads == 0 && w.ops() <= 5 && w.k.touched.is_empty();
                let mut again = Watch::on(f, &f.ours, Some(&w.k.flash()));
                again.wait(3000);
                fine && again.ops() == 0
    });
    let bad: Vec<usize> = (0..fine.len()).filter(|&i| !fine[i]).collect();
    r.expect(&format!("D8 power cut at {} places while staging: it starts, sounds, writes at most five sectors once; wrong at {bad:?}", states.len()), operations > 20 && bad.is_empty());
}

fn install_cut(f: &Files, r: &mut Report) {
    let mut k = Keyboard::on(&f.stock, "V016", &f.out, false, Some(&maker::home(f)));
    k.wait(5000);
    let staged = match k.serve_update(&stream(&f.ours), 60) { Ok(at) if at > 0 => at, other => { r.expect(&format!("V016 stages ours: {other:x?}"), false); return; } };
    let flash = k.flash();
    println!("  staged at {staged:x}");
    let mut k = Keyboard::loader(&f.loader, &flash, "loader");
    k.m.soc.make_real(Reality::default(), Some(FlashTimes::TYPICAL));
    guard(&mut k);
    let mut was = flash.clone();
    let mut steps: Vec<(usize, Vec<u8>)> = vec![];
    let end = k.serve_update_seen(&stream(&f.ours), 180, &mut |now| {
        for at in (0..now.len()).step_by(4096) {
            if now[at..at + 4096] != was[at..at + 4096] {
                was[at..at + 4096].copy_from_slice(&now[at..at + 4096]);
                steps.push((at, now[at..at + 4096].to_vec()));
            }
        }
    });
    let outside: Vec<usize> = steps.iter().map(|s| s.0).filter(|&at| !(0x4000..0xC0000).contains(&at)).collect();
    r.expect(&format!("D1 D2 D3 the loader ends with {end:?} after {} states, outside its own range at {outside:x?}", steps.len()), end == Ok(0) && outside.is_empty() && k.touched.is_empty() && steps.len() > 500);
    let tried: Vec<usize> = (0..steps.len()).filter(|&i| i < 40 || i + 40 > steps.len() || i % 37 == 0).collect();
    let steps = &steps;
    let flash = &flash;
    let mut seen: Vec<(usize, usize, char)> = in_turn(tried.len(), |at| {
                let i = tried[at];
                let mut now = flash.clone();
                for (at, sector) in &steps[..=i] { now[*at..*at + 4096].copy_from_slice(sector); }
                let mut k = Keyboard::on(&f.ours, "state", &f.out, false, Some(&now));
                let clock = symbol(&f.symbols, "fm1_ms").unwrap();
                let mut verdict = 'D';
                for _ in 0..2_000_000 {
                    if k.m.run(1000).is_err() { verdict = 'X'; break; }
                    if k.update_record().is_some() { verdict = 'L'; break; }
                    let word: Vec<u8> = (0..15).map(|b| k.m.soc.read8(0x01C7FD80 + b)).collect();
                    if word == DOWNLOAD { verdict = 'U'; break; }
                    if k.microseconds() > 700_000 && k.word(clock) > 100 { verdict = 'A'; break; }
                    if k.microseconds() > 4_000_000 { break; }
                }
                (i, steps[i].0, verdict)
    });
    seen.sort();
    let count = |c: char| seen.iter().filter(|s| s.2 == c).count();
    println!("  of {} states tried: {} hand over to the staged loader, {} start the application, {} go to download mode, {} stop, {} say nothing", seen.len(), count('L'), count('A'), count('U'), count('X'), count('D'));
    let lost: Vec<_> = seen.iter().filter(|s| "UXD".contains(s.2)).map(|s| format!("{}:{:x}:{}", s.0, s.1, s.2)).collect();
    println!("  not rescued by the keyboard itself: {lost:?}");
    println!("  every state tried, of {}, as number:sector:end: {}", steps.len(), seen.iter().map(|s| format!("{}:{:x}:{}", s.0, s.1, s.2)).collect::<Vec<_>>().join(" "));
    let first = steps.iter().position(|s| s.0 != 0x4000 && s.0 != 0x91000).unwrap_or(0);
    r.expect(&format!("D8 every cut after the first sector is rescued without a computer in download mode (first sector done at state {first})"), seen.iter().filter(|s| s.0 >= first).all(|s| "LA".contains(s.2)));
    r.expect("D8 no half written application is started", seen.iter().filter(|s| s.2 == 'A').all(|s| s.0 + 40 > steps.len()));
}

fn returns_early(k: &mut Keyboard, function: u32, stack: u32, arguments: [u32; 4]) -> bool {
    const HOME: u32 = 0x01C7FF00;
    k.m.cpu.regs[..4].copy_from_slice(&arguments);
    k.m.cpu.sp = stack;
    k.m.cpu.rets = HOME;
    k.m.cpu.pc = function;
    for _ in 0..90 {
        if k.m.cpu.step(&mut k.m.soc).is_err() { panic!("the driver stopped at {:x}", k.m.cpu.pc); }
        if k.m.cpu.pc == HOME { return true; }
    }
    false
}

fn ranges(taken: &std::collections::BTreeSet<u32>, step: u32) -> Vec<(u32, u32)> {
    let mut out: Vec<(u32, u32)> = vec![];
    for &at in taken {
        match out.last_mut() { Some(last) if last.1 == at => last.1 = at + step, _ => out.push((at, at + step)) }
    }
    out
}

fn driver(name: &str, k: &mut Keyboard, folder: &str, low: u32, high: u32, r: &mut Report) {
    let (erase, program) = (symbol(folder, "fl_erase4k_ram").expect("erase"), symbol(folder, "fl_prog_ram").expect("program"));
    let stack = k.m.cpu.sp - 512;
    let from = stack - 2048;
    k.m.soc.flash.cut_at = Some(0);
    k.m.soc.flash.times = None;
    let mut erased = std::collections::BTreeSet::new();
    let mut crooked = 0u32;
    for sector in 0..1u32 << 20 {
        if !returns_early(k, erase, stack, [sector << 12, from, 0, 0]) { erased.insert(sector << 12); }
    }
    for at in 0..0x100000u32 { if at & 0xFFF != 0 && at % 7 < 2 && !returns_early(k, erase, stack, [at, from, 0, 0]) { crooked += 1; } }
    println!("  {name}: the linked erase takes {:x?}", ranges(&erased, 0x1000));
    let inside = |at: u32, n: u32| at >= low && at < high && n <= high - at && !(at < 0xEB000 && at + n > 0xC0000);
    r.expect(&format!("D1 D2 D3 {name}: of 1048576 sector addresses the linked erase takes {} and no protected one, and {crooked} crooked ones", erased.len()), !erased.is_empty() && erased.iter().all(|&at| inside(at, 0x1000)) && crooked == 0);
    for at in [0x0u32, 0x3FFF, 0xC0000, 0xC1000, 0xC1FFF, 0xC2000, 0xEA000, 0xEAFFF, 0xF4000, 0xFF000, 0xFFFFF] {
        if (low..0xC0000).contains(&at) { continue; }
        let written = !returns_early(k, program, stack, [at, from, 1, from]);
        r.expect(&format!("E{at:05x} {name}: the linked code refuses to write it, taken {written}, and to erase its sector, taken {}", erased.contains(&(at & !0xFFF))), !written && !erased.contains(&(at & !0xFFF)));
    }
    let (mut taken, mut wrong, mut tried) = (0u32, vec![], 0u32);
    let mut one = |k: &mut Keyboard, at: u32, n: u32| {
        tried += 1;
        if returns_early(k, program, stack, [at, from, n, from]) { return; }
        taken += 1;
        if n == 0 || n > 256 || (at & 0xFF) + n > 256 || !inside(at, n) { wrong.push((at, n)); }
    };
    for at in 0..0x100000u32 { one(k, at, 1); }
    for page in 0..0x1000u32 { for n in [0, 2, 255, 256, 257, 0x1000, 0x7FFFFFFF, 0x80000000, 0xFFFFFFFF] { for off in [0, 1, 128, 255] { one(k, page << 8 | off, n); } } }
    for mirror in 1..0x1000u32 { for sector in (0..0x100u32).step_by(3) { for n in [1, 256, 0u32.wrapping_sub(mirror << 20)] { one(k, mirror << 20 | sector << 12, n); } } }
    r.expect(&format!("D1 D2 D3 {name}: of {tried} page writes the linked code takes {taken}, wrong ones {:x?}", &wrong[..wrong.len().min(6)]), taken > 1000 && wrong.is_empty());
    r.expect(&format!("W8 {name}: the watch over the driver let no command through"), k.m.soc.flash.revision == 0 || k.m.soc.flash.cut());
}

fn main() {
    let a: Vec<String> = std::env::args().collect();
    let read = |p: String| std::fs::read(&p).unwrap_or_else(|e| panic!("{p}: {e}"));
    let f = Files { ours: read(format!("{}/package.fwsc", a[1])), loader: std::fs::read(format!("{}/loader.bin", a[1])).unwrap_or_default(), stock: read(a[2].clone()), out: format!("{}/pictures", a[1]), symbols: a[1].clone() };
    let only = a.get(3).cloned().unwrap_or_default();
    let base = maker::layout(&f.ours, &maker::home(&f));
    let parts: Vec<(&str, Box<dyn Fn(&mut Report) + Sync>)> = vec![
        ("alone", Box::new(|r| alone(&f, &base, r))),
        ("alone-download", Box::new(|r| alone_download(&f, &base, r))),
        ("pressed", Box::new(|r| pressed(&f, &base, r))),
        ("gesture", Box::new(|r| gesture_in_a_set(&f, &base, r))),
        ("failed-starts", Box::new(|r| failed_starts(&f, &base, r))),
        ("restarts", Box::new(|r| restarts(&f, &base, r))),
        ("slow-erase", Box::new(|r| { slow_erase(&f, &base, 700_000, 600, 9, r); slow_erase(&f, &base, 300_000, 3_000, 6, r); })),
        ("dead-chip", Box::new(|r| { let (restarts, downloads) = slow_erase(&f, &base, 600_000_000, 600, 60, r); println!("  a chip that never gets ready: {restarts} restarts, {downloads} times in download mode in 60 s"); })),
        ("refused", Box::new(|r| refused(&f, r))),
        ("noise", Box::new(|r| noise(&f, &base, r))),
        ("ours-leaves", Box::new(|r| maker::ours_leaves_it(&f, r))),
        ("data-of-others", Box::new(|r| maker::data_of_others(&f, r))),
        ("there-and-back", Box::new(|r| maker::there_and_back(&f, r))),
        ("signs", Box::new(|r| maker::signs_of_life(&f, r))),
        ("way-back", Box::new(|r| maker::way_back(&f, r))),
        ("mapping", Box::new(|r| maker::damaged_mapping(&f, r))),
        ("store-left", Box::new(|r| store::what_store_leaves(&f, r))),
        ("store-cut", Box::new(|r| store::store_cut(&f, &base, r))),
        ("store-dump", Box::new(|r| store::dump(&f, &base, r))),
        ("store-old", Box::new(|r| store::old_layouts(&f, &base, r))),
        ("store-times-0", Box::new(|r| store::times(&f, &base, 0, r))),
        ("store-times-1", Box::new(|r| store::times(&f, &base, 1, r))),
        ("store-times-2", Box::new(|r| store::times(&f, &base, 2, r))),
        ("store-refused", Box::new(|r| store::refused(&f, &base, r))),
        ("store-cut-full", Box::new(|r| store::store_cut_full(&f, &base, r))),
        ("restore", Box::new(|r| maker::restore(&f, r))),
        ("stages", Box::new(|r| stages::stages(&f, r))),
        ("buttons", Box::new(|r| { buttons::stub_in_package(&f, r); buttons::ways_in(&f, r); buttons::left_out(&f, &base, r); })),
        ("hanging", Box::new(|r| buttons::hanging(&f, r))),
        ("dead-application", Box::new(|r| buttons::dead_application(&f, r))),
        ("factory-reset", Box::new(|r| maker::factory_reset(&f, r))),
        ("wear", Box::new(|r| wear(&f, &base, r))),
        ("staging-cut", Box::new(|r| staging_cut(&f, &base, r))),
        ("install-cut", Box::new(|r| install_cut(&f, r))),
        ("driver-application", Box::new(|r| { let mut k = Keyboard::on(&f.ours, "driver", &f.out, false, Some(&base)); k.wait(3000); driver("application", &mut k, &f.symbols, 0xBB000, 0xF4000, r) })),
        ("driver-loader", Box::new(|r| { let mut k = Keyboard::loader(&f.loader, &base, "driver"); k.wait(1500); driver("loader", &mut k, &format!("{}/loader", a[1]), 0x4000, 0xC0000, r) })),
    ];
    let mut failed = 0;
    for (name, part) in parts.iter().filter(|(name, _)| only.is_empty() || only.split(',').any(|o| o == *name)) {
        println!("== {name}");
        let mut r = Report::default();
        let ended = std::panic::catch_unwind(std::panic::AssertUnwindSafe(|| part(&mut r)));
        if ended.is_err() { println!("  FAIL {name} ended early"); failed += 1; }
        failed += r.failed;
    }
    println!("failed {failed}");
}

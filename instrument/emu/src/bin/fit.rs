use fm1_core::Bus;
use smk37::keyboard::*;
use smk37::Report;

const NAMES: [&str; 11] = ["lead", "stab", "pad", "bass", "drums", "waiting", "mix", "whole", "hands", "effects", "far"];
const HANDS: [&str; 14] = ["come", "before", "moves", "shapes", "loops", "players", "refresh", "ways", "early", "submit", "links", "midi", "keys", "events"];
const GOAL_US: f64 = 0.5 * 725.6;
const HIGHEST_YET_US: f64 = 445.0;
const LIMIT_US: f64 = if HIGHEST_YET_US > GOAL_US { HIGHEST_YET_US } else { GOAL_US };
const CHORDS: [&[u8]; 5] = [&[36, 43], &[60, 67], &[60, 63, 67, 70], &[48, 55, 60, 63, 67], &[36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 46, 47]];

const NORMAL: [&[u8]; 5] = [&[36], &[], &[60, 63, 67], &[], &[36, 42, 46]];

struct Run { blocks: u32, most: Vec<f64>, mean: Vec<f64>, hands: Vec<(f64, f64)>, starved: u64, late: u32, loudest: u32, shown: f64, moves: u32, acts: Vec<(String, f64, f64)>, worst: Vec<f64> }

struct Code { places: Vec<(u32, u32, String)> }

impl Code {
    fn read(folder: &str) -> Code {
        let text = std::fs::read_to_string(format!("{folder}/symbols.txt")).unwrap();
        let mut places: Vec<_> = text.lines().filter_map(|l| {
            let w: Vec<_> = l.split_whitespace().collect();
            let from = u32::from_str_radix(w.first()?, 16).ok()?;
            let long = u32::from_str_radix(w.get(w.len().checked_sub(2)?)?, 16).ok()?;
            (l.contains(" F ") && long > 0).then(|| (from, long, w[w.len() - 1].to_string()))
        }).collect();
        places.sort();
        Code { places }
    }
    fn at(&self, pc: u32) -> usize {
        let n = self.places.partition_point(|p| p.0 <= pc);
        if n > 0 && pc < self.places[n - 1].0 + self.places[n - 1].1 { n - 1 } else { self.places.len() }
    }
}

fn where_it_goes(k: &mut Keyboard, code: &Code, name: &str, mut press: impl FnMut(&mut Keyboard)) {
    let hz = k.m.soc.periph.hz as f64;
    let block = (hz * 32.0 / 44100.0) as u64;
    let began = k.m.soc.periph.cycles;
    let mut spent = vec![vec![0u64; code.places.len() + 1]; 48];
    let mut pressed = false;
    loop {
        let was = k.m.soc.periph.cycles;
        let n = ((was - began) / block) as usize;
        if n >= spent.len() { break; }
        if n >= 8 && !pressed { press(k); pressed = true; }
        let place = code.at(k.m.cpu.pc);
        if let Err(why) = k.m.run(6) { panic!("{name}: the firmware halted: {why}"); }
        spent[n][place] += k.m.soc.periph.cycles - was;
    }
    let usual: Vec<f64> = (0..=code.places.len()).map(|p| (0..8).map(|n| spent[n][p] as f64).sum::<f64>() / 8.0).collect();
    let more = |n: usize| -> Vec<(f64, usize)> {
        let mut m: Vec<_> = (0..code.places.len()).map(|p| (spent[n][p] as f64 - usual[p], p)).filter(|m| m.0 > hz * 1.5e-6 && !code.places[m.1].2.starts_with("main")).collect();
        m.sort_by(|a, b| b.0.total_cmp(&a.0));
        m
    };
    let strange = |n: usize| -> f64 { more(n).iter().filter(|m| usual[m.1] < hz * 0.5e-6).map(|m| m.0).sum() };
    let worst = (8..spent.len()).max_by(|&a, &b| strange(a).total_cmp(&strange(b))).unwrap();
    let list = more(worst).iter().take(24).map(|m| format!("{} {:.1}", code.places[m.1].2, m.0 * 1e6 / hz)).collect::<Vec<_>>().join(", ");
    println!("    where {name} goes, us more than before in block {}: {list}", worst - 8);
}

fn move_everything(k: &mut Keyboard) {
    for pad in 0..16u8 {
        if pad > 0 && pad % 4 == 0 { k.button(PATCH, true); k.wait(40); k.button(PATCH, false); k.wait(500); }
        k.pad(pad, 3000);
        k.pad(pad, 0);
        for key in [pad * 3 % 12, (pad * 3 + 1) % 12, 24, (pad * 3 + 2) % 12] { k.key(key, true); k.key(key, false); }
    }
    k.pad(15, 3000);
    k.pad(15, 0);
    k.wait(300);
    k.button(FADER_BANK, true);
    k.wait(300);
    for pad in 0..12u8 { k.pad(pad, 3000); }
    for turn in 0..4 { for knob in 0..8u8 { k.knob(knob, if turn % 2 == 0 { 24 } else { -6 }); } }
    for pad in 0..12u8 { k.pad(pad, 0); }
    k.button(FADER_BANK, false);
    k.wait(1500);
}

fn play(package: &[u8], folder: &str, pictures: &str, notes_of: [&[u8]; 5], drums: usize, shift: u64, moves: bool) -> Run {
    let cost = symbol(folder, "instrument_cost").expect("instrument_cost");
    let hands_at = symbol(folder, "hands_cost").expect("hands_cost");
    let sound = symbol(folder, "smk_sound").expect("smk_sound");
    let mut k = Keyboard::on(package, "fit", pictures, true, None);
    k.wait(2500 + shift);
    for channel in 0..5u8 { for control in [91, 93, 71, 75] { k.send(&[0xB0 | channel, control, 90]); } }
    k.wait(200);
    if moves { move_everything(&mut k); }
    for i in 0..1 + 2 * NAMES.len() as u32 { for b in 0..4 { k.m.soc.write8(cost + i * 4 + b, 0); } }
    for i in 0..4 * HANDS.len() as u32 + 1 { for b in 0..4 { k.m.soc.write8(hands_at + i * 4 + b, 0); } }
    let starved = k.starved();
    let late = k.word(sound + 4);
    k.forget();
    for beat in 0..16 {
        for (part, notes) in notes_of.iter().enumerate() {
            let notes = if part == 4 { &notes[..drums] } else { notes };
            for &note in notes.iter() {
                if part < 4 { k.send(&[0x80 | part as u8, note, 0]); }
                k.send(&[0x90 | part as u8, note, 110 - (beat % 4) as u8]);
            }
        }
        k.wait(180);
    }
    let starved = k.starved() - starved;
    let blocks = k.word(cost);
    let most = (0..NAMES.len() as u32).map(|i| k.word(cost + 4 + 4 * i) as f64 / 24.0).collect();
    let mean = (0..NAMES.len() as u32).map(|i| k.word(cost + 4 + 4 * (NAMES.len() as u32 + i)) as f64 / 24.0 / blocks.max(1) as f64).collect();
    let hands = (0..HANDS.len() as u32).map(|i| (k.word(hands_at + 4 * (HANDS.len() as u32 + i)) as f64 / 24.0 / blocks.max(1) as f64, k.word(hands_at + 4 * i) as f64 / 24.0)).collect();
    let worst = (0..HANDS.len() as u32).map(|i| k.word(hands_at + 4 * (2 * HANDS.len() as u32 + i)) as f64 / 24.0).collect();
    let shown = symbol(folder, "shown_cost").map_or(0.0, |at| k.word(at + 4) as f64 / 24.0);
    let bar = |k: &mut Keyboard, loud: u8| for (part, notes) in notes_of.iter().enumerate() { for &note in if part == 4 { &notes[..drums] } else { notes } { if part < 4 { k.send(&[0x80 | part as u8, note, 0]); } k.send(&[0x90 | part as u8, note, loud]); } };
    let moves = symbol(folder, "moves_running").map_or(0, |at| k.word(at));
    let whole = NAMES.iter().position(|n| *n == "hands").unwrap() as u32;
    let block = NAMES.iter().position(|n| *n == "whole").unwrap() as u32;
    let mut acts = vec![];
    if std::env::var("FIT_QUICK").is_ok() { return Run { worst, acts, blocks, most, mean, hands, shown, moves, starved, late: k.word(sound + 4) - late, loudest: k.loudest() }; }
    if moves > 0 {
        const LOW: u8 = 100;
        let steps: [(&'static str, &[(u8, bool)]); 9] = [("PATCH and a free key, which keeps", &[(PATCH, true), (LOW + 5, true), (LOW + 5, false), (PATCH, false)]), ("PATCH and a key, 96 moves to sleep", &[(PATCH, true), (LOW, true), (LOW, false), (PATCH, false)]), ("PATCH and a key, 96 moves woken", &[(PATCH, true), (LOW + 5, true), (LOW + 5, false), (PATCH, false)]), ("< of that", &[(BACK, true), (BACK, false)]), ("PLAY stops", &[(PLAY, true), (PLAY, false)]), ("PLAY begins", &[(PLAY, true), (PLAY, false)]), ("<", &[(BACK, true), (BACK, false)]), ("< again", &[(BACK, true), (BACK, false)]), ("AUTOMATION", &[(FADER_BANK, true), (FADER_BANK, false)])];
        for (name, buttons) in steps {
            for b in 0..4 { k.m.soc.write8(cost + 4 + whole * 4 + b, 0); k.m.soc.write8(cost + 4 + block * 4 + b, 0); }
            for &(button, down) in buttons { if button >= LOW { k.key(button - LOW, down); } else { k.button(button, down); } k.wait(if button == PATCH && down { 400 } else { 20 }); }
            k.wait(400);
            acts.push((name.to_string(), k.word(cost + 4 + whole * 4) as f64 / 24.0, k.word(cost + 4 + block * 4) as f64 / 24.0));
        }
        let struck: [(&'static str, u8, u64); 6] = [("96 moves to sleep, every note 1 ms later", 0, 1), ("96 moves woken, every note 1 ms later", 5, 1), ("< of that, every note 1 ms later", BACK, 1), ("96 moves to sleep, every note 2 ms later", 0, 2), ("96 moves woken, every note 2 ms later", 5, 2), ("< of that, every note 2 ms later", BACK, 2)];
        for (name, what, ms) in struck {
            let back = name.starts_with('<');
            if !back { k.button(PATCH, true); k.wait(400); }
            for b in 0..4 { k.m.soc.write8(cost + 4 + whole * 4 + b, 0); k.m.soc.write8(cost + 4 + block * 4 + b, 0); }
            if back { k.button(BACK, true); k.wait(20); k.button(BACK, false); } else { k.key(what, true); }
            k.wait(ms);
            bar(&mut k, 101 + ms as u8);
            k.wait(60);
            if !back { k.key(what, false); k.button(PATCH, false); }
            k.wait(400);
            acts.push((name.to_string(), k.word(cost + 4 + whole * 4) as f64 / 24.0, k.word(cost + 4 + block * 4) as f64 / 24.0));
        }
    }
    if moves > 0 {
        const KEPT: u8 = 5;
        let hands_word = cost + 4 + whole * 4;
        let worst_at = hands_at + 16 * HANDS.len() as u32;
        let clear = |k: &mut Keyboard| { for at in [whole, block] { for b in 0..4 { k.m.soc.write8(cost + 4 + at * 4 + b, 0); } } for b in 0..4 { k.m.soc.write8(worst_at + b, 0); } };
        let peak = |k: &mut Keyboard, ms: u64| { let mut best = (0u32, 0u64); for at in 0..ms { clear(k); k.wait(1); let took = k.word(hands_word); if took > best.0 { best = (took, at); } } best.1 };
        let begins = |k: &mut Keyboard| { k.button(PLAY, true); k.wait(20); k.button(PLAY, false); k.wait(300); k.button(PLAY, true); k.wait(20); k.button(PLAY, false); };
        let ready = |k: &mut Keyboard, what: u8| if what != BACK { k.button(PATCH, true); };
        let act = |k: &mut Keyboard, what: u8| if what == BACK { k.button(BACK, false); } else { k.key(what, true); };
        let ends = |k: &mut Keyboard, what: u8| { if what != BACK { k.key(what, false); k.button(PATCH, false); } k.wait(300); };
        begins(&mut k);
        k.wait(940);
        let strikes = 940 + peak(&mut k, 60);
        k.button(PLAY, true); k.wait(20); k.button(PLAY, false); k.wait(300);
        let mut takes = [0u64; 3];
        for (n, what) in [0u8, KEPT, BACK].into_iter().enumerate() {
            ready(&mut k, what);
            k.wait(400);
            if what == BACK { k.button(BACK, true); k.wait(20); }
            act(&mut k, what);
            takes[n] = peak(&mut k, 30);
            ends(&mut k, what);
        }
        ready(&mut k, KEPT); k.wait(400); act(&mut k, KEPT); k.wait(30); ends(&mut k, KEPT);
        k.button(PLAY, true); k.wait(20); k.button(PLAY, false); k.wait(300);
        let code = Code::read(folder);
        use fm1_soc::{smk, Action};
        let press = |which: u8, button: bool, down: bool| move |k: &mut Keyboard| { k.act(Action::Key { id: if button { smk::BTN0 + which } else { which }, down }); };
        ready(&mut k, KEPT);
        k.wait(400);
        where_it_goes(&mut k, &code, "PATCH and a key, moves woken", press(KEPT, false, true));
        ends(&mut k, KEPT);
        k.button(BACK, true);
        where_it_goes(&mut k, &code, "< of that", press(BACK, true, false));
        k.wait(300);
        where_it_goes(&mut k, &code, "PLAY", press(PLAY, true, true));
        k.button(PLAY, false);
        k.wait(300);
        where_it_goes(&mut k, &code, "PLAY again", press(PLAY, true, true));
        k.button(PLAY, false);
        k.wait(300);
        where_it_goes(&mut k, &code, "AUTOMATION", press(FADER_BANK, true, true));
        k.button(FADER_BANK, false);
        k.wait(300);
        println!("    the loops strike {strikes} ms after PLAY; the presses count after {takes:?} ms");
        for early in 0..4u64 {
            for (n, (name, what)) in [("96 moves to sleep", 0u8), ("96 moves woken", KEPT), ("< of that", BACK), ("", KEPT)].into_iter().enumerate() {
                begins(&mut k);
                ready(&mut k, what);
                let rest = strikes - takes[n % 3].min(strikes) - early;
                k.wait(rest - 20);
                if what == BACK { k.button(BACK, true); }
                k.wait(20);
                clear(&mut k);
                act(&mut k, what);
                k.wait(30);
                if n < 3 { let parts = HANDS.iter().enumerate().map(|(p, part)| format!("{part} {:.0}", k.word(hands_at + 4 * (2 * HANDS.len() + p) as u32) as f64 / 24.0)).collect::<Vec<_>>().join(" "); acts.push((format!("{name}, {early} ms before all loops strike ({parts})"), k.word(hands_word) as f64 / 24.0, k.word(cost + 4 + block * 4) as f64 / 24.0)); }
                ends(&mut k, what);
            }
        }
    }
    Run { worst, acts, blocks, most, mean, hands, shown, moves, starved, late: k.word(sound + 4) - late, loudest: k.loudest() }
}

fn look(package: &[u8], folder: &str, pictures: &str, moves: bool) {
    let cost = symbol(folder, "instrument_cost").expect("instrument_cost");
    let code = Code::read(folder);
    let mut k = Keyboard::on(package, "look", pictures, true, None);
    k.wait(2500);
    for channel in 0..5u8 { for control in [91, 93, 71, 75] { k.send(&[0xB0 | channel, control, 90]); } }
    k.wait(200);
    if moves { move_everything(&mut k); }
    let hz = k.m.soc.periph.hz as f64;
    let whole = NAMES.iter().position(|n| *n == "whole").unwrap() as u32;
    use std::collections::HashMap;
    let mut now: [HashMap<u32, u64>; 2] = [HashMap::new(), HashMap::new()];
    let mut best: Vec<(u32, [HashMap<u32, u64>; 2])> = vec![];
    let mut mean: [HashMap<u32, u64>; 2] = [HashMap::new(), HashMap::new()];
    let mut count = 0u64;
    let mut blocks = k.word(cost);
    for beat in 0..8 {
        for (part, notes) in CHORDS.iter().enumerate() {
            for &note in notes.iter() {
                if part < 4 { k.send(&[0x80 | part as u8, note, 0]); }
                k.send(&[0x90 | part as u8, note, 110 - (beat % 4) as u8]);
            }
        }
        let until = k.m.soc.periph.cycles + (hz * 0.18) as u64;
        while k.m.soc.periph.cycles < until {
            let was = k.m.soc.periph.cycles;
            let pc = k.m.cpu.pc;
            let far = k.m.cpu1.as_ref().map_or(0, |c| c.pc);
            if let Err(why) = k.m.run(1) { panic!("look: the firmware halted: {why}"); }
            let took = k.m.soc.periph.cycles - was;
            *now[0].entry(pc).or_default() += took;
            *now[1].entry(far).or_default() += took;
            let seen = k.word(cost);
            if seen != blocks {
                blocks = seen;
                let spent = k.word(cost + 4 + 4 * whole);
                for b in 0..4 { k.m.soc.write8(cost + 4 + 4 * whole + b, 0); }
                for c in 0..2 { for (&p, &t) in &now[c] { *mean[c].entry(p).or_default() += t; } }
                count += 1;
                let old = std::mem::take(&mut now);
                best.push((spent, old));
                best.sort_by(|a, b| b.0.cmp(&a.0));
                best.truncate(3);
            }
        }
    }
    let name = if moves { "moves" } else { "strike" };
    let tell = |what: &str, map: &HashMap<u32, u64>, over: f64| {
        let mut by: HashMap<usize, u64> = HashMap::new();
        for (&p, &t) in map { *by.entry(code.at(p)).or_default() += t; }
        let mut rows: Vec<_> = by.into_iter().collect();
        rows.sort_by(|a, b| b.1.cmp(&a.1));
        println!("LOOK {name} {what}: {}", rows.iter().take(45).map(|&(f, t)| format!("{} {:.1}", code.places.get(f).map_or("?", |p| p.2.as_str()), t as f64 * 1e6 / hz / over)).collect::<Vec<_>>().join(", "));
    };
    for (n, (spent, maps)) in best.iter().enumerate() {
        tell(&format!("block {n} of {:.1} us, first core", *spent as f64 / 24.0), &maps[0], 1.0);
        tell(&format!("block {n} of {:.1} us, second core", *spent as f64 / 24.0), &maps[1], 1.0);
    }
    tell("mean, first core", &mean[0], count as f64);
    tell("mean, second core", &mean[1], count as f64);
    let mut lines: HashMap<u32, (u64, u64)> = HashMap::new();
    for c in 0..2 { for (&p, &t) in &mean[c] { lines.entry(p).or_default().0 += t; } }
    for c in 0..2 { for (&p, &t) in &best[0].1[c] { lines.entry(p).or_default().1 += t; } }
    let mut rows: Vec<_> = lines.into_iter().collect();
    rows.sort();
    let text = rows.iter().map(|(p, (m, b))| format!("{p:x} {:.3} {:.3}", *m as f64 * 1e6 / hz / count as f64, *b as f64 * 1e6 / hz)).collect::<Vec<_>>().join("\n");
    std::fs::write(format!("{folder}/look-{name}.txt"), text).unwrap();
}

fn main() {
    if std::env::var("FIT_LOOK").is_ok() {
        let a: Vec<String> = std::env::args().collect();
        let package = std::fs::read(&a[1]).expect("package");
        std::thread::scope(|s| { for moves in [false, true] { let (p, a) = (&package, &a); s.spawn(move || look(p, &a[3], &a[2], moves)); } });
        return;
    }
    let a: Vec<String> = std::env::args().collect();
    let package = std::fs::read(&a[1]).expect("package");
    let mut r = Report::default();
    let half = std::env::var("HALF_FRAMES").ok().and_then(|v| v.parse::<u32>().ok()).unwrap_or(32);
    println!("  halves of {half} frames");
    let runs: Vec<(usize, u64, Run)> = std::thread::scope(|s| {
        let all: Vec<_> = [(0usize, 0u64, false), (4, 0, false), (12, 0, false), (12, 3, false), (12, 0, true)].iter().map(|&(drums, shift, moves)| { let (p, a) = (&package, &a); s.spawn(move || (drums, shift, play(p, &a[3], &a[2], if drums == 0 { NORMAL } else { CHORDS }, if drums == 0 { 3 } else { drums }, shift, moves))) }).collect();
        all.into_iter().map(|t| t.join().unwrap()).collect()
    });
    for (drums, shift, run) in &runs {
        let set = if *drums == 0 { "a normal set: bass, one stab, kick and two hats, delay and reverb".to_string() } else { format!("13 notes and {drums} drums at once") };
        let set = if run.moves > 0 { format!("{set}, and {} moves on twelve loops with all volume effects", run.moves) } else { set };
        println!("  {set}, begun {shift} ms later: {} blocks of 725 us, starved {}, late {}, peak {}", run.blocks, run.starved, run.late, run.loudest);
        println!("    the shown text, most {:.1} us with interrupts in it", run.shown);
        for i in 0..NAMES.len() { println!("    {:8} mean {:6.1} us, most {:6.1} us", NAMES[i], run.mean[i], run.most[i]); }
        println!("    of the hands, mean and most in us: {}", HANDS.iter().zip(&run.hands).map(|(name, (mean, most))| format!("{name} {mean:.1} {most:.1}")).collect::<Vec<_>>().join(", "));
        println!("    the hands' longest block: {}", HANDS.iter().zip(&run.worst).map(|(name, us)| format!("{name} {us:.1}")).collect::<Vec<_>>().join(", "));
        for (name, most, whole) in &run.acts { println!("    the controls at {name}: {most:.1} us at most, the first core {whole:.1}"); }
        r.expect(&format!("{set}: no block missed"), run.blocks > 3000 && run.starved == 0 && run.late == 0);
        for (core, at) in [("first", 7), ("second", 10)] {
            println!("    the {core} core: {:.1} us at most, {:.0} % of a block; the aim is 30 to 50 %", run.most[at], run.most[at] / 7.256);
            r.expect(&format!("{set}: the {core} core within {LIMIT_US:.0} us"), run.most[at] > 0.0 && run.most[at] < LIMIT_US);
        }
    }
    r.expect("96 moves ran in the heaviest set", runs.last().is_some_and(|(_, _, run)| run.moves == 96));
    std::process::exit((r.failed > 0) as i32);
}

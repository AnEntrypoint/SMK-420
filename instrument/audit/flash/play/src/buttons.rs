use crate::store::{places_table, stored_start};
use crate::Files;
use fm1_core::Bus;
use fm1_soc::{smk, Action};
use smk37::keyboard::*;
use smk37::Report;

const MAILBOX: u32 = 0x01C7FD80;
const WORD: &[u8] = b"usb_update_mode";
const STATE_BYTES: u32 = 66000;
const PLAIN: u32 = 12;
const TURNED: i32 = 60;

struct End { download: Option<u64>, resets: u32, sounds: bool }

fn told(e: &End) -> String {
    format!("{}, {} restarts{}", e.download.map_or("no download mode".into(), |ms| format!("download mode after {ms} ms")), e.resets, if e.sounds { ", sounds" } else { "" })
}

fn holds(f: &Files, buttons: &[u8], limit_ms: u64) -> End {
    let mut k = Keyboard::on(&f.ours, "buttons", &f.out, false, None);
    let from = k.m.soc.resets;
    for &b in buttons { k.act(Action::Key { id: smk::BTN0 + b, down: true }); }
    while k.microseconds() / 1000 < limit_ms {
        if k.m.run(1000).is_err() { break; }
        if (0..WORD.len() as u32).all(|i| k.m.soc.read8(MAILBOX + i) == WORD[i as usize]) {
            return End { download: Some(k.microseconds() / 1000), resets: k.m.soc.resets as u32 - from as u32, sounds: false };
        }
    }
    for &b in buttons { k.act(Action::Key { id: smk::BTN0 + b, down: false }); }
    k.wait(100);
    k.forget();
    k.key(20, true);
    k.wait(300);
    k.key(20, false);
    End { download: None, resets: k.m.soc.resets as u32 - from as u32, sounds: k.loudest() > 200 }
}

pub fn ways_in(f: &Files, r: &mut Report) {
    for (name, buttons, opens) in [
        ("OCTAVE- alone", &[OCTAVE_DOWN][..], true),
        ("FADER BANK alone", &[FADER_BANK][..], false),
        ("KNOB BANK with REC", &[KNOB_BANK, REC][..], true),
        ("OCTAVE- with OCTAVE+", &[OCTAVE_DOWN, OCTAVE_UP][..], false),
        ("OCTAVE+ alone", &[OCTAVE_UP][..], false),
        ("REC alone", &[REC][..], false),
        ("> with OCTAVE+", &[OUT, OCTAVE_UP][..], false),
        ("nothing", &[][..], false),
    ] {
        let end = holds(f, buttons, 4000);
        r.expect(&format!("K24 {name} held from power-on: {}", told(&end)), if opens { end.download.is_some() } else { end.download.is_none() && end.sounds });
    }
}

pub fn stub_in_package(f: &Files, r: &mut Report) {
    let k = Keyboard::on(&f.ours, "stub", &f.out, false, None);
    let linked = std::fs::read(format!("{}/melodee.bin", f.symbols)).expect("melodee.bin");
    let there = &k.m.soc.xip[0x120..0x1000];
    r.expect(&format!("K28 the stub the chip reads from the package is the one that was linked, version {}", linked[14]), there == &linked[..0xEE0]);
}

pub fn dead_application(f: &Files, r: &mut Report) {
    for (name, buttons, opens) in [
        ("OCTAVE- alone", &[OCTAVE_DOWN][..], true),
        ("nothing", &[][..], false),
        ("KNOB BANK with REC", &[KNOB_BANK, REC][..], false),
        ("FADER BANK alone", &[FADER_BANK][..], false),
    ] {
        let end = holds(f, buttons, 30_000);
        r.expect(&format!("K25 the application hangs at its first line, {name} held from power-on: {}", told(&end)), end.download.is_some() == opens && !end.sounds);
    }
}

const REACHED: u32 = 0x51C4_ED1A;

pub fn hanging(f: &Files, r: &mut Report) {
    let mark = symbol(&f.symbols, "audit_reached").expect("a build that hangs on purpose");
    for (name, buttons, from_ms, limit_ms) in [
        ("nothing", &[][..], 0, 60_000),
        ("KNOB BANK with REC from power-on", &[KNOB_BANK, REC][..], 0, 6_000),
        ("OCTAVE- from power-on", &[OCTAVE_DOWN][..], 0, 6_000),
        ("KNOB BANK with REC only after 3 s", &[KNOB_BANK, REC][..], 3_000, 40_000),
    ] {
        let mut k = Keyboard::on(&f.ours, "hanging", &f.out, false, None);
        let from = k.m.soc.resets;
        let (mut pressed, mut reached, mut download, mut first) = (false, None, None, None);
        while k.microseconds() / 1000 < limit_ms {
            let ms = k.microseconds() / 1000;
            if !pressed && ms >= from_ms { pressed = true; for &b in buttons { k.act(Action::Key { id: smk::BTN0 + b, down: true }); } }
            if k.m.run(1000).is_err() { break; }
            if reached.is_none() && k.word(mark) == REACHED { reached = Some(ms); }
            if first.is_none() && k.m.soc.resets != from { first = Some(ms); }
            if (0..WORD.len() as u32).all(|i| k.m.soc.read8(MAILBOX + i) == WORD[i as usize]) { download = Some(ms); break; }
        }
        let mut sounds = false;
        if download.is_none() {
            for &b in buttons { k.act(Action::Key { id: smk::BTN0 + b, down: false }); }
            k.wait(100);
            k.forget();
            k.key(20, true);
            k.wait(300);
            k.key(20, false);
            sounds = k.loudest() > 200;
        }
        let end = End { download, resets: k.m.soc.resets as u32 - from as u32, sounds };
        let soon = from_ms == 0 && !buttons.is_empty();
        let fine = if soon { end.download.is_some_and(|ms| ms < 1200) } else { reached.is_some() && (end.download.is_some() || end.sounds && end.resets == 0) };
        r.expect(&format!("K27 {name}: the hang is reached after {reached:?} ms, {}, the first restart after {first:?} ms", told(&end)), fine);
    }
}

struct State { bytes: Vec<u8>, plain: u32 }

fn state(f: &Files, flash: &[u8], held: &[u8], clicks: i32) -> State {
    let (from, guard) = (symbol(&f.symbols, "instrument").unwrap(), symbol(&f.symbols, "bootguard").unwrap());
    let mut k = Keyboard::on(&f.ours, "state", &f.out, false, Some(flash));
    for &b in held { k.act(Action::Key { id: smk::BTN0 + b, down: true }); }
    while k.microseconds() < 1_500_000 { k.m.run(1000).unwrap(); }
    for &b in held { k.act(Action::Key { id: smk::BTN0 + b, down: false }); }
    k.wait(3000);
    if clicks != 0 { k.knob(0, clicks); k.wait(500); }
    State { bytes: (0..STATE_BYTES).map(|i| k.m.soc.read8(from + i)).collect(), plain: k.word(guard + PLAIN) }
}

pub fn left_out(f: &Files, base: &[u8], r: &mut Report) {
    let with = stored_start(f, base, TURNED);
    r.expect("K26 our start state is stored", places_table(&with).contains_key(&0));
    let (empty, turned, brought) = (state(f, base, &[], 0), state(f, base, &[], TURNED), state(f, &with, &[], 0));
    let half = |s: &State, at: usize| i16::from_le_bytes([s.bytes[at], s.bytes[at + 1]]);
    let marks: Vec<usize> = (0..STATE_BYTES as usize - 1).step_by(2).filter(|&at| half(&turned, at) != half(&empty, at) && half(&turned, at) == half(&brought, at)).collect();
    println!("  half words that tell the stored state from a plain one: {marks:x?}");
    r.expect(&format!("K26 without a button the stored state is brought back, plain is {}", brought.plain), !marks.is_empty() && brought.plain == 0);
    for (name, held, out) in [("<", &[BACK][..], true), (">", &[OUT][..], false), ("KNOB BANK", &[KNOB_BANK][..], false)] {
        let seen = state(f, &with, held, 0);
        let as_empty = marks.iter().filter(|&&at| half(&seen, at) == half(&empty, at)).count();
        let as_stored = marks.iter().filter(|&&at| half(&seen, at) == half(&brought, at)).count();
        r.expect(&format!("K26 {name} held from power-on: plain is {}, {as_empty} of {} marks as without the stored state, {as_stored} as with it", seen.plain, marks.len()), !marks.is_empty() && if out { seen.plain != 0 && as_empty == marks.len() } else { seen.plain == 0 && as_stored == marks.len() });
    }
}

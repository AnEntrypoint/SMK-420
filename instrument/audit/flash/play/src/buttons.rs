use crate::store::{places_table, stored};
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
    let with = stored(f, base, TURNED, (0, 20));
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

use fm1_core::Bus;
use fm1_soc::Action;
use smk37::keyboard::*;

const HANDS: u32 = 8;
const WHOLE: u32 = 7;
const COSTS: u32 = 11;
const LINES: u32 = 96;
const ON: u8 = 1;
const ASLEEP: u8 = 2;
const CALLS: u64 = 12;
const FULL: u8 = 8;
const PLAIN: u8 = 9;

struct Chip { k: Keyboard, cost: u32, sound: u32, lines: u32, line: u32, state: u32, kept: u32 }

struct Spent { hands: f64, whole: f64, late: u32, starved: u64 }

impl Chip {
    fn states(&mut self) -> (u32, u32, u32) {
        let (mut on, mut asleep, mut kept) = (0, 0, 0);
        for n in 0..LINES {
            let at = self.lines + n * self.line;
            let state = self.k.m.soc.read8(at + self.state) as u8;
            on += (state == ON) as u32;
            asleep += (state == ASLEEP) as u32;
            kept += (state != 0 && self.k.m.soc.read8(at + self.kept) & 1 != 0) as u32;
        }
        (on, asleep, kept)
    }

    fn over(&mut self, act: impl FnOnce(&mut Keyboard)) -> Spent {
        for b in 0..4 * (1 + 2 * COSTS) { self.k.m.soc.write8(self.cost + b, 0); }
        let (late, starved) = (self.k.word(self.sound + 4), self.k.starved());
        act(&mut self.k);
        let us = |ticks: u32| ticks as f64 / 24.0;
        Spent { hands: us(self.k.word(self.cost + 4 + 4 * HANDS)), whole: us(self.k.word(self.cost + 4 + 4 * WHOLE)), late: self.k.word(self.sound + 4) - late, starved: self.k.starved() - starved }
    }
}

fn hold(k: &mut Keyboard, button: u8) { k.button(button, true); k.wait(400); }

fn told(what: &str, s: &Spent) {
    println!("  {what}: hands and moves {:.1} us at most in one block, the whole block {:.1} us of 725.6, late {}, starved {}", s.hands, s.whole, s.late, s.starved);
}

fn main() {
    let a: Vec<String> = std::env::args().collect();
    let package = std::fs::read(&a[1]).expect("package");
    let place = |name: &str| symbol(&a[2], name).unwrap_or_else(|| panic!("{name}"));
    let offsets = std::fs::read_to_string(format!("{}/offsets.txt", a[2])).expect("offsets");
    let offset = |name: &str| offsets.lines().find_map(|l| l.strip_prefix(name)?.trim().parse::<u32>().ok()).unwrap_or_else(|| panic!("{name}"));
    let k = Keyboard::on(&package, "dear", &format!("{}/dear", a[2]), true, None);
    let mut c = Chip { k, cost: place("instrument_cost"), sound: place("smk_sound"), lines: place("instrument") + offset("lines "), line: offset("line "), state: offset("state "), kept: offset("kept ") };
    c.k.wait(2500);
    hold(&mut c.k, PATCH);
    c.k.key(PLAIN, true);
    c.k.key(PLAIN, false);
    c.k.button(PATCH, false);
    for pad in 0..16u8 {
        c.k.pad(pad, 3000);
        c.k.pad(pad, 0);
        for key in 0..if pad == 0 { 12u8 } else { 2 } { c.k.key(key, true); c.k.key(key, false); }
        c.k.key(24 + pad % 8, true);
        c.k.key(24 + pad % 8, false);
    }
    c.k.pad(15, 3000);
    c.k.pad(15, 0);
    c.k.wait(1000);
    let plain = c.over(|k| k.wait(1000));
    told("16 loops, no move", &plain);
    for drum in 0..12u8 {
        c.k.act(Action::Key { id: drum, down: true });
        c.k.wait(60);
        for knob in 3..8u8 { c.k.knob(knob, if knob % 2 == 0 { 24 } else { -24 }); }
        for fader in 2..4u8 { c.k.fader(fader, if drum % 2 == 0 { 900 } else { 100 }); }
        c.k.key(drum, false);
    }
    hold(&mut c.k, FADER_BANK);
    for bank in 0..4u8 {
        c.k.pad(bank * 4, 3000);
        c.k.pad(bank * 4, 0);
        for fader in 0..4u8 { c.k.fader(fader, if bank % 2 == 0 { 800 } else { 200 }); }
    }
    c.k.button(FADER_BANK, false);
    for knob in 0..8u8 { c.k.knob(knob, 12); }
    c.k.wait(1500);
    let (on, _, _) = c.states();
    let moving = c.over(|k| k.wait(1000));
    told(&format!("16 loops and {on} moves, nobody touches"), &moving);
    hold(&mut c.k, PATCH);
    c.k.key(FULL, true);
    c.k.key(FULL, false);
    c.k.button(PATCH, false);
    let (_, _, kept) = c.states();
    let (mut sleeps, mut wakes) = (vec![], vec![]);
    let (mut slept, mut woke) = (LINES, LINES);
    for call in 0..CALLS {
        c.k.wait(300 + 7 * call);
        hold(&mut c.k, PATCH);
        sleeps.push(c.over(|k| { k.key(PLAIN, true); k.key(PLAIN, false); }));
        slept = slept.min(c.states().1);
        c.k.wait(100 + 3 * call);
        wakes.push(c.over(|k| { k.key(FULL, true); k.key(FULL, false); }));
        woke = woke.min(c.states().0);
        c.k.button(PATCH, false);
    }
    println!("{kept} moves kept by one key, at least {slept} asleep before each of {CALLS} calls, at least {woke} run after it");
    for (what, all) in [("the call that puts them to sleep", &sleeps), ("the call that wakes them", &wakes)] {
        let most = |f: fn(&Spent) -> f64| all.iter().map(f).fold(0.0, f64::max);
        told(what, &Spent { hands: most(|s| s.hands), whole: most(|s| s.whole), late: all.iter().map(|s| s.late).sum(), starved: all.iter().map(|s| s.starved).sum() });
    }
    let back = c.over(|k| k.tap(BACK));
    told("BACK after the call", &back);
    let pads = c.over(|k| { for pad in 0..16u8 { k.act(Action::Adc { ch: pad, value: 3000 }); } k.wait(100); for pad in 0..16u8 { k.act(Action::Adc { ch: pad, value: 0 }); } k.wait(100); });
    told("all 16 pads at once", &pads);
    let knobs = c.over(|k| { for knob in 0..8u8 { k.act(Action::Enc { enc: knob, clicks: 9 }); } k.wait(200); });
    told("all 8 knobs at once", &knobs);
    hold(&mut c.k, GLOBE);
    let clears = c.over(|k| { k.key(11, true); k.wait(1500); k.key(11, false); });
    told("CLEAR ALL", &clears);
    c.k.button(GLOBE, false);
    c.k.wait(500);
    for _ in 0..16 {
        for key in 0..12u8 { c.k.act(Action::Key { id: key, down: true }); }
        c.k.wait(70);
        for key in 0..12u8 { c.k.act(Action::Key { id: key, down: false }); }
        c.k.wait(70);
    }
    hold(&mut c.k, SEQ);
    let played = c.over(|k| { k.pad(3, 3000); k.pad(3, 0); });
    told("SEQ and an empty pad: the 192 notes just played become a loop", &played);
    c.k.button(SEQ, false);
    let undone = c.over(|k| k.tap(BACK));
    told("BACK after it", &undone);
    if kept < LINES || slept < LINES || woke < LINES { println!("NOT the case of {LINES} moves"); std::process::exit(2); }
    let all = sleeps.iter().chain(&wakes).chain([&back, &pads, &knobs, &clears, &played, &undone]);
    std::process::exit(all.into_iter().any(|s| s.late != 0 || s.starved != 0) as i32);
}

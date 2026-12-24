use fm1_core::Bus;
use fm1_soc::{Action, XipCache};
use smk37::keyboard::*;

const HANDS: u32 = 8;
const WHOLE: u32 = 7;
const COSTS: u32 = 11;
const LINES: u32 = 96;
const ON: u8 = 1;
const PLAYS: u64 = 12;

#[derive(Clone, Copy, PartialEq)]
enum Cache { Warm, ColdAtThePress, ColdAllAlong }

const WAYS: [(Cache, &str); 3] = [(Cache::Warm, "cache warm"), (Cache::ColdAtThePress, "cache cold at the press"), (Cache::ColdAllAlong, "cache cold in every millisecond")];

struct Places { cost: u32, sound: u32, lines: u32, line: u32, state: u32, key: u32, taking: u32, own_from: u32, own_room: u32, loops: u32, a_loop: u32, playing: u32, stopped: u32 }

struct Spent { hands: f64, whole: f64, late: u32, starved: u64 }

fn cold(k: &mut Keyboard) { if k.m.soc.xip_cache.is_some() { k.m.soc.xip_cache = Some(XipCache::default()); } }

fn on_lines(k: &mut Keyboard, p: &Places) -> Vec<(u32, bool)> {
    (0..LINES).map(|n| p.lines + n * p.line).filter(|at| k.m.soc.read8(at + p.state) as u8 == ON).collect::<Vec<_>>().into_iter()
        .map(|at| (k.m.soc.read8(at + p.key) as u32 | (k.m.soc.read8(at + p.key + 1) as u32) << 8, k.m.soc.read8(at + p.taking) as u32 & 1 != 0)).collect()
}

fn loops(k: &mut Keyboard, p: &Places) -> usize { (0..16).filter(|n| k.m.soc.read8(p.loops + n * p.a_loop + p.playing) != 0).count() }

fn stands(k: &mut Keyboard, p: &Places) -> bool { k.m.soc.read8(p.stopped) != 0 }

fn over(k: &mut Keyboard, p: &Places, act: impl FnOnce(&mut Keyboard)) -> Spent {
    for b in 0..4 * (1 + 2 * COSTS) { k.m.soc.write8(p.cost + b, 0); }
    let (late, starved) = (k.word(p.sound + 4), k.starved());
    act(k);
    let us = |ticks: u32| ticks as f64 / 24.0;
    Spent { hands: us(k.word(p.cost + 4 + 4 * HANDS)), whole: us(k.word(p.cost + 4 + 4 * WHOLE)), late: k.word(p.sound + 4) - late, starved: k.starved() - starved }
}

fn presses(k: &mut Keyboard, cache: Cache, action: Action, ms: u64) {
    if cache != Cache::Warm { cold(k); }
    k.act(action);
    for _ in 0..ms { if cache == Cache::ColdAllAlong { cold(k); } k.wait(1); }
}

fn told(what: &str, all: &[Spent]) {
    let most = |f: fn(&Spent) -> f64| all.iter().map(f).fold(0.0, f64::max);
    println!("  {what}: hands and moves {:.1} us at most in one block, the whole block {:.1} us of 725.6, late {}, starved {}", most(|s| s.hands), most(|s| s.whole), all.iter().map(|s| s.late).sum::<u32>(), all.iter().map(|s| s.starved).sum::<u64>());
}

fn clear_all(k: &mut Keyboard) {
    k.button(GLOBE, true);
    k.wait(400);
    k.key(11, true);
    k.wait(1500);
    k.key(11, false);
    k.button(GLOBE, false);
    k.wait(500);
}

fn main() {
    let a: Vec<String> = std::env::args().collect();
    let package = std::fs::read(&a[1]).expect("package");
    let place = |name: &str| symbol(&a[2], name).unwrap_or_else(|| panic!("{name}"));
    let offsets = std::fs::read_to_string(format!("{}/offsets.txt", a[2])).expect("offsets");
    let offset = |name: &str| offsets.lines().find_map(|l| l.strip_prefix(name)?.strip_prefix(' ')?.trim().parse::<u32>().ok()).unwrap_or_else(|| panic!("{name}"));
    let instrument = place("instrument");
    let p = Places { cost: place("instrument_cost"), sound: place("smk_sound"), lines: instrument + offset("lines"), line: offset("line"), state: offset("state"), key: offset("key"), taking: offset("slide") + 1, own_from: offset("own_from"), own_room: offset("own_room"), loops: instrument + offset("loops"), a_loop: offset("loop"), playing: offset("playing"), stopped: instrument + offset("stopped") };
    let mut k = Keyboard::on(&package, "plays", &format!("{}/plays", a[2]), true, None);
    assert!(k.m.soc.xip_cache.is_some(), "the chip model runs without the cost of its cache");
    let mut valid = true;
    let mut bad = false;
    k.wait(2500);
    for pad in 0..16u8 {
        k.pad(pad, 3000);
        k.pad(pad, 0);
        for step in 0..3u8 { k.key(24 + (pad + step) % 8, true); k.key(24 + (pad + step) % 8, false); }
    }
    k.pad(15, 3000);
    k.pad(15, 0);
    k.wait(1000);
    k.button(SEQ, true);
    k.wait(400);
    for pad in 0..16u8 {
        k.pad(pad, 3000);
        k.pad(pad, 0);
        for knob in 2..8u8 { for clicks in [9, -14, 11] { k.knob(knob, clicks); } }
    }
    k.button(SEQ, false);
    k.wait(1500);
    let kinds = |on: &[(u32, bool)]| {
        let mut kinds = std::collections::BTreeMap::new();
        for (key, _) in on.iter().filter(|(key, _)| *key >= p.own_from && *key < p.own_from + 16 * p.own_room) { *kinds.entry((key - p.own_from) % p.own_room).or_insert(0) += 1; }
        kinds
    };
    let on = on_lines(&mut k, &p);
    println!("{} loops, {} moves on, loops with a move by own value {:?}", loops(&mut k, &p), on.len(), kinds(&on));
    valid &= loops(&mut k, &p) == 16 && kinds(&on).values().filter(|&&n| n == 16).count() == 6;
    let runs = over(&mut k, &p, |k| k.wait(1000));
    told("they run, nobody touches", std::slice::from_ref(&runs));
    for held in [false, true] {
        if held { for key in 24..37u8 { k.key(key, true); } }
        for (cache, name) in WAYS {
            let mut spent = vec![];
            for n in 0..PLAYS {
                k.wait(200 + 37 * n);
                k.tap(PLAY);
                valid &= stands(&mut k, &p);
                k.wait(100 + 53 * n);
                spent.push(over(&mut k, &p, |k| presses(k, cache, Action::Key { id: fm1_soc::smk::BTN0 + PLAY, down: true }, 70)));
                k.button(PLAY, false);
                valid &= !stands(&mut k, &p);
            }
            told(&format!("PLAY, {name}{}", if held { ", 13 keys held" } else { "" }), &spent);
            bad |= cache != Cache::ColdAllAlong && spent.iter().any(|s| s.late != 0 || s.starved != 0);
        }
        if held { for key in 24..37u8 { k.key(key, false); } }
    }
    let left = on_lines(&mut k, &p).len();
    println!("{left} moves on after {} times PLAY", 6 * PLAYS);
    valid &= left == LINES as usize;
    for (n, (cache, name)) in WAYS.into_iter().enumerate() {
        clear_all(&mut k);
        k.pad(0, 3000);
        k.pad(0, 0);
        for drum in 0..12u8 {
            k.act(Action::Key { id: drum, down: true });
            k.wait(60);
            for knob in 3..8u8 { k.knob(knob, if knob % 2 == 0 { 24 } else { -24 }); }
            for fader in 2..4u8 { k.fader(fader, if drum % 2 == 0 { 900 } else { 100 }); }
            k.key(drum, false);
        }
        k.wait(170 + 310 * n as u64);
        let taking = on_lines(&mut k, &p).iter().filter(|(_, taking)| *taking).count();
        let ends = over(&mut k, &p, |k| { presses(k, cache, Action::Adc { ch: 0, value: 3000 }, 70); presses(k, cache, Action::Adc { ch: 0, value: 0 }, 1500); });
        let after = on_lines(&mut k, &p);
        println!("a take with {taking} moves on it; after its end {} loops, {} moves on, {} still in a take", loops(&mut k, &p), after.len(), after.iter().filter(|(_, taking)| *taking).count());
        valid &= taking > 60 && loops(&mut k, &p) == 1 && after.len() >= taking && after.iter().all(|(_, taking)| !taking);
        told(&format!("the take ends, {name}"), std::slice::from_ref(&ends));
        bad |= cache != Cache::ColdAllAlong && (ends.late != 0 || ends.starved != 0);
    }
    let choked = over(&mut k, &p, |k| for _ in 0..40_000 { cold(k); k.m.run(20).expect("the firmware halted"); });
    told("RED the cache is emptied all the time", std::slice::from_ref(&choked));
    if choked.whole <= 1.2 * runs.whole { println!("NOT PROVEN: an empty cache costs nothing here"); valid = false; }
    if !valid { println!("NOT the case that was asked for"); std::process::exit(2); }
    std::process::exit(bad as i32);
}

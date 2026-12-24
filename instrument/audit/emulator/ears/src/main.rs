use fm1_soc::Action;
use smk37_live::hear::{Around, Sound, RATE};
use smk37_live::keyboard::{Keyboard, Setup, FADER_BANK, PATCH};
use smk37_live::wav;

const HARD_US: u32 = 8000;
const TAP_MS: u64 = 60;
const UPPER: u8 = 12;
const HELD: [u8; 5] = [5, 8, 13, 20, 25];
const WINDOW_MS: f32 = 2000.0;
const LONG_WINDOW_MS: f32 = 2600.0;
const PLACES: [f32; 4] = [0.0, 500.0, 1000.0, 1500.0];
const NEAR_MS: f32 = 14.0;
const HEARD_MS: u64 = 8000;
const HELD_APART_MS: u64 = 1000;
const DIALS_AT: u32 = 6 * 32;
const DIAL: u32 = 26;

struct Player { k: Keyboard, shown: u32, seen: Vec<Seen>, marks: Vec<(usize, String)>, places: Places }

#[derive(Clone)]
struct Places { instrument: u32, rig: u32, at: std::collections::HashMap<String, u32> }

impl Places {
    fn of(folder: &str, symbols: &str) -> Places {
        let symbol = |name: &str| symbols.lines().find(|l| l.split_whitespace().last() == Some(name)).and_then(|l| u32::from_str_radix(l.split_whitespace().next()?, 16).ok()).unwrap_or_else(|| panic!("no symbol {name}"));
        let at = std::fs::read_to_string(format!("{folder}/places.txt")).expect("places").lines().filter_map(|l| { let (name, value) = l.split_once(' ')?; Some((name.to_string(), value.parse().ok()?)) }).collect();
        Places { instrument: symbol("instrument"), rig: symbol("rig"), at }
    }
    fn get(&self, name: &str) -> u32 { *self.at.get(name).unwrap_or_else(|| panic!("no place {name}")) }
}

struct Seen { frame: usize, loop_state: u8, loop_note: Option<u32>, struck: bool, loud: f32, velocity: f32, level: f32, duck: f32, healed: u32, missed: u64 }

#[derive(Clone, Copy, Default)]
struct Steps { bass: bool, patches: u32, first_dial: bool, second_dial: bool, held: usize, dry: bool, apart: bool }

const WHOLE_CASE: Steps = Steps { bass: true, patches: 3, first_dial: true, second_dial: true, held: 5, dry: true, apart: false };

impl Player {
    fn new(package: &[u8], shown: u32, strict: bool, places: &Places) -> Player { let mut p = Player { k: Keyboard::on(package, None, Setup::strict(strict)).expect("it starts"), shown, seen: vec![], marks: vec![], places: places.clone() }; p.k.wait(2000); p }
    fn mark(&mut self, what: &str) { let at = self.k.m.soc.periph.audio.len() / 2; self.marks.push((at, what.to_string())); }
    fn float(&mut self, at: u32) -> f32 { f32::from_bits(self.k.word(at)) }
    fn wait(&mut self, ms: u64) {
        for _ in 0..ms {
            self.k.wait(1);
            let p = self.places.clone();
            let (loops, voice) = (p.instrument + p.get("loops"), p.rig + p.get("kick"));
            let loop_state = self.k.word(loops + p.get("state")) as u8;
            let soundings = (self.k.word(loops + p.get("soundings")) as u8).min(48) as u32;
            let loop_note = (0..soundings).find_map(|i| {
                let at = loops + p.get("sounding") + i * p.get("sounding_size");
                let (off, rest) = (self.k.word(at), self.k.word(at + 4));
                (rest & 0xFF == 4 && rest >> 16 & 0xFF == 0).then_some(off)
            });
            let struck = self.k.word(voice + p.get("sounds")) as u8 != 0;
            let (loud, velocity) = (self.float(voice + p.get("loud")), self.float(voice + p.get("velocity")));
            let (level, duck) = (self.float(p.rig + p.get("level")), self.float(p.rig + p.get("duck")));
            let healed = self.k.word(p.rig + p.get("healed"));
            let (frame, missed) = (self.k.m.soc.periph.audio.len() / 2, self.k.starved());
            self.seen.push(Seen { frame, loop_state, loop_note, struck, loud, velocity, level, duck, healed, missed });
        }
    }
    fn key(&mut self, id: u8, down: bool) { if down { self.k.act(Action::Vel { us: HARD_US }); } self.k.act(Action::Key { id, down }); }
    fn tap_key(&mut self, id: u8, ms: u64) { self.key(id, true); self.wait(ms); self.key(id, false); }
    fn tap_pad(&mut self, pad: u8) { self.k.act(Action::Adc { ch: pad, value: 800 }); self.wait(TAP_MS); self.k.act(Action::Adc { ch: pad, value: 0 }); }
    fn dial(&mut self, knob: u32, target: i32) {
        for _ in 0..400 {
            let at = self.shown + DIALS_AT + knob * DIAL + 24;
            let away = target * 10 - (self.k.word(at) as u16 as i16) as i32;
            if away.abs() <= 10 { return; }
            self.k.act(Action::Enc { enc: knob as u8, clicks: away.signum() });
            self.wait(if away.abs() > 80 { 25 } else { 100 });
        }
        println!("  knob {knob} did not reach {target}");
    }
    fn dry(&mut self) {
        self.k.button(FADER_BANK, true);
        self.wait(400);
        self.tap_key(0, TAP_MS);
        self.wait(40);
        self.dial(2, 0);
        self.k.button(FADER_BANK, false);
        self.wait(700);
    }
    fn take(&mut self, pad: u8, key: u8, held: u64, rest: u64, then_muted: bool) {
        self.tap_pad(pad);
        self.wait(440 - 250 * pad as u64);
        for _ in 0..4 { self.tap_key(key, held); self.wait(rest); }
        self.tap_pad(pad);
        self.wait(200);
        if then_muted { self.tap_pad(pad); } else { self.wait(TAP_MS); }
        self.wait(240 - TAP_MS);
    }
    fn bass_only(package: &[u8], shown: u32, places: &Places) -> Take {
        let mut p = Player::new(package, shown, true, places);
        p.take(1, UPPER, 200, 300, false);
        for _ in 0..3 { p.k.button(PATCH, true); p.wait(TAP_MS); p.k.button(PATCH, false); p.wait(40); }
        p.dial(0, 60);
        p.dial(1, 60);
        for key in HELD { p.key(UPPER + key - 1, true); }
        p.wait(4000);
        let tail = p.k.m.soc.periph.audio.len() & !1;
        p.wait(HEARD_MS);
        Take { audio: p.k.m.soc.periph.audio.clone(), tail, seen: p.seen, marks: p.marks, pads: p.k.pads()[..2].to_vec() }
    }
    fn scene(package: &[u8], shown: u32, places: &Places, steps: Steps, kicks: bool, strict: bool) -> Take {
        let mut p = Player::new(package, shown, strict, places);
        if steps.dry { p.mark("drum L1 dry"); p.dry(); }
        p.mark("the beat is played");
        p.take(0, 0, TAP_MS, 440, !kicks);
        p.mark("the beat loops");
        if steps.bass { p.mark("the bass is played"); p.take(1, UPPER, 200, 300, false); }
        for n in 0..steps.patches { p.mark(&format!("PATCH {}", n + 1)); p.k.button(PATCH, true); p.wait(TAP_MS); p.k.button(PATCH, false); p.wait(40); }
        if steps.first_dial { p.mark("K1 to 60"); p.dial(0, 60); }
        if steps.second_dial { p.mark("K2 to 60"); p.dial(1, 60); }
        for key in HELD.iter().take(steps.held) { p.mark(&format!("U{key} held")); p.key(UPPER + key - 1, true); if steps.apart { p.wait(HELD_APART_MS); } }
        p.mark("nothing more is done");
        p.wait(4000);
        let tail = p.k.m.soc.periph.audio.len() & !1;
        p.wait(HEARD_MS);
        Take { audio: p.k.m.soc.periph.audio.clone(), tail, seen: p.seen, marks: p.marks, pads: p.k.pads()[..2].to_vec() }
    }
}

struct Take { audio: Vec<i16>, tail: usize, seen: Vec<Seen>, marks: Vec<(usize, String)>, pads: Vec<u32> }

fn added(with: &[i16], without: &[i16]) -> f32 {
    let n = with.len().min(without.len());
    let apart: Vec<i16> = with[..n].iter().zip(&without[..n]).map(|(a, b)| a.saturating_sub(*b)).collect();
    low(&apart).into_iter().fold(0.0, f32::max)
}

fn by_half_seconds(with: &Take, without: &Take) {
    let step = (RATE / 2.0) as usize;
    let end = with.audio.len().min(without.audio.len()) / 2;
    println!("  each half second: loop state, new kicks from the loop, times the voice starts, its loudest, velocity, level of the drums, lowest duck, repairs, blocks missed, what the kick loop adds below 150 Hz");
    let mut from = 0;
    let mut marks = with.marks.iter().peekable();
    while from + step <= end {
        while let Some((at, what)) = marks.next_if(|m| m.0 < from + step) { println!("    at {:.0} ms: {what}", *at as f32 * 1000.0 / RATE); }
        let seen: Vec<&Seen> = with.seen.iter().filter(|s| (from..from + step).contains(&s.frame)).collect();
        if let (Some(first), Some(last)) = (seen.first(), seen.last()) {
            let notes = seen.windows(2).filter(|w| w[1].loop_note.is_some() && w[1].loop_note != w[0].loop_note).count();
            let starts = seen.windows(2).filter(|w| w[1].struck && (!w[0].struck || w[1].loud > w[0].loud + 0.2)).count();
            let most = |f: &dyn Fn(&Seen) -> f32| seen.iter().map(|s| f(s)).fold(f32::MIN, f32::max);
            println!("    {:6.0} ms: state {}, notes {notes}, starts {starts}, loudest {:.3}, velocity {:.2}, level {:.2}, duck {:.2}, repairs {}, missed {}, adds {:.0}", from as f32 * 1000.0 / RATE, last.loop_state, most(&|s| s.loud), most(&|s| s.velocity), last.level, -most(&|s| -s.duck), last.healed - first.healed, last.missed - first.missed,
                added(&with.audio[2 * from..2 * (from + step)], &without.audio[2 * from..2 * (from + step)]));
        }
        from += step;
    }
}

fn shortest_steps(package: &[u8], shown: u32, places: &Places) {
    let beat = Steps { dry: true, ..Steps::default() };
    let tried: [(&str, Steps); 13] = [
        ("beat alone", beat), ("beat, drum not made dry", Steps { dry: false, ..beat }), ("beat, bass", Steps { bass: true, ..beat }),
        ("beat, PATCH three times", Steps { patches: 3, ..beat }), ("beat, K1", Steps { first_dial: true, ..beat }), ("beat, K2", Steps { second_dial: true, ..beat }),
        ("beat, five keys held", Steps { held: 5, ..beat }), ("beat, PATCH three times, five keys held", Steps { patches: 3, held: 5, ..beat }),
        ("beat, bass, PATCH three times, five keys held", Steps { bass: true, patches: 3, held: 5, ..beat }), ("all but K1", Steps { first_dial: false, ..WHOLE_CASE }),
        ("all but K2", Steps { second_dial: false, ..WHOLE_CASE }), ("all with one key held", Steps { held: 1, ..WHOLE_CASE }),
        ("all, the keys one second apart", Steps { apart: true, ..WHOLE_CASE }),
    ];
    println!("  what the kick loop adds below 150 Hz in each of the last eight half seconds:");
    for some in tried.chunks(2) {
        std::thread::scope(|scope| {
            let all: Vec<_> = some.iter().map(|&(name, steps)| {
                let [with, without] = [true, false].map(|kicks| scope.spawn(move || Player::scene(package, shown, places, steps, kicks, true)));
                (name, with, without)
            }).collect();
            for (name, with, without) in all {
                let (with, without) = (with.join().expect("a take"), without.join().expect("a take"));
                let (one, two, half) = (&with.audio[with.tail..], &without.audio[without.tail..], ms_at(500.0));
                let adds: Vec<f32> = one.chunks_exact(half).zip(two.chunks_exact(half)).rev().take(8).map(|(a, b)| added(a, b).round()).collect();
                println!("    {name}: {adds:?}");
            }
        });
    }
}

fn ms_at(ms: f32) -> usize { 2 * (ms * RATE / 1000.0) as usize }

fn low(sound: &[i16]) -> Vec<f32> {
    let (near, far) = (1.0 - (-std::f32::consts::TAU * 150.0 / RATE).exp(), 1.0 - (-std::f32::consts::TAU * 45.0 / RATE).exp());
    let (mut one, mut two) = (0.0, 0.0);
    let steps: Vec<f32> = sound.chunks_exact(2).map(|s| { let x = (s[0] as f32 + s[1] as f32) / 2.0; one += near * (x - one); two += far * (one - two); (one - two).abs() }).collect();
    steps.chunks((RATE * 0.005) as usize).map(|c| c.iter().cloned().fold(0.0, f32::max)).collect()
}

fn struck_in(with: &[i16], without: &[i16]) -> Vec<f32> {
    let apart: Vec<i16> = with.iter().zip(without).map(|(a, b)| a.saturating_sub(*b)).collect();
    let levels = low(&apart);
    let most = levels.iter().cloned().fold(0.0, f32::max);
    let mut found: Vec<f32> = vec![];
    for i in 4..levels.len() {
        let at = i as f32 * 5.0;
        if levels[i] > 0.4 * most && levels[i - 4] < 0.5 * levels[i] && found.last().is_none_or(|l| at - l > 200.0) { found.push(at); }
    }
    println!("  what the kick loop adds, loudest {most:.0}, rises at {found:.0?} ms");
    found
}

fn old_rule(found: &[f32]) -> bool {
    found.iter().any(|zero| PLACES.iter().all(|p| found.iter().any(|f| { let off = (f - zero - p).rem_euclid(WINDOW_MS); off < NEAR_MS || off > WINDOW_MS - NEAR_MS })))
}

fn near(list: &[f32], at: f32, within: f32) -> Option<f32> { list.iter().cloned().filter(|f| (f - at).abs() <= within).min_by(|a, b| (a - at).abs().total_cmp(&(b - at).abs())) }

fn bass_heard_as_a_kick(package: &[u8], shown: u32, places: &Places, kick: &Sound, alone: &[i16], folder: &str) {
    let none = Player::bass_only(package, shown, places);
    let bass = &none.audio[none.tail..];
    let heard = Sound::stereo(bass).onsets_like(kick);
    println!("  the case without its beat, no kick was ever played: the ear hears kicks at {heard:.0?} ms");
    for at in heard {
        for margin in [300.0, 450.0, 600.0, 900.0] {
            if at < margin || ms_at(at + margin) > bass.len() { continue; }
            let piece = &bass[ms_at(at - margin)..ms_at(at + margin)];
            if near(&Sound::stereo(piece).onsets_like(kick), margin, 45.0).is_none() { continue; }
            std::fs::create_dir_all(format!("{folder}/piece")).expect("a folder");
            std::fs::write(format!("{folder}/piece/bass-heard-as-a-kick.wav"), wav::file(piece, 2, 44118)).expect("a file");
            std::fs::write(format!("{folder}/piece/kick-alone.wav"), wav::file(alone, 2, 44118)).expect("a file");
            println!("  cut out: {margin:.0} ms on both sides of {at:.0} ms, heard as a kick where only the bass plays");
            return;
        }
    }
}

fn main() {
    let a: Vec<String> = std::env::args().collect();
    let (package, folder) = (std::fs::read(format!("{}/package.fwsc", a[1])).expect("package"), &a[1]);
    let symbols = std::fs::read_to_string(format!("{folder}/symbols.txt")).expect("symbols");
    let shown = symbols.lines().find(|l| l.split_whitespace().last() == Some("shown")).and_then(|l| u32::from_str_radix(l.split_whitespace().next()?, 16).ok()).expect("shown");
    let places = Places::of(folder, &symbols);
    let mut p = Player::new(&package, shown, false, &places);
    p.wait(900);
    let from = p.k.m.soc.periph.audio.len() & !1;
    p.tap_key(0, TAP_MS);
    p.wait(500 - TAP_MS);
    let alone = p.k.m.soc.periph.audio[from..].to_vec();
    let kick = Sound::after(&p.k.m.soc.periph.audio[..from], &alone);
    println!("  the kick alone: strikes {:.0?}, like itself {:.0?}", kick.onsets(), kick.onsets_like(&kick));
    let (whole, muted) = std::thread::scope(|scope| {
        let [one, two] = [true, false].map(|kicks| { let (package, places) = (&package, &places); scope.spawn(move || Player::scene(package, shown, places, WHOLE_CASE, kicks, true)) });
        (one.join().expect("a take"), two.join().expect("a take"))
    });
    println!("  pads 1 and 2 at the end: {:x?}, with the kick loop muted {:x?}", whole.pads, muted.pads);
    by_half_seconds(&whole, &muted);
    let (with, without) = (whole.audio[whole.tail..].to_vec(), muted.audio[muted.tail..].to_vec());
    bass_heard_as_a_kick(&package, shown, &places, &kick, &alone, folder);
    let there = added(&with, &without);
    println!("  over the last eight seconds the kick loop adds at most {there:.0}, the kick alone reaches {:.0}", low(&alone).into_iter().fold(0.0, f32::max));
    shortest_steps(&package, shown, &places);
    let truth = struck_in(&with, &without);
    let (seconds, end) = (with.len() as f32 / 2.0 / RATE, with.len());
    println!("  {seconds:.2} s recorded");
    println!("  without the kick loop the ear still hears kicks at {:.0?}", Sound::stereo(&without).onsets_like(&kick));
    for (name, length) in [("a round of 2000 ms", WINDOW_MS), ("2600 ms, no whole round", LONG_WINDOW_MS)] {
        let (mut old_wrong, mut new_wrong, mut kicks, mut old_missed, mut new_missed, mut no_strike) = (0, 0, 0, 0, 0, 0);
        let mut told = 0;
        let starts: Vec<f32> = (0..).map(|i| 250.0 + 25.0 * i as f32).take_while(|s| ms_at(s + length + 250.0) < end).collect();
        for &start in &starts {
            let (from, to) = (ms_at(start), ms_at(start + length));
            let plain = Sound::after(&with[..from], &with[from..to]);
            let around = Around::new(&with[..from], &with[from..to], &with[to..], true, true);
            let (old, new, any) = (plain.onsets_like(&kick), around.strikes_like(&kick), around.strikes());
            let old_right = old_rule(&old);
            let new_right = if around.goes_round(WINDOW_MS) { around.in_places(&new, &around.inside(&new), &PLACES, around.length(), NEAR_MS) } else if old_rule(&around.inside(&new)) { Ok(()) } else { Err("not in its places".into()) };
            old_wrong += !old_right as u32;
            new_wrong += new_right.is_err() as u32;
            for at in truth.iter().map(|t| t - start).filter(|t| (60.0..length - 200.0).contains(t)) {
                kicks += 1;
                old_missed += near(&old, at, 45.0).is_none() as u32;
                let missed = near(&new, at, 45.0).is_none();
                new_missed += missed as u32;
                no_strike += (missed && near(&any, at, 45.0).is_none()) as u32;
            }
            if (!old_right || new_right.is_err()) && told < 12 { told += 1; println!("    from {start:.0} ms: before c84f6dc {old_right} {old:.0?}; now {new_right:?} {new:.0?}; every strike {any:.0?}; kicks are at {:.0?}", truth.iter().map(|t| t - start).filter(|t| (0.0..length).contains(t)).collect::<Vec<_>>()); }
        }
        println!("  {name}, {} windows: the judge before c84f6dc is wrong in {old_wrong}, the new one in {new_wrong}; of {kicks} kicks away from the edges {old_missed} and {new_missed} are not heard, {no_strike} of these without any strike heard", starts.len());
    }
    for at in truth.iter().cloned() {
        for margin in [300.0, 450.0, 600.0, 750.0, 900.0, 1100.0] {
            if at < margin || ms_at(at + margin) > end { continue; }
            let piece = &with[ms_at(at - margin)..ms_at(at + margin)];
            let sound = Sound::stereo(piece);
            let (like, any) = (sound.onsets_like(&kick), sound.onsets());
            if near(&like, margin, 45.0).is_some() { continue; }
            std::fs::create_dir_all(format!("{folder}/piece")).expect("a folder");
            std::fs::write(format!("{folder}/piece/missed-kick.wav"), wav::file(piece, 2, 44118)).expect("a file");
            std::fs::write(format!("{folder}/piece/kick-alone.wav"), wav::file(&alone, 2, 44118)).expect("a file");
            println!("  cut out: {margin:.0} ms on both sides of the kick at {at:.0} ms; heard like a kick {like:.0?}, strikes {any:.0?}, the kick is at {margin:.0}");
            return;
        }
    }
    println!("  no single kick is missed in a piece of its own");
}

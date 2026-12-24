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
const DIALS_AT: u32 = 6 * 32;
const DIAL: u32 = 26;

struct Player { k: Keyboard, shown: u32 }

impl Player {
    fn new(package: &[u8], shown: u32, strict: bool) -> Player { let mut p = Player { k: Keyboard::on(package, None, Setup::strict(strict)).expect("it starts"), shown }; p.k.wait(2000); p }
    fn key(&mut self, id: u8, down: bool) { if down { self.k.act(Action::Vel { us: HARD_US }); } self.k.act(Action::Key { id, down }); }
    fn tap_key(&mut self, id: u8, ms: u64) { self.key(id, true); self.k.wait(ms); self.key(id, false); }
    fn tap_pad(&mut self, pad: u8) { self.k.act(Action::Adc { ch: pad, value: 800 }); self.k.wait(TAP_MS); self.k.act(Action::Adc { ch: pad, value: 0 }); }
    fn dial(&mut self, knob: u32, target: i32) {
        for _ in 0..400 {
            let at = self.shown + DIALS_AT + knob * DIAL + 24;
            let away = target * 10 - (self.k.word(at) as u16 as i16) as i32;
            if away.abs() <= 10 { return; }
            self.k.act(Action::Enc { enc: knob as u8, clicks: away.signum() });
            self.k.wait(if away.abs() > 80 { 25 } else { 100 });
        }
        println!("  knob {knob} did not reach {target}");
    }
    fn dry(&mut self) {
        self.k.button(FADER_BANK, true);
        self.k.wait(400);
        self.tap_key(0, TAP_MS);
        self.k.wait(40);
        self.dial(2, 0);
        self.k.button(FADER_BANK, false);
        self.k.wait(700);
    }
    fn take(&mut self, pad: u8, key: u8, held: u64, rest: u64) {
        self.tap_pad(pad);
        self.k.wait(440 - 250 * pad as u64);
        for _ in 0..4 { self.tap_key(key, held); self.k.wait(rest); }
        self.tap_pad(pad);
        self.k.wait(440);
    }
    fn scene(package: &[u8], shown: u32, kicks: bool) -> Vec<i16> {
        let mut p = Player::new(package, shown, true);
        p.k.wait(400);
        p.dry();
        p.take(0, 0, TAP_MS, 440);
        p.take(1, UPPER, 200, 300);
        for _ in 0..3 { p.k.button(PATCH, true); p.k.wait(TAP_MS); p.k.button(PATCH, false); p.k.wait(40); }
        p.dial(0, 60);
        p.dial(1, 60);
        for key in HELD { p.key(UPPER + key - 1, true); }
        p.k.wait(1000);
        if !kicks { p.tap_pad(0); } else { p.k.wait(TAP_MS); }
        p.k.wait(3000);
        let from = p.k.m.soc.periph.audio.len() & !1;
        p.k.wait(HEARD_MS);
        println!("  {}: pads {:?}, {} blocks missed", if kicks { "with kicks" } else { "kick loop muted" }, p.k.pads(), p.k.starved());
        p.k.m.soc.periph.audio[from..].to_vec()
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

fn main() {
    let a: Vec<String> = std::env::args().collect();
    let (package, folder) = (std::fs::read(format!("{}/package.fwsc", a[1])).expect("package"), &a[1]);
    let symbols = std::fs::read_to_string(format!("{folder}/symbols.txt")).expect("symbols");
    let shown = symbols.lines().find(|l| l.split_whitespace().last() == Some("shown")).and_then(|l| u32::from_str_radix(l.split_whitespace().next()?, 16).ok()).expect("shown");
    let mut p = Player::new(&package, shown, false);
    p.k.wait(900);
    let from = p.k.m.soc.periph.audio.len() & !1;
    p.tap_key(0, TAP_MS);
    p.k.wait(500 - TAP_MS);
    let alone = p.k.m.soc.periph.audio[from..].to_vec();
    let kick = Sound::after(&p.k.m.soc.periph.audio[..from], &alone);
    println!("  the kick alone: strikes {:.0?}, like itself {:.0?}", kick.onsets(), kick.onsets_like(&kick));
    let with = Player::scene(&package, shown, true);
    let without = Player::scene(&package, shown, false);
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

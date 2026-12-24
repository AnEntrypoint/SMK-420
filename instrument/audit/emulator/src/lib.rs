use fm1_core::Bus;
use fm1_soc::{smk, Action};
use smk37::keyboard::Keyboard;

pub struct Dice(pub u64);
impl Dice {
    pub fn roll(&mut self, sides: u64) -> u64 {
        self.0 = self.0.wrapping_mul(0x5851_F42D_4C95_7F2D).wrapping_add(0x1405_7B7E_F767_814F);
        (self.0 >> 33) % sides
    }
}

#[derive(Clone)]
pub struct Listed { pub at: u32, pub length: u32, pub section: String, pub name: String, pub code: bool }

pub fn symbols(folder: &str) -> Vec<Listed> {
    let text = std::fs::read_to_string(format!("{folder}/symbols.txt")).expect("symbols.txt");
    let mut all: Vec<Listed> = text.lines().filter_map(|l| {
        let (left, right) = l.split_once('\t')?;
        let at = u32::from_str_radix(left.get(..8)?, 16).ok()?;
        let section = left.split_whitespace().last()?.to_string();
        let mut words = right.split_whitespace();
        let length = u32::from_str_radix(words.next()?, 16).ok()?;
        let name = words.last()?.to_string();
        let flags = left.get(8..17)?;
        Some(Listed { at, length, section, name, code: flags.contains('F') })
    }).collect();
    all.sort_by_key(|s| (s.at, s.length));
    all
}

pub fn at_of(all: &[Listed], name: &str) -> Option<u32> { all.iter().find(|s| s.name == name).map(|s| s.at) }

pub fn within<'a>(all: &'a [Listed], at: u32, code: bool) -> Option<&'a Listed> {
    all.iter().filter(|s| s.code == code && s.length > 0 && s.at <= at && at < s.at + s.length).last()
}

pub fn named(all: &[Listed], at: u32, code: bool) -> String {
    match within(all, at, code) {
        Some(s) => format!("{}+{:#x}", s.name, at - s.at),
        None => {
            let before = all.iter().filter(|s| s.length > 0 && s.at <= at && at - s.at < 0x10000).last();
            format!("{at:#010x}{}", before.map(|s| format!(" ({:#x} after the start of {}, {} long)", at - s.at, s.name, s.length)).unwrap_or_default())
        }
    }
}

pub fn byte(k: &mut Keyboard, at: u32) -> u8 { k.m.soc.read8(at) }
pub fn put(k: &mut Keyboard, at: u32, value: u32) { for i in 0..4 { k.m.soc.write8(at + i, (value >> (8 * i)) as u8); } }

pub fn random_playing(k: &mut Keyboard, dice: &mut Dice, ms: u64) { random_playing_with(k, dice, ms, &mut |k, ms| k.wait(ms), &mut |_, _| {}); }

pub fn random_playing_with(k: &mut Keyboard, dice: &mut Dice, ms: u64, pass: &mut dyn FnMut(&mut Keyboard, u64), tell: &mut dyn FnMut(u64, String)) {
    let until = k.microseconds() + ms * 1000;
    let mut held: Vec<(u8, u8)> = vec![];
    let mut keys: Vec<u8> = vec![];
    while k.microseconds() < until {
        match dice.roll(12) {
            0..=2 => {
                let channel = dice.roll(5) as u8;
                let note = if channel == 4 { 36 + dice.roll(12) as u8 } else { 24 + dice.roll(72) as u8 };
                let strength = 1 + dice.roll(127) as u8;
                k.send(&[0x90 | channel, note, strength]);
                tell(k.microseconds(), format!("note {note} on channel {channel} at {strength}"));
                held.push((channel, note));
            }
            3 | 4 => if let Some((channel, note)) = held.pop() { tell(k.microseconds(), format!("note {note} off channel {channel}")); k.send(&[0x80 | channel, note, 0]); },
            5 => { let c = [71, 74, 75, 91, 93, 1, 7, 64][dice.roll(8) as usize]; let (channel, value) = (dice.roll(5) as u8, dice.roll(128) as u8); k.send(&[0xB0 | channel, c, value]); tell(k.microseconds(), format!("control {c} to {value} on channel {channel}")); }
            6 | 7 => {
                let key = dice.roll(37) as u8;
                let down = !keys.contains(&key);
                if down { keys.push(key) } else { keys.retain(|&x| x != key) }
                k.act(Action::Vel { us: 2000 + dice.roll(60_000) as u32 });
                k.act(Action::Key { id: key, down });
                tell(k.microseconds(), format!("key {key} {}", if down { "down" } else { "up" }));
            }
            8 => { let clicks = dice.roll(17) as i32 - 8; let enc = dice.roll(8) as u8; k.act(Action::Enc { enc, clicks }); tell(k.microseconds(), format!("knob {enc} by {clicks}")); }
            9 => { let value = if dice.roll(2) == 0 { 0 } else { 100 + dice.roll(900) as u16 }; let ch = dice.roll(16) as u8; k.act(Action::Adc { ch, value }); tell(k.microseconds(), format!("pad {ch} at {value}")); }
            10 => { let (fader, value) = (dice.roll(4) as u8, dice.roll(1024) as u16); k.act(Action::Adc { ch: smk::ANALOG_FADER0 + fader, value }); tell(k.microseconds(), format!("fader {fader} at {value}")); }
            _ => { let id = smk::BTN0 + dice.roll(18) as u8; k.act(Action::Key { id, down: true }); tell(k.microseconds(), format!("button {}", id - smk::BTN0)); pass(k, 20); k.act(Action::Key { id, down: false }); }
        }
        pass(k, 5 + dice.roll(60));
    }
    for (channel, note) in held { k.send(&[0x80 | channel, note, 0]); }
    for key in keys { k.act(Action::Key { id: key, down: false }); }
    for pad in 0..16 { k.act(Action::Adc { ch: pad, value: 0 }); }
}

pub fn fingerprint(k: &Keyboard, from: usize) -> u64 {
    let sound = k.m.soc.periph.audio[from..].iter().fold(0xcbf2_9ce4_8422_2325u64, |h, &s| (h ^ s as u16 as u64).wrapping_mul(0x100_0000_01b3));
    k.pads().iter().fold(sound ^ k.screen(), |h, &p| (h ^ p as u64).wrapping_mul(0x100_0000_01b3))
}

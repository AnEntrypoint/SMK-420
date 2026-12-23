use fm1_core::Bus;
use fm1_soc::machine::{Machine, Options};
use fm1_soc::{smk, Action};
use std::path::PathBuf;

const CHIP: [u8; 3] = [0xB3, 0x60, 0x14];
pub const KNOB_BANK: u8 = 0;
pub const FADER_BANK: u8 = 1;
pub const BACK: u8 = 2;
pub const OUT: u8 = 3;
pub const OCTAVE_DOWN: u8 = 4;
pub const OCTAVE_UP: u8 = 5;
pub const ARP: u8 = 6;
pub const NOTE_REPEAT: u8 = 7;
pub const SCALE: u8 = 8;
pub const CHORD: u8 = 9;
pub const GLOBE: u8 = 10;
pub const BT: u8 = 11;
pub const PATCH: u8 = 12;
pub const PARA: u8 = 13;
pub const FX: u8 = 14;
pub const SEQ: u8 = 15;
pub const PLAY: u8 = 16;
pub const REC: u8 = 17;

pub struct Heard {
    pub at_us: u64,
    pub bytes: Vec<u8>,
}

pub struct Keyboard {
    pub m: Machine,
    pub heard: Vec<Heard>,
    pub pictures: PathBuf,
    pub label: String,
    sound_from: usize,
    guarded: Vec<(usize, Vec<u8>)>,
    pub touched: std::collections::BTreeSet<usize>,
    flash_seen: u32,
    flash_ops: u32,
    flash_was: Vec<u8>,
    pub writes: Vec<Write>,
    pub confirms: bool,
}

#[derive(Clone, Debug)]
pub struct Write {
    pub at_us: u64,
    pub sector: Option<usize>,
    pub operations: u32,
}

fn protocol(from: &[u8]) -> Vec<u8> {
    let mut out = vec![0xF0];
    let (mut held, mut bits) = (0u32, 0);
    for &byte in from {
        held |= (byte as u32) << bits;
        bits += 8;
        while bits >= 7 {
            out.push((held & 127) as u8);
            held >>= 7;
            bits -= 7;
        }
    }
    if bits > 0 { out.push((held & 127) as u8); }
    out.push(0xF7);
    out
}

fn unprotocol(from: &[u8]) -> Vec<u8> {
    let (mut held, mut bits, mut out) = (0u32, 0, vec![]);
    for &byte in &from[1..from.len() - 1] {
        held |= (byte as u32) << bits;
        bits += 7;
        if bits >= 8 {
            out.push(held as u8);
            held >>= 8;
            bits -= 8;
        }
    }
    out
}

fn updater_message(command: u8, body: &[u8]) -> Vec<u8> {
    let mut m = vec![0, 0x59, command, body.len() as u8, (body.len() >> 8) as u8, 0];
    m.extend(body);
    m.push(!body.iter().fold(0u8, |s, b| s.wrapping_add(*b)));
    protocol(&m)
}

pub fn options(strict: bool) -> Options {
    Options { jit: !strict, strict, lcd_timed: strict, sfc: true, ..Default::default() }
}

impl Keyboard {
    pub fn on(package: &[u8], label: &str, pictures: &str, strict: bool, flash: Option<&[u8]>) -> Keyboard {
        let mut m = Machine::from_package(package, None, &options(strict)).expect("package");
        m.soc.flash.jedec = CHIP;
        if let Some(image) = flash {
            m.soc.restore_flash(image);
        }
        m.soc.usb_plug();
        std::fs::create_dir_all(pictures).unwrap();
        let (flash_ops, flash_was) = (m.soc.flash.ops, m.soc.flash.mem.clone());
        Keyboard { m, heard: vec![], pictures: pictures.into(), label: label.into(), sound_from: 0, guarded: vec![], touched: Default::default(), flash_seen: 0, flash_ops, flash_was, writes: vec![], confirms: false }
    }

    pub fn loader(image: &[u8], flash: &[u8], label: &str) -> Keyboard {
        use fm1_core::Bus;
        const HOME: u32 = 0x01C0A800;
        let mut m = Machine::from_image(vec![0xFF; 1 << 20], HOME, &Options { user: false, ..options(false) });
        m.soc.set_board(fm1_soc::Board::Smk37);
        m.soc.flash.jedec = CHIP;
        m.soc.flash.load(flash);
        for (i, &b) in image.iter().enumerate() { m.soc.write8(HOME + i as u32, b); }
        m.soc.usb_plug();
        let (flash_ops, flash_was) = (m.soc.flash.ops, m.soc.flash.mem.clone());
        Keyboard { m, heard: vec![], pictures: ".".into(), label: label.into(), sound_from: 0, guarded: vec![], touched: Default::default(), flash_seen: 0, flash_ops, flash_was, writes: vec![], confirms: false }
    }

    pub fn guard(&mut self, from: usize, to: usize) {
        for at in (from..to).step_by(4096) {
            self.guarded.push((at, self.m.soc.flash.mem[at..at + 4096].to_vec()));
        }
    }

    pub fn flash(&self) -> Vec<u8> { self.m.soc.flash.mem.clone() }

    pub fn update_record(&mut self) -> Option<usize> {
        use fm1_core::Bus;
        let r: Vec<u8> = (0..76).map(|i| self.m.soc.read8(0x01C7FD88 + i)).collect();
        (r[6..8] == [0x41, 0x54] && r[0..2] != [0, 0]).then(|| u32::from_le_bytes(r[72..76].try_into().unwrap()) as usize)
    }

    pub fn asks_who(&mut self) -> Vec<String> {
        self.forget();
        self.send(&updater_message(0x11, &[]));
        self.wait(300);
        self.heard.iter().filter(|h| h.bytes[0] == 0xF0).map(|h| String::from_utf8_lossy(&unprotocol(&h.bytes)).replace(|c: char| !c.is_ascii_graphic(), "")).collect()
    }

    pub fn serve_update(&mut self, package: &[u8], seconds: u64) -> Result<usize, String> {
        self.serve_update_seen(package, seconds, &mut |_| {})
    }

    pub fn serve_update_seen(&mut self, package: &[u8], seconds: u64, seen: &mut dyn FnMut(&[u8])) -> Result<usize, String> {
        let mut revision = self.m.soc.flash.revision;
        self.wait(1500);
        self.forget();
        self.send(&updater_message(0x11, &[]));
        self.wait(300);
        let name: Vec<String> = self.heard.iter().filter(|h| h.bytes[0] == 0xF0).map(|h| String::from_utf8_lossy(&unprotocol(&h.bytes)).replace(|c: char| !c.is_ascii_graphic(), "")).collect();
        println!("  answers the updater with {name:?}");
        self.forget();
        self.send(&[0xF0, 0x22, 0x24, 0x35, 0x7F, 0xF7]);
        if self.confirms {
            self.wait(500);
            self.button(GLOBE, true);
            self.wait(1200);
            self.button(GLOBE, false);
        }
        let (mut reads, mut done) = (0, false);
        for _ in 0..seconds * 1000 {
            self.wait(1);
            if self.m.soc.flash.revision != revision {
                revision = self.m.soc.flash.revision;
                seen(&self.m.soc.flash.mem);
            }
            if let Some(at) = self.update_record() { return Ok(at); }
            for h in std::mem::take(&mut self.heard) {
                if h.bytes[0] != 0xF0 || h.bytes.len() < 12 { continue; }
                let d = unprotocol(&h.bytes);
                if d.len() < 14 || d[1] != 0x59 || d[2] != 0x30 { continue; }
                let at = u32::from_le_bytes(d[7..11].try_into().unwrap());
                let length = d[11] as usize | (d[12] as usize) << 8 | (d[13] as usize) << 16;
                let mut body = vec![0];
                body.extend(&d[7..14]);
                if at >= 0xE0000000 {
                    body.extend(b"success\0".iter().cycle().take(length));
                    done |= at == 0xF0000000;
                } else {
                    body.extend((0..length).map(|i| package.get(at as usize + i).copied().unwrap_or(0xFF)));
                }
                reads += 1;
                self.send(&updater_message(0x30, &body));
            }
            if done { self.wait(400); return Ok(0); }
        }
        Err(format!("no end after {reads} reads"))
    }

    pub fn microseconds(&self) -> u64 {
        (self.m.soc.periph.cycles as u128 * 1_000_000 / self.m.soc.periph.hz as u128) as u64
    }

    pub fn wait(&mut self, ms: u64) {
        let until = self.microseconds() + ms * 1000;
        while self.microseconds() < until {
            if let Err(why) = self.m.run(1000) {
                panic!("{}: the firmware halted: {why}", self.label);
            }
            let at_us = self.microseconds();
            if self.m.soc.flash.revision != self.flash_seen {
                self.flash_seen = self.m.soc.flash.revision;
                for (at, was) in &self.guarded {
                    if self.m.soc.flash.mem[*at..at + 4096] != was[..] { self.touched.insert(*at); }
                }
            }
            self.note_writes(at_us);
            self.m.soc.usb.events.clear();
            for bytes in self.m.soc.usb.midi_take() {
                self.heard.push(Heard { at_us, bytes });
            }
        }
    }

    fn note_writes(&mut self, at_us: u64) {
        let operations = self.m.soc.flash.ops.wrapping_sub(self.flash_ops);
        if operations == 0 { return; }
        self.flash_ops = self.m.soc.flash.ops;
        let changed: Vec<usize> = (0..self.flash_was.len()).step_by(4096).filter(|&at| self.m.soc.flash.mem[at..at + 4096] != self.flash_was[at..at + 4096]).collect();
        for &at in &changed { self.flash_was[at..at + 4096].copy_from_slice(&self.m.soc.flash.mem[at..at + 4096]); }
        if changed.is_empty() { self.writes.push(Write { at_us, sector: None, operations }); }
        for at in changed { self.writes.push(Write { at_us, sector: Some(at), operations }); }
    }

    pub fn act(&mut self, action: Action) -> u64 {
        self.m.soc.periph.apply(&action);
        self.microseconds()
    }

    pub fn button(&mut self, which: u8, down: bool) -> u64 {
        let at = self.act(Action::Key { id: smk::BTN0 + which, down });
        self.wait(70);
        at
    }
    pub fn tap(&mut self, which: u8) { self.button(which, true); self.button(which, false); }
    pub fn both(&mut self, a: u8, b: u8, ms: u64) {
        self.act(Action::Key { id: smk::BTN0 + a, down: true });
        self.act(Action::Key { id: smk::BTN0 + b, down: true });
        self.wait(ms);
        self.act(Action::Key { id: smk::BTN0 + a, down: false });
        self.act(Action::Key { id: smk::BTN0 + b, down: false });
        self.wait(200);
    }
    pub fn key(&mut self, which: u8, down: bool) -> u64 {
        self.act(Action::Vel { us: 8000 });
        let at = self.act(Action::Key { id: which, down });
        self.wait(60);
        at
    }
    pub fn pad(&mut self, which: u8, force: u16) -> u64 {
        let at = self.act(Action::Adc { ch: which, value: force });
        self.wait(60);
        at
    }
    pub fn fader(&mut self, which: u8, value: u16) {
        self.act(Action::Adc { ch: smk::ANALOG_FADER0 + which, value });
        self.wait(120);
    }
    pub fn analog(&mut self, which: u8, value: u16) {
        self.act(Action::Adc { ch: which, value });
        self.wait(150);
    }
    pub fn knob(&mut self, which: u8, clicks: i32) {
        self.act(Action::Enc { enc: which, clicks });
        self.wait(150);
    }
    pub fn send(&mut self, bytes: &[u8]) { self.m.soc.usb.midi_send(bytes); }

    pub fn forget(&mut self) {
        self.heard.clear();
        self.sound_from = self.m.soc.periph.audio.len();
    }
    pub fn loudest(&self) -> u32 {
        self.m.soc.periph.audio[self.sound_from..].iter().map(|s| s.unsigned_abs() as u32).max().unwrap_or(0)
    }
    pub fn sent(&self, bytes: &[u8]) -> usize { self.heard.iter().filter(|h| h.bytes.starts_with(bytes)).count() }
    pub fn first(&self, bytes: &[u8]) -> Option<u64> { self.heard.iter().find(|h| h.bytes.starts_with(bytes)).map(|h| h.at_us) }
    pub fn notes(&self) -> Vec<Vec<u8>> {
        self.heard.iter().filter(|h| h.bytes[0] >= 0x80 && h.bytes[0] < 0xF0).map(|h| h.bytes.clone()).collect()
    }
    pub fn pads(&self) -> [u32; 16] { self.m.soc.periph.smk.pads }
    pub fn lamp(&mut self, which: u8) -> f32 {
        self.m.soc.periph.smk.led_take();
        self.wait(60);
        self.m.soc.periph.smk.led_take()[which as usize]
    }
    pub fn screen(&self) -> u64 {
        self.m.soc.lcd.fb.iter().fold(0xcbf29ce484222325, |h, &p| (h ^ p as u64).wrapping_mul(0x100000001b3))
    }

    pub fn picture(&self, name: &str) {
        const PANEL: usize = 100;
        let (w, h) = (240usize, 240 + PANEL);
        let mut rgb = vec![24u8; w * h * 3];
        for (i, &px) in self.m.soc.lcd.fb.iter().enumerate() {
            let (r, g, b) = ((px >> 11 & 31) as u8, (px >> 5 & 63) as u8, (px & 31) as u8);
            rgb[i * 3..i * 3 + 3].copy_from_slice(&[r << 3 | r >> 2, g << 2 | g >> 4, b << 3 | b >> 2]);
        }
        for (pad, &colour) in self.pads().iter().enumerate() {
            let (row, column) = (if pad >= 8 { 0 } else { 1 }, pad % 8);
            for y in 0..36 {
                for x in 0..26 {
                    let at = ((240 + 10 + row * 44 + y) * w + 2 + column * 30 + x) * 3;
                    for part in 0..3 {
                        let level = (colour >> (16 - 8 * part) & 255) as f32 / 255.0;
                        rgb[at + part] = (level.powf(0.5) * 255.0) as u8;
                    }
                }
            }
        }
        let mut file = format!("P6\n{w} {h}\n255\n").into_bytes();
        file.extend(rgb);
        std::fs::write(self.pictures.join(format!("{}-{name}.ppm", self.label)), file).unwrap();
    }

    pub fn starved(&self) -> u64 { self.m.soc.refill.starved }
}

const EDITOR: [u8; 4] = [0xF0, 0x7D, 0x46, 0x4C];
const MODULES: u8 = 84;
const STATISTICS: u8 = 72;

fn seven(n: usize, parts: usize) -> Vec<u8> { (0..parts).map(|i| (n >> (7 * i) & 127) as u8).collect() }

fn packed(from: &[u8]) -> Vec<u8> {
    from.chunks(7).flat_map(|group| {
        let tops = group.iter().enumerate().fold(0, |tops, (i, b)| tops | (b >> 7) << i);
        std::iter::once(tops).chain(group.iter().map(|b| b & 127))
    }).collect()
}

pub fn module_files(bundle: &[u8]) -> Vec<(String, &[u8])> {
    let (mut at, mut out) = (0, vec![]);
    while at < bundle.len() {
        assert_eq!(&bundle[at..at + 4], b"MMD1", "not a module file at {at}");
        let length = u32::from_le_bytes(bundle[at + 8..at + 12].try_into().unwrap()) as usize;
        let file = &bundle[at..at + length];
        out.push((String::from_utf8_lossy(file[32..48].split(|b| *b == 0).next().unwrap()).into_owned(), file));
        at += length;
    }
    out
}

impl Keyboard {
    pub fn ask(&mut self, command: u8, args: &[u8], ms: u64) -> Option<Vec<u8>> {
        self.forget();
        let head = [&EDITOR[..], &[command]].concat();
        self.send(&[&head[..], args, &[0xF7]].concat());
        for _ in 0..ms / 5 {
            self.wait(5);
            if let Some(reply) = self.heard.iter().find(|h| h.bytes.starts_with(&head)) {
                return Some(reply.bytes[5..reply.bytes.len() - 1].to_vec());
            }
        }
        None
    }

    pub fn statistics(&mut self, reset: bool) -> Vec<u32> {
        let answer = self.ask(STATISTICS, &[32 | reset as u8], 200).unwrap_or_default();
        answer.get(1..).unwrap_or(&[]).chunks(5).map(|c| c.iter().enumerate().fold(0u32, |v, (i, &b)| v | (b as u32) << (7 * i))).collect()
    }
}

pub fn with_modules(package: &[u8], bundle: &[u8], pictures: &str) -> Vec<u8> {
    let mut k = Keyboard::on(package, "modules", pictures, false, None);
    k.wait(5000);
    for (slot, (name, file)) in module_files(bundle).into_iter().enumerate() {
        let slot = slot as u8;
        let begun = k.ask(MODULES, &[&[1, slot][..], &seven(file.len(), 5)].concat(), 10_000).expect("no answer");
        assert_eq!(begun[0], 0, "{name}: refused at the start");
        for (i, part) in file.chunks(256).enumerate() {
            let sent = k.ask(MODULES, &[&[2, slot][..], &seven(i * 256, 3), &packed(part)].concat(), 10_000).expect("no answer");
            assert_eq!(sent[0], 0, "{name}: refused at {}", i * 256);
        }
        let done = k.ask(MODULES, &[3, slot], 30_000).expect("no answer");
        println!("  module {name}: {} bytes, answer {done:?}", file.len());
    }
    k.wait(3000);
    k.flash()
}

pub fn symbol(folder: &str, name: &str) -> Option<u32> {
    let text = std::fs::read_to_string(format!("{folder}/symbols.txt")).ok()?;
    text.lines().map(|l| l.split_whitespace().collect::<Vec<_>>()).find(|w| w.last() == Some(&name)).and_then(|w| u32::from_str_radix(w[0], 16).ok())
}

impl Keyboard {
    pub fn word(&mut self, at: u32) -> u32 { (0..4).fold(0, |v, i| v | (self.m.soc.read8(at + i) as u32) << (8 * i)) }
}

use fm1_soc::machine::{Machine, Options};
use fm1_soc::{smk, Action};
use std::fmt::Write as _;
use std::fs;

const RATE: u32 = 44100;
const INSTRUCTIONS: u32 = 2000;

struct Step {
    at_us: u64,
    words: Vec<String>,
}

fn steps(path: &str) -> Vec<Step> {
    let mut all: Vec<Step> = fs::read_to_string(path)
        .expect("score")
        .lines()
        .filter(|l| !l.trim().is_empty())
        .map(|l| {
            let mut words: Vec<String> = l.split_whitespace().map(String::from).collect();
            Step { at_us: words.remove(0).parse().expect("time"), words }
        })
        .collect();
    all.sort_by_key(|s| s.at_us);
    all
}

fn hex(text: &str) -> Vec<u8> {
    (0..text.len()).step_by(2).map(|i| u8::from_str_radix(&text[i..i + 2], 16).expect("hex")).collect()
}

fn wav(path: &str, samples: &[i16], channels: u16, rate: u32) {
    let bytes = samples.len() as u32 * 2;
    let mut out = Vec::with_capacity(44 + bytes as usize);
    out.extend(b"RIFF");
    out.extend((36 + bytes).to_le_bytes());
    out.extend(b"WAVEfmt ");
    out.extend(16u32.to_le_bytes());
    out.extend(1u16.to_le_bytes());
    out.extend(channels.to_le_bytes());
    out.extend(rate.to_le_bytes());
    out.extend((rate * channels as u32 * 2).to_le_bytes());
    out.extend((channels * 2).to_le_bytes());
    out.extend(16u16.to_le_bytes());
    out.extend(b"data");
    out.extend(bytes.to_le_bytes());
    samples.iter().for_each(|s| out.extend(s.to_le_bytes()));
    fs::write(path, out).expect("wav");
}

fn picture(m: &Machine, path: &str) {
    let (w, h) = (240usize, 330usize);
    let mut rgb = vec![24u8; w * h * 3];
    for (i, &px) in m.soc.lcd.fb.iter().enumerate().take(w * 240) {
        let (r, g, b) = ((px >> 11 & 31) as u8, (px >> 5 & 63) as u8, (px & 31) as u8);
        rgb[i * 3..i * 3 + 3].copy_from_slice(&[r << 3 | r >> 2, g << 2 | g >> 4, b << 3 | b >> 2]);
    }
    for (pad, &colour) in m.soc.periph.smk.pads.iter().enumerate() {
        let (row, column) = (if pad >= 8 { 0 } else { 1 }, pad % 8);
        for y in 0..36 {
            for x in 0..26 {
                let at = ((248 + row * 42 + y) * w + 2 + column * 30 + x) * 3;
                for part in 0..3 {
                    let level = (colour >> (16 - 8 * part) & 255) as f32 / 255.0;
                    rgb[at + part] = (level.sqrt() * 255.0) as u8;
                }
            }
        }
    }
    let mut file = format!("P6\n{w} {h}\n255\n").into_bytes();
    file.extend(rgb);
    fs::write(path, file).expect("picture");
}

fn loudest(samples: &[i16]) -> u32 {
    samples.iter().map(|s| s.unsigned_abs() as u32).max().unwrap_or(0)
}

struct Take {
    name: String,
    from: usize,
    starved: u64,
}

fn main() {
    let args: Vec<String> = std::env::args().collect();
    if args[1] == "prepare" {
        let (package, bundle) = (fs::read(&args[2]).expect("package"), fs::read(&args[3]).expect("modules"));
        fs::write(&args[4], smk37::keyboard::with_modules(&package, &bundle, &args[5])).expect("flash");
        return;
    }
    let (package, score, out) = (fs::read(&args[1]).expect("package"), steps(&args[2]), &args[3]);
    let strict = args.iter().any(|a| a == "--strict");
    let usb_audio = args.iter().any(|a| a == "--usb-audio");
    fs::create_dir_all(out).expect("out");
    let options = Options { jit: !strict, strict, lcd_timed: strict, sfc: true, ..Default::default() };
    let mut log = String::new();
    let mut m = Machine::from_package(&package, None, &options).expect("package");
    m.soc.flash.jedec = [0xB3, 0x60, 0x14];
    if let Some(at) = args.iter().position(|a| a == "--flash") {
        m.soc.restore_flash(&fs::read(&args[at + 1]).expect("flash"));
    }
    m.soc.usb_plug();
    if usb_audio {
        m.soc.usb.audio_record(48000);
    }
    let mut take: Option<Take> = None;
    let mut heard_from = 0usize;
    let started = std::time::Instant::now();
    let end = score.last().map_or(0, |s| s.at_us) + 1000;
    let mut next = 0;
    let mut halted = None;
    let now_us = |m: &Machine| (m.soc.periph.cycles as u128 * 1_000_000 / m.soc.periph.hz as u128) as u64;
    loop {
        let now = now_us(&m);
        while next < score.len() && score[next].at_us <= now {
            let w = &score[next].words;
            let n = |i: usize| w[i].parse::<i64>().unwrap_or_else(|_| panic!("number in {w:?}"));
            match w[0].as_str() {
                "midi" => m.soc.usb.midi_send(&hex(&w[1])),
                "key" => m.soc.periph.apply(&Action::Key { id: n(1) as u8, down: n(2) != 0 }),
                "button" => m.soc.periph.apply(&Action::Key { id: smk::BTN0 + n(1) as u8, down: n(2) != 0 }),
                "velocity" => m.soc.periph.apply(&Action::Vel { us: n(1) as u32 }),
                "analog" => m.soc.periph.apply(&Action::Adc { ch: n(1) as u8, value: n(2) as u16 }),
                "knob" => m.soc.periph.apply(&Action::Enc { enc: n(1) as u8, clicks: n(2) as i32 }),
                "picture" => picture(&m, &format!("{out}/{}.ppm", w[1])),
                "listen" => heard_from = m.soc.periph.audio.len(),
                "heard" => {
                    let _ = writeln!(log, "{now} heard {} {}", w[1], loudest(&m.soc.periph.audio[heard_from..]));
                }
                "record" => take = Some(Take { name: w[1].clone(), from: m.soc.periph.audio.len(), starved: m.soc.refill.starved }),
                "stop" => {
                    if let Some(t) = take.take() {
                        let sound = &m.soc.periph.audio[t.from & !1..];
                        wav(&format!("{out}/{}.wav", t.name), sound, 2, RATE);
                        let tail = &sound[sound.len().saturating_sub(RATE as usize / 2)..];
                        let _ = writeln!(
                            log,
                            "{now} take {} seconds {:.3} loudest {} tail {} starved {}",
                            t.name,
                            sound.len() as f64 / 2.0 / RATE as f64,
                            loudest(sound),
                            loudest(tail),
                            m.soc.refill.starved - t.starved
                        );
                    }
                }
                other => panic!("unknown step {other}"),
            }
            next += 1;
        }
        if now >= end {
            break;
        }
        if let Err(why) = m.run(INSTRUCTIONS) {
            halted = Some(why);
            break;
        }
        for event in m.soc.usb.events.drain(..) {
            let _ = writeln!(log, "{now} usb {event:?}");
        }
        for bytes in m.soc.usb.midi_take() {
            let text: String = bytes.iter().map(|b| format!("{b:02x}")).collect();
            let _ = writeln!(log, "{now} sent {text}");
        }
    }
    let usb = &m.soc.usb;
    if usb_audio {
        match &usb.audio_stream {
            Some(a) => {
                let _ = writeln!(log, "{} usb-audio channels {} rate {} packets {} empty {} underruns {}", now_us(&m), a.channels, usb.audio_rate, usb.audio_packets, usb.audio_empty, usb.audio_underruns);
                wav(&format!("{out}/usb-audio.wav"), &usb.audio, a.channels as u16, usb.audio_rate);
            }
            None => {
                let _ = writeln!(log, "{} usb-audio none", now_us(&m));
            }
        }
    }
    let _ = writeln!(log, "{} end wall {:.1} starved {} halted {}", now_us(&m), started.elapsed().as_secs_f64(), m.soc.refill.starved, halted.clone().unwrap_or("no".into()));
    fs::write(format!("{out}/log.txt"), &log).expect("log");
    for line in log.lines().filter(|l| !l.contains(" sent ")) {
        println!("{line}");
    }
    std::process::exit(halted.is_some() as i32);
}
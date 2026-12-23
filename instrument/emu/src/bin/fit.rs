use fm1_core::Bus;
use smk37::keyboard::*;
use smk37::Report;

const NAMES: [&str; 8] = ["lead", "stab", "pad", "bass", "drums", "waiting", "mix", "whole"];
const CHORDS: [&[u8]; 5] = [&[36, 43], &[60, 67], &[60, 63, 67, 70], &[48, 55, 60, 63, 67], &[36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 46, 47]];

struct Run { blocks: u32, most: Vec<f64>, mean: Vec<f64>, starved: u64, late: u32, loudest: u32 }

fn play(package: &[u8], folder: &str, pictures: &str, drums: usize, shift: u64) -> Run {
    let cost = symbol(folder, "instrument_cost").expect("instrument_cost");
    let sound = symbol(folder, "smk_sound").expect("smk_sound");
    let mut k = Keyboard::on(package, "fit", pictures, true, None);
    k.wait(2500 + shift);
    for channel in 0..5u8 { for control in [91, 93, 71, 75] { k.send(&[0xB0 | channel, control, 90]); } }
    k.wait(200);
    for i in 0..17 { for b in 0..4 { k.m.soc.write8(cost + i * 4 + b, 0); } }
    let starved = k.starved();
    let late = k.word(sound + 4);
    k.forget();
    for beat in 0..16 {
        for (part, notes) in CHORDS.iter().enumerate() {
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
    let most = (0..8).map(|i| k.word(cost + 4 + 4 * i) as f64 / 24.0).collect();
    let mean = (0..8).map(|i| k.word(cost + 36 + 4 * i) as f64 / 24.0 / blocks.max(1) as f64).collect();
    Run { blocks, most, mean, starved, late: k.word(sound + 4) - late, loudest: k.loudest() }
}

fn main() {
    let a: Vec<String> = std::env::args().collect();
    let package = std::fs::read(&a[1]).expect("package");
    let mut r = Report::default();
    let runs: Vec<(usize, u64, Run)> = std::thread::scope(|s| {
        let all: Vec<_> = [(4usize, 0u64), (12, 0), (12, 3)].iter().map(|&(drums, shift)| { let (p, a) = (&package, &a); s.spawn(move || (drums, shift, play(p, &a[3], &a[2], drums, shift))) }).collect();
        all.into_iter().map(|t| t.join().unwrap()).collect()
    });
    for (drums, shift, run) in &runs {
        println!("  13 notes and {drums} drums at once, begun {shift} ms later: {} blocks of 725 us, starved {}, late {}, peak {}", run.blocks, run.starved, run.late, run.loudest);
        for i in 0..8 { println!("    {:8} mean {:6.1} us, most {:6.1} us", NAMES[i], run.mean[i], run.most[i]); }
        r.expect(&format!("{drums} drums: no block missed"), run.blocks > 3000 && run.starved == 0 && run.late == 0);
        r.expect(&format!("{drums} drums: the longest block under 60 %"), run.most[7] < 0.6 * 725.6);
    }
    std::process::exit((r.failed > 0) as i32);
}

use smk37::keyboard::*;
use smk37::Report;

const VOICES: [&[u8]; 5] = [&[36, 43, 48, 52], &[48, 55, 60, 64], &[50, 57, 62, 65], &[52, 59, 64, 67], &[36, 38, 42, 46]];

struct Run { numbers: Vec<u32>, starved: u64, misses: [u32; 2], seconds: f64, loudest: u32 }

fn play(package: &[u8], flash: &[u8], pictures: &str, parts: usize, shift: u64, seconds: u32) -> Run {
    let started = std::time::Instant::now();
    let mut k = Keyboard::on(package, "fit", pictures, true, Some(flash));
    k.wait(4000 + shift);
    for channel in 0..4u8 {
        k.send(&[0xB0 | channel, 91, 100]);
    }
    let starved = k.starved();
    k.statistics(true);
    k.forget();
    let mut loudest = 0;
    for beat in 0..seconds * 4 {
        for part in 0..parts {
            for &note in VOICES[part] {
                let channel = if part == parts - 1 { 4 } else { part as u8 };
                k.send(&[0x80 | channel, note, 0]);
                k.send(&[0x90 | channel, note, 100]);
            }
        }
        k.wait(180);
        k.knob((beat % 8) as u8, 1);
        loudest = loudest.max(k.loudest());
    }
    let numbers = k.statistics(false);
    let starved = k.starved() - starved;
    let n = |i: usize| numbers.get(i).copied().unwrap_or(u32::MAX);
    Run { starved, misses: [n(16), n(57)], seconds: started.elapsed().as_secs_f64(), loudest, numbers }
}

fn main() {
    let a: Vec<String> = std::env::args().collect();
    let package = std::fs::read(&a[1]).expect("package");
    let bundle = std::fs::read(format!("{}/modules.bin", a[3])).expect("modules");
    let flash = with_modules(&package, &bundle, &a[2]);
    let mut r = Report::default();
    for parts in [2usize, 5] {
        let runs: Vec<Run> = std::thread::scope(|s| {
            let all: Vec<_> = [0u64, 3].iter().map(|&shift| { let (p, f, d) = (&package, &flash, &a[2]); s.spawn(move || play(p, f, d, parts, shift, 5)) }).collect();
            all.into_iter().map(|t| t.join().unwrap()).collect()
        });
        for run in &runs {
            let n = |i: usize| run.numbers.get(i).copied().unwrap_or(u32::MAX);
            println!("  {parts} parts: render max {} us, whole interrupt max {} us, load {}%, voices {}, late {}, over {}, starved {}, dropped {}, stolen {}, core 1 online {} longest {} us timeouts {}, arena used {} peak {} refused {}, peak {}, {:.0} s wall",
                n(18), n(55), n(19) * 100 / 256, n(20), run.misses[0], run.misses[1], run.starved, n(25), n(60), n(26), n(28), n(30), n(42), n(43), n(44), run.loudest, run.seconds);
        }
        r.expect(&format!("{parts} parts: no block missed"), runs.iter().all(|x| x.numbers.len() >= 64 && x.starved == 0 && x.misses[1] == 0));
    }
    std::process::exit((r.failed > 0) as i32);
}

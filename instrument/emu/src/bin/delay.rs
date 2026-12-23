use fm1_soc::Action;
use smk37::keyboard::*;
use smk37::Report;

const TRAVEL_US: u64 = 1000;
const RATE: f64 = 24.0 / 544.0;
const QUIET: usize = 4410;

fn frames(k: &Keyboard) -> usize { k.m.soc.periph.audio.len() / 2 }

fn main() {
    let a: Vec<String> = std::env::args().collect();
    let package = std::fs::read(&a[1]).expect("package");
    let mut r = Report::default();
    let mut k = Keyboard::on(&package, "delay", &a[2], true, None);
    k.wait(3000);
    let mut ahead = f64::MAX;
    for _ in 0..400 {
        k.wait(1);
        ahead = ahead.min(frames(&k) as f64 - RATE * k.microseconds() as f64);
    }
    k.act(Action::Vel { us: TRAVEL_US as u32 });
    for (name, key) in [("a drum", 0u8), ("the bass", 24)] {
        let mut delays = vec![];
        for turn in 0..32u64 {
            k.wait(700 + turn % 7);
            let from = frames(&k);
            let quiet = k.m.soc.periph.audio[(from - QUIET) * 2..].iter().map(|s| s.unsigned_abs()).max().unwrap() as u32;
            let pressed = k.act(Action::Key { id: key, down: true }) + TRAVEL_US;
            k.wait(60);
            k.act(Action::Key { id: key, down: false });
            let sound = k.m.soc.periph.audio[from * 2..].chunks(2).position(|s| s.iter().any(|v| v.unsigned_abs() as u32 > quiet + 24));
            if let Some(at) = sound { delays.push(((from + at) as f64 - ahead) / RATE - pressed as f64); }
        }
        delays.sort_by(f64::total_cmp);
        r.expect(&format!("{name}: every press is heard"), delays.len() == 32);
        if delays.is_empty() { continue; }
        println!("  {name}: from the second contact to sound at the output, shortest {:.2}, middle {:.2}, longest {:.2} ms", delays[0] / 1000.0, delays[delays.len() / 2] / 1000.0, delays[delays.len() - 1] / 1000.0);
        r.expect(&format!("{name}: within 6 ms"), delays[delays.len() - 1] < 6000.0 && delays[0] > 0.0);
    }
    std::process::exit((r.failed > 0) as i32);
}

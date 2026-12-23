use smk37::keyboard::*;
use smk37::Report;

fn main() {
    let a: Vec<String> = std::env::args().collect();
    let package = std::fs::read(&a[1]).expect("package");
    let mut r = Report::default();
    let mut k = Keyboard::on(&package, "base", &a[2], false, None);
    k.wait(6000);
    k.picture("start");
    println!("  writes in the first 6 s: {}", k.writes.len());
    for w in k.writes.iter().filter(|w| w.sector.is_some()) { println!("    {} ms {:x?}", w.at_us / 1000, w.sector); }
    for channel in 0..5u8 {
        let note = if channel == 4 { 36 } else { 60 };
        k.forget();
        k.send(&[0x90 | channel, note, 100]);
        k.wait(400);
        k.send(&[0x80 | channel, note, 0]);
        r.expect(&format!("part {} sounds, peak {}", channel + 1, k.loudest()), k.loudest() > 200);
        k.wait(1500);
    }
    for (name, key) in [("a drum key", 0), ("a bass key", 20)] {
        k.forget();
        k.key(key, true);
        k.wait(300);
        r.expect(&format!("{name} sounds, peak {}", k.loudest()), k.loudest() > 200);
        k.key(key, false);
        k.wait(1500);
    }
    std::process::exit((r.failed > 0) as i32);
}

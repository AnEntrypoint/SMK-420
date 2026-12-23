use smk37::keyboard::*;
use smk37::Report;

fn main() {
    let a: Vec<String> = std::env::args().collect();
    let package = std::fs::read(&a[1]).expect("package");
    let bundle = std::fs::read(format!("{}/modules.bin", a[3])).expect("modules");
    let mut r = Report::default();
    let flash = with_modules(&package, &bundle, &a[2]);
    let mut k = Keyboard::on(&package, "base", &a[2], false, Some(&flash));
    k.wait(6000);
    k.picture("start");
    println!("  writes in the first 6 s: {}", k.writes.len());
    for w in k.writes.iter().filter(|w| w.sector.is_some()) { println!("    {} ms {:x?}", w.at_us / 1000, w.sector); }
    for channel in 0..5u8 {
        k.forget();
        k.send(&[0x90 | channel, if channel == 4 { 36 } else { 60 }, 100]);
        k.wait(400);
        k.send(&[0x80 | channel, if channel == 4 { 36 } else { 60 }, 0]);
        r.expect(&format!("part {} sounds, peak {}", channel + 1, k.loudest()), k.loudest() > 200);
        k.wait(1500);
    }
    k.forget();
    k.key(12, true);
    k.wait(300);
    r.expect("a key sounds", k.loudest() > 200);
    k.key(12, false);
    let n = k.statistics(false);
    println!("  arena {:?} used {:?} peak {:?} refused {:?} cache bank {:?} used {:?}", n.get(41), n.get(42), n.get(43), n.get(44), n.get(45), n.get(46));
    std::process::exit((r.failed > 0) as i32);
}

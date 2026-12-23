use smk37::keyboard::*;
use smk37::Report;

fn main() {
    let a: Vec<String> = std::env::args().collect();
    let package = std::fs::read(&a[1]).expect("package");
    let mut r = Report::default();
    let mut k = Keyboard::on(&package, "base", &a[2], false, None);
    k.wait(6000);
    k.picture("start");
    println!("writes in the first 6 s: {:x?}", k.writes);
    k.forget();
    k.key(12, true);
    k.wait(300);
    r.expect("a key sounds", k.loudest() > 200);
    k.key(12, false);
    println!("notes {:02x?}", k.notes());
    k.forget();
    k.pad(0, 800);
    k.wait(200);
    println!("pad loudness {}, notes {:02x?}", k.loudest(), k.notes());
    k.pad(0, 0);
    for button in 0..18 {
        k.tap(button);
        k.wait(200);
        k.picture(&format!("button-{button}"));
        k.tap(button);
        k.wait(200);
    }
    std::process::exit((r.failed > 0) as i32);
}

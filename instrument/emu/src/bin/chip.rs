use smk37::keyboard::*;
use smk37::update::as_the_updater_reads_it;
use smk37::Report;

const KNOWN: [[u8; 3]; 3] = [[0xB3, 0x60, 0x14], [0x85, 0x60, 0x14], [0xEB, 0x60, 0x14]];
const UNKNOWN: [[u8; 3]; 4] = [[0, 0, 0], [0xFF, 0xFF, 0xFF], [0x85, 0x60, 0x15], [0xC8, 0x40, 0x14]];

fn main() {
    let a: Vec<String> = std::env::args().collect();
    let package = std::fs::read(&a[1]).expect("package");
    let mut r = Report::default();
    for (chips, writes) in [(&KNOWN[..], true), (&UNKNOWN[..], false)] {
        for chip in chips {
            let name = format!("chip {:02x}{:02x}{:02x}", chip[0], chip[1], chip[2]);
            let mut left = Keyboard::on(&package, "chip", &a[2], false, None).flash();
            left[0xBB000..0xBB100].fill(0x5A);
            left[0xBF000..0xBF100].fill(0x5A);
            let mut k = Keyboard::on(&package, "chip", &a[2], false, Some(&left));
            k.m.soc.flash.jedec = *chip;
            k.confirms = true;
            k.wait(4000);
            let started = k.flash();
            r.expect(&format!("{name}: it starts and sounds"), { k.forget(); k.key(20, true); k.wait(300); k.key(20, false); k.loudest() > 200 });
            let staged = k.serve_update(&as_the_updater_reads_it(&package), 60).is_ok();
            println!("  {name}: left over cleared {}, update taken {staged}, {} writes", started != left, k.writes.len());
            if writes { r.expect(&format!("{name}: clears what is left over and takes an update"), started != left && staged); }
            else { r.expect(&format!("{name}: nothing is ever erased or written"), !staged && k.writes.is_empty() && k.flash() == left); }
        }
    }
    std::process::exit((r.failed > 0) as i32);
}

use crate::keyboard::*;
use crate::Report;
use fm1_soc::fwsc;

const CALIBRATION: usize = 0xC1000;
const COPY: usize = 0xFF000;

fn as_the_updater_reads_it(package: &[u8]) -> Vec<u8> {
    let blocks = fwsc::container(package).0;
    let mut out: Vec<u8> = (0..blocks).flat_map(|i| package[i * 0x30..i * 0x30 + 0x2F].to_vec()).collect();
    out.extend(&package[blocks * 0x30..]);
    out
}

pub fn like_the_users(package: &[u8]) -> Vec<u8> {
    let mut flash = Keyboard::on(package, "layout", ".", false, None).flash();
    fwsc::smk_trim_fill_defaults(&mut flash);
    for i in 0..0x22C { flash[COPY + i] = flash[CALIBRATION + i]; }
    for i in 0..10 { flash[0xC0000 + i] = 0x31 + i as u8; }
    for b in &mut flash[0x3F00..0x3F20] { *b ^= 0x5A; }
    flash
}

pub fn guard(k: &mut Keyboard) {
    k.guard(0, 0x4000);
    k.guard(0xC0000, 0xC3000);
    k.guard(COPY, 0x100000);
}

fn unpacked_loader(flash: &[u8], at: usize) -> Vec<u8> {
    let word = |i: usize| u32::from_le_bytes(flash[i..i + 4].try_into().unwrap()) as usize;
    let size = word(at + 0x24);
    let (mut out, mut i) = (Vec::with_capacity(size), at + 0x40);
    while out.len() < size {
        let (packed, plain) = (word(i), word(i + 4));
        let (block, start) = (&flash[i + 8..i + 8 + packed], out.len());
        i += 8 + packed;
        let mut p = 0;
        let long = |p: &mut usize, n: usize| {
            let mut n = n;
            if n == 15 { loop { let b = block[*p] as usize; *p += 1; n += b; if b != 255 { break; } } }
            n
        };
        while p < block.len() {
            let token = block[p] as usize;
            p += 1;
            let literals = long(&mut p, token >> 4);
            out.extend(&block[p..p + literals]);
            p += literals;
            if p >= block.len() { break; }
            let back = block[p] as usize | (block[p + 1] as usize) << 8;
            p += 2;
            for _ in 0..long(&mut p, token & 15) + 4 { out.push(out[out.len() - back]); }
        }
        assert_eq!(out.len() - start, plain);
    }
    out
}

pub fn through_the_updater(from: &[u8], name: &str, flash: &[u8], package: &[u8], start_may_touch: bool, r: &mut Report) -> Option<Vec<u8>> {
    let stream = as_the_updater_reads_it(package);
    let mut k = Keyboard::on(from, name, ".", false, Some(flash));
    guard(&mut k);
    k.wait(5000);
    println!("  {name}: its start changes the guarded sectors {:x?}", k.touched);
    for &at in &k.touched {
        let now = &k.m.soc.flash.mem[at..at + 4096];
        println!("    {at:x}: {} bytes differ, {} now blank, mark {:x?}", (0..4096).filter(|&i| now[i] != flash[at + i]).count(), now.iter().filter(|&&b| b == 0xFF).count(), &now[0x224..0x22C]);
    }
    r.expect(if start_may_touch { "the watch sees what this firmware's own start changes" } else { "its own start leaves the guarded sectors alone" }, k.touched.is_empty() != start_may_touch);
    k.touched.clear();
    let staged = match k.serve_update(&stream, 60) {
        Ok(at) if at > 0 => at,
        other => { println!("  {name}: staging gave {other:x?}"); r.expect("the loader is staged", false); return None; }
    };
    println!("  {name}: loader staged at {staged:x}, guarded sectors changed {:x?}", k.touched);
    let flash = k.flash();
    let mut k = Keyboard::loader(&unpacked_loader(&flash, staged), &flash, "loader");
    guard(&mut k);
    let end = k.serve_update(&stream, 180);
    r.expect("the loader finishes", end == Ok(0));
    r.expect("and leaves bootloader, calibration and its copy alone", k.touched.is_empty());
    println!("  loader: {end:?}, guarded sectors changed {:x?}", k.touched);
    Some(k.flash())
}

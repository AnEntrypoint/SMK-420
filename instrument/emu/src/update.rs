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

pub fn with_calibration(package: &[u8], own_bootloader: bool) -> Vec<u8> {
    let mut flash = Keyboard::on(package, "layout", ".", false, None).flash();
    fwsc::smk_trim_fill_defaults(&mut flash);
    for i in 0..0x22C { flash[COPY + i] = flash[CALIBRATION + i]; }
    for i in 0..10 { flash[0xC0000 + i] = 0x31 + i as u8; }
    if own_bootloader { for b in &mut flash[0x3F00..0x3F20] { *b ^= 0x5A; } }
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

const BODY: std::ops::Range<usize> = 0x4000..0x9D000;
const COMMIT: std::ops::Range<usize> = 0x91000..0x92000;
const STAGED: std::ops::Range<usize> = 0xBC000..0xC0000;

pub struct Installed { pub flash: Vec<u8>, pub cuts: Vec<Vec<u8>>, pub loader: Vec<u8> }

pub fn stage(from: &[u8], name: &str, flash: &[u8], package: &[u8], r: &mut Report) -> Result<(Vec<u8>, usize), Vec<u8>> {
    let stream = as_the_updater_reads_it(package);
    let mut k = Keyboard::on(from, name, ".", false, Some(flash));
    k.wait(5000);
    let started = k.flash();
    guard(&mut k);
    k.confirms = name == "ours";
    let (mut states, mut outside) = (0, 0);
    let staged = k.serve_update_seen(&stream, 60, &mut |now| {
        states += 1;
        outside += (now[..STAGED.start] != started[..STAGED.start] || now[STAGED.end..] != started[STAGED.end..]) as usize;
    });
    println!("  {name}: staging gave {staged:x?}, {states} states of the flash seen");
    r.expect("staging writes nothing but the staging place", outside == 0 && k.touched.is_empty());
    match staged {
        Ok(at) if at > 0 => Ok((k.flash(), at)),
        _ => {
            r.expect("a refusal leaves the whole flash as it was", k.flash() == started);
            k.picture("refused");
            k.wait(12000);
            r.expect("and the keyboard still answers", !k.asks_who().is_empty());
            Err(k.flash())
        }
    }
}

pub fn install(from: &[u8], name: &str, flash: &[u8], package: &[u8], r: &mut Report) -> Option<Installed> {
    let Ok((flash, staged)) = stage(from, name, flash, package, r) else { return None; };
    let loader = unpacked_loader(&flash, staged);
    let stream = as_the_updater_reads_it(package);
    let mut k = Keyboard::loader(&loader, &flash, "loader");
    guard(&mut k);
    let (mut states, mut guarded, mut unstaged) = (vec![], 0, 0);
    let end = k.serve_update_seen(&stream, 180, &mut |now| {
        guarded += (now[..0x4000] != flash[..0x4000] || now[0xC0000..] != flash[0xC0000..]) as usize;
        unstaged += (now[STAGED] != flash[STAGED]) as usize;
        states.push((now[BODY].to_vec(), now[STAGED].to_vec()));
    });
    r.expect("the loader finishes", end == Ok(0));
    r.expect("no state on the way touches bootloader, calibration or its copy", guarded == 0 && k.touched.is_empty());
    let done = k.flash();
    let commit = COMMIT.start - BODY.start..COMMIT.end - BODY.start;
    let whole = |body: &[u8]| body == &flash[BODY] || body == &done[BODY];
    let open = states.iter().filter(|(body, _)| !whole(body) && body[commit.clone()].iter().any(|&b| b != 0xFF)).count();
    println!("  {name}: {} states on the way, {unstaged} without the staged loader, {open} half written with something at the mark's place", states.len());
    let cuts = (1..8).map(|i| {
        let (body, staged) = &states[states.len() * i / 8];
        let mut at = flash.clone();
        at[BODY].copy_from_slice(body);
        at[STAGED].copy_from_slice(staged);
        at
    }).collect();
    Some(Installed { flash: done, cuts, loader })
}

pub fn restored_in_download_mode(backup: &[u8], now: &[u8]) -> Vec<u8> {
    let mut flash = backup.to_vec();
    flash[..0x4000].copy_from_slice(&now[..0x4000]);
    flash
}

pub fn finish_after_a_cut(done: &Installed, package: &[u8], r: &mut Report) {
    let stream = as_the_updater_reads_it(package);
    let whole = std::thread::scope(|s| {
        let all: Vec<_> = done.cuts.iter().map(|cut| { let stream = &stream; s.spawn(move || {
            let mut k = Keyboard::loader(&done.loader, cut, "after a cut");
            k.serve_update(stream, 180) == Ok(0) && k.flash()[BODY] == done.flash[BODY] && k.flash()[0xC0000..] == done.flash[0xC0000..] && k.flash()[..0x4000] == done.flash[..0x4000]
        }) }).collect();
        all.into_iter().filter(|_| true).map(|t| t.join().unwrap_or(false)).filter(|&ok| ok).count()
    });
    r.expect(&format!("cut at {} places, the same loader finishes the same installation", done.cuts.len()), whole == done.cuts.len());
}

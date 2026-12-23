// SPDX-License-Identifier: GPL-3.0-only
use smk37::keyboard::Keyboard;

const HEAD: [u8; 4] = [0xF0, 0x7D, 0x46, 0x4C];
const MODULES: u8 = 84;
const SECTOR: usize = 4096;
const CALIBRATION: std::ops::Range<usize> = 0xC0000..0xC2000;

fn seven(n: usize, parts: usize) -> Vec<u8> {
    (0..parts).map(|i| (n >> (7 * i) & 127) as u8).collect()
}

fn packed(from: &[u8]) -> Vec<u8> {
    from.chunks(7)
        .flat_map(|group| {
            let tops = group.iter().enumerate().fold(0, |tops, (i, b)| tops | (b >> 7) << i);
            std::iter::once(tops).chain(group.iter().map(|b| b & 127))
        })
        .collect()
}

fn ask(k: &mut Keyboard, args: &[u8], ms: u64) -> Vec<u8> {
    k.forget();
    let head = [&HEAD[..], &[MODULES]].concat();
    k.send(&[&head[..], args, &[0xF7]].concat());
    for _ in 0..ms / 5 {
        k.wait(5);
        if let Some(reply) = k.heard.iter().find(|h| h.bytes.starts_with(&head)) {
            return reply.bytes[5..reply.bytes.len() - 1].to_vec();
        }
    }
    panic!("no answer to the module request {:?}", &args[..args.len().min(5)]);
}

fn files(bundle: &[u8]) -> Vec<(String, &[u8])> {
    let (mut at, mut out) = (0, vec![]);
    while at < bundle.len() {
        assert_eq!(&bundle[at..at + 4], b"MMD1", "not a module file at {at}");
        let length = u32::from_le_bytes(bundle[at + 8..at + 12].try_into().unwrap()) as usize;
        let file = &bundle[at..at + length];
        let name = file[32..48].split(|b| *b == 0).next().unwrap();
        out.push((String::from_utf8_lossy(name).into_owned(), file));
        at += length;
    }
    out
}

fn main() {
    let a: Vec<String> = std::env::args().collect();
    let [_, package, bundle, sectors, pictures] = &a[..] else {
        panic!("usage: prepare <package> <modules> <sectors out> <pictures>")
    };
    let package = std::fs::read(package).expect("package");
    let bundle = std::fs::read(bundle).expect("modules");
    let mut k = Keyboard::on(&package, "prepare", pictures, false, None);
    let fresh = k.flash();
    k.wait(5000);
    k.picture("bare");
    for (slot, (name, file)) in files(&bundle).into_iter().enumerate() {
        let slot = slot as u8;
        let begun = ask(&mut k, &[&[1, slot][..], &seven(file.len(), 5)].concat(), 10_000);
        assert_eq!(begun[0], 0, "{name}: refused at the start");
        for (i, part) in file.chunks(256).enumerate() {
            let sent = ask(&mut k, &[&[2, slot][..], &seven(i * 256, 3), &packed(part)].concat(), 10_000);
            assert_eq!(sent[0], 0, "{name}: refused at {}", i * 256);
        }
        let done = ask(&mut k, &[3, slot], 30_000);
        assert!(done[0] == 0 || done[0] == 7, "{name}: refused at the end with {}", done[0]);
        println!("{name}: {} bytes, state {}", file.len(), done[1]);
    }
    k.wait(3000);
    let flash = k.flash();
    let mut k = Keyboard::on(&package, "prepare", pictures, false, Some(&flash));
    k.wait(5000);
    k.picture("with-modules");
    k.forget();
    k.key(12, true);
    k.wait(300);
    assert!(k.loudest() > 200, "silent with its modules");
    let mut out = vec![];
    for at in (0..flash.len()).step_by(SECTOR).filter(|at| flash[*at..at + SECTOR] != fresh[*at..at + SECTOR]) {
        assert!(!CALIBRATION.contains(&at), "wrote the calibration at {at:x}");
        out.extend((at as u32).to_le_bytes());
        out.extend(&flash[at..at + SECTOR]);
    }
    println!(
        "{} sectors prepared, written again on the next start: {:x?}",
        out.len() / (SECTOR + 4),
        k.writes
    );
    std::fs::write(sectors, out).unwrap();
}

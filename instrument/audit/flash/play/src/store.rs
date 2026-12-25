use crate::maker::{apart, home, layout, signs, starts, KEPT, MAKERS_DATA, MARK_SECTOR, RECORD};
use crate::{in_turn, Files, Watch};
use fm1_core::Bus;
use smk37::keyboard::*;
use smk37::Report;
use fm1_soc::{reality::Reality, spiflash::FlashTimes};
use std::collections::BTreeMap;
use std::ops::Range;

const PLACES_AT: Range<usize> = 0xEB000..0xF4000;
const SECTOR: usize = 4096;
const HEAD: usize = 32;
const LAYOUT: u8 = 2;
const MAGIC: u32 = 0x37334B53;

fn crc32(bytes: &[u8]) -> u32 {
    !bytes.iter().fold(!0u32, |c, &b| (0..8).fold(c ^ b as u32, |c, _| if c & 1 != 0 { c >> 1 ^ 0xEDB88320 } else { c >> 1 }))
}

fn word(bytes: &[u8], at: usize) -> u32 { u32::from_le_bytes(bytes[at..at + 4].try_into().unwrap()) }

fn sector(layout: u8, serial: u32, place: u8, holds: u8, part: u8, parts: u8, data: &[u8]) -> Vec<u8> {
    let mut head = [MAGIC, serial, crc32(data)].iter().flat_map(|v| v.to_le_bytes()).collect::<Vec<u8>>();
    head.extend((data.len() as u16).to_le_bytes());
    head.extend([place, holds, part, parts, layout]);
    head.resize(HEAD - 4, 0);
    head.extend(crc32(&head).to_le_bytes());
    head.extend(data);
    head.resize(SECTOR, 0xFF);
    head
}

pub type Kept = BTreeMap<u8, (u32, Vec<u8>)>;

fn kept(flash: &[u8]) -> Kept {
    let good: Vec<&[u8]> = flash[PLACES_AT].chunks(SECTOR).filter(|s| {
        let length = u16::from_le_bytes([s[12], s[13]]) as usize;
        word(s, 0) == MAGIC && word(s, 28) == crc32(&s[..28]) && length <= SECTOR - HEAD && word(s, 8) == crc32(&s[HEAD..HEAD + length])
    }).collect();
    let mut out = Kept::new();
    for first in good.iter().filter(|s| s[16] == 0) {
        let parts: Vec<_> = (0..first[17]).filter_map(|part| good.iter().find(|s| s[4..8] == first[4..8] && s[14] == first[14] && s[16] == part)).collect();
        if parts.len() != first[17] as usize { continue; }
        let serial = word(first, 4);
        if out.get(&first[14]).is_some_and(|(had, _)| *had > serial) { continue; }
        let mut bytes = vec![first[15]];
        for s in parts { bytes.extend(&s[HEAD..HEAD + u16::from_le_bytes([s[12], s[13]]) as usize]); }
        out.insert(first[14], (serial, bytes));
    }
    out
}

const PLACE_BYTES: usize = 40;
const ALL_PLACES: usize = 8 * PLACE_BYTES;

fn memory(k: &mut Keyboard, from: u32, n: usize) -> Vec<u8> { (0..n as u32).map(|i| k.m.soc.read8(from + i)).collect() }

fn table_in_memory(f: &Files, flash: &[u8]) -> Option<u32> {
    let there = kept(flash);
    let newest = there.values().map(|(serial, _)| *serial).max()?;
    let from = symbol(&f.symbols, "instrument")?;
    let mut k = Keyboard::on(&f.ours, "table", &f.out, false, Some(flash));
    k.wait(4000);
    let bytes = memory(&mut k, from, 66000);
    let fits: Vec<usize> = (0..bytes.len() - ALL_PLACES - 8).step_by(4).filter(|&at| word(&bytes, at + ALL_PLACES) == newest && (0..8u8).all(|p| {
        let place = &bytes[at + p as usize * PLACE_BYTES..][..PLACE_BYTES];
        match there.get(&p) { Some((serial, held)) => place[0] == held[0] && word(place, 36) == *serial, None => place[0] == 0 }
    })).collect();
    (fits.len() == 1).then(|| from + fits[0] as u32)
}

fn taken_by_ours(k: &mut Keyboard, table: u32) -> Kept {
    let (bytes, flash) = (memory(k, table, ALL_PLACES), k.flash());
    bytes.chunks(PLACE_BYTES).enumerate().filter(|(_, p)| p[0] != 0).map(|(at, p)| {
        let mut held = vec![p[0]];
        for part in 0..(p[1] as usize).min(9) {
            let (from, length) = (PLACES_AT.start + p[6 + part] as usize % 9 * SECTOR + HEAD, u16::from_le_bytes([p[16 + 2 * part], p[17 + 2 * part]]) as usize);
            held.extend(&flash[from..from + length.min(SECTOR - HEAD)]);
        }
        (at as u8, (word(p, 36), held))
    }).collect()
}

pub fn places_table(flash: &[u8]) -> Kept { kept(flash) }

fn fills_moments(f: &Files, k: &mut Keyboard, moments: usize, salt: usize) {
    let Ok(sizes) = std::fs::read_to_string(format!("{}/sizes.txt", f.symbols)) else { return };
    let sizes: Vec<usize> = sizes.split_whitespace().map(|n| n.parse().unwrap()).collect();
    let [set, value, used, sung, drums, words, all] = sizes[..] else { panic!("sizes.txt") };
    let first = symbol(&f.symbols, "instrument").unwrap() as usize + (4 + 3 * set + 3) / 4 * 4;
    let mut put = |at: usize, bytes: &[u8]| for (n, b) in bytes.iter().enumerate() { k.m.soc.write8((at + n) as u32, *b); };
    for m in 0..moments.min(all) {
        let at = first + m * set;
        for n in 0..words { put(at + value + 2 * n, &(((n * 7 + salt * 131 + m * 17) % 16000) as i16).to_le_bytes()); }
        for d in 0..drums { put(at + sung + d, &[(1 + (d + m) % 4) as u8]); put(at + sung + drums + d, &[(36 + d + salt) as u8]); }
        put(at + used, &[1]);
    }
}

fn stores_a_set(f: &Files, k: &mut Keyboard, clicks: i32, moments: usize) {
    fills_moments(f, k, moments, clicks as usize); stores_what(k, clicks, (7, -20)); }

fn stores_what(k: &mut Keyboard, clicks: i32, what: (u8, i32)) {
    k.knob(0, clicks);
    k.both(OCTAVE_DOWN, OCTAVE_UP, 1300);
    if what.0 == 7 { k.knob(7, -what.1); }
    k.knob(what.0, what.1);
    k.tap(OCTAVE_UP);
    k.wait(2500);
}

fn stored_by_ours(f: &Files, flash: &[u8]) -> Vec<u8> { stored(f, flash, 5, (7, -20)) }

pub fn stored(f: &Files, flash: &[u8], clicks: i32, what: (u8, i32)) -> Vec<u8> {
    let mut k = Keyboard::on(&f.ours, "stores", &f.out, false, Some(flash));
    k.wait(5000);
    if what.0 == 7 { stores_a_set(f, &mut k, clicks, 3) } else { stores_what(&mut k, clicks, what) }
    k.flash()
}

pub fn stored_start(f: &Files, flash: &[u8], clicks: i32) -> Vec<u8> {
    let at = spots(f).expect("spots.txt");
    let mut k = Keyboard::on(&f.ours, "stores", &f.out, false, Some(flash));
    k.wait(5000);
    k.knob(0, clicks);
    k.both(OCTAVE_DOWN, OCTAVE_UP, 1300);
    for _ in 0..90 { if k.m.soc.read8(at.what) == at.start { break; } k.knob(0, 1); }
    k.tap(OCTAVE_UP);
    k.wait(2500);
    k.flash()
}

fn same_kept(a: &[u8], b: &[u8]) -> bool { KEPT.iter().all(|(_, span)| a[span.clone()] == b[span.clone()]) }

pub fn what_store_leaves(f: &Files, r: &mut Report) {
    let own = home(f);
    let stored = stored_by_ours(f, &layout(&f.ours, &own));
    let has_store = symbol(&f.symbols, "store_writer").is_some();
    if has_store { r.expect(&format!("K20 ours stores a set in the emulator: places {:?}", kept(&stored).keys()), kept(&stored).contains_key(&1)); }
    else { println!("  this build has no STORE: only sectors made here"); }
    let noise = |salt: usize, n: usize| -> Vec<u8> { (0..n).map(|i| ((i + salt) * 197 >> 3) as u8).collect() };
    let full: Vec<u8> = (0..9u8).flat_map(|s| sector(LAYOUT, 100 + s as u32, s % 8, 1 + s % 6, 0, 1, &noise(s as usize, SECTOR - HEAD))).collect();
    let mut cut = full.clone();
    for s in 0..9 {
        let head = s * SECTOR..s * SECTOR + HEAD;
        cut[head].fill(0xFF);
        cut[s * SECTOR + 256 * (s + 1)..(s + 1) * SECTOR].fill(0xFF);
    }
    let mut words = full.clone();
    for s in 0..9 {
        for (at, bytes) in [(0, &b"TRIMCOPY"[..]), (0x224, b"trimdat\0"), (0x800, b"FELU"), (0xFF8, b"usrdata\0")] { words[s * SECTOR + at..s * SECTOR + at + bytes.len()].copy_from_slice(bytes); }
    }
    let plain = starts(f, &starts(f, &own));
    for (name, left) in [(if has_store { "a set stored by ours" } else { "one set" }, if has_store { stored[PLACES_AT].to_vec() } else { [sector(LAYOUT, 1, 1, 4, 0, 1, &noise(3, 900)), vec![0xFF; 8 * SECTOR]].concat() }), ("nine full sectors", full), ("nine sectors cut off while written", cut), ("V016's own marks in all nine", words), ("zeros", vec![0; 9 * SECTOR])] {
        let mut flash = own.clone();
        flash[PLACES_AT].copy_from_slice(&left);
        let first = starts(f, &flash);
        let second = starts(f, &first);
        r.expect(&format!("K20 V016 over {name}, two starts: {}", apart(&flash, &second)), same_kept(&flash, &first) && same_kept(&flash, &second));
        r.expect(&format!("K21 V016 over {name}: its data and mark are as without it"), second[MAKERS_DATA] == plain[MAKERS_DATA]);
        let seen = signs(f, &flash);
        r.expect(&format!("K22 V016 over {name}: picture, answer, note and sound {seen:?}"), seen == [true; 4]);
        let changed = PLACES_AT.step_by(SECTOR).filter(|&at| second[at..at + SECTOR] != flash[at..at + SECTOR]).count();
        println!("  V016 itself changed {changed} of the nine sectors");
    }
    let mut below = own.clone();
    below[MARK_SECTOR].copy_from_slice(&sector(LAYOUT, 1, 1, 4, 0, 1, &noise(0, 900)));
    let first = starts(f, &below);
    r.expect(&format!("K23 a STORE that begins one sector too low is seen: {}", apart(&own, &first)), first[RECORD] != own[RECORD]);
}

fn filled(old: &[u8]) -> Vec<u8> {
    let mine: Vec<Vec<u8>> = old[PLACES_AT].chunks(SECTOR).filter(|s| word(s, 0) == MAGIC && s[14] == 1).map(|s| s.to_vec()).collect();
    let layout = mine[0][18];
    let others = 9 - 2 * mine.len() - 1;
    let mut sectors = mine.clone();
    for n in 0..others {
        let (at, part, parts) = (n.min(4), n.saturating_sub(4), if n < 4 || others < 5 { 1 } else { others - 4 });
        sectors.push(sector(layout, 50 + at as u32, 2 + at as u8, 1, part as u8, parts as u8, &vec![n as u8 + 1; 900]));
    }
    sectors.push(sector(layout, 90, 7, 6, 0, 1, &[0; 10]));
    sectors.resize(9, vec![0xFF; SECTOR]);
    let mut flash = old.to_vec();
    flash[PLACES_AT].copy_from_slice(&sectors.concat());
    flash
}

pub fn store_cut(f: &Files, base: &[u8], r: &mut Report) { cut_everywhere(f, "with one set kept", &stored_by_ours(f, base), 5, r); }

pub fn store_cut_full(f: &Files, base: &[u8], r: &mut Report) {
    let old = stored_by_ours(f, base);
    let full = filled(&old);
    println!("  a full keyboard: places {:?} on {} sectors", kept(&full).keys(), full[PLACES_AT].chunks(SECTOR).filter(|s| word(s, 0) == MAGIC).count());
    cut_everywhere(f, "on a full keyboard", &full, 3, r);
}

pub fn refused(f: &Files, base: &[u8], r: &mut Report) {
    let full = &filled(&stored_by_ours(f, base));
    let mut k = Keyboard::on(&f.ours, "refused", &f.out, false, Some(full));
    k.wait(5000);
    let before = k.m.soc.flash.ops;
    fills_moments(f, &mut k, 5, 60);
    k.both(OCTAVE_DOWN, OCTAVE_UP, 1300);
    k.knob(7, 20);
    k.knob(7, -20);
    k.tap(OCTAVE_UP);
    k.wait(600);
    k.picture("a set too large");
    let told = k.screen();
    k.wait(4000);
    k.picture("a set too large, 4 s later");
    let gone = k.screen() != told;
    let acts = k.m.soc.flash.ops - before;
    r.expect(&format!("S18 a set that needs more room than is free is refused: {acts} acts, the nine sectors as before"), acts == 0 && k.flash()[PLACES_AT] == full[PLACES_AT]);
    r.expect("S18 the screen tells something and goes back by itself (read its picture)", gone);
    k.forget();
    k.key(20, true);
    k.wait(300);
    k.key(20, false);
    r.expect("S18 a key sounds afterwards", k.loudest() > 200);
    let value = symbol(&f.symbols, "instrument").unwrap() + 4;
    let stood = memory(&mut k, value, 1100);
    k.knob(0, 60);
    k.wait(300);
    r.expect("S18 a knob changes a value afterwards", memory(&mut k, value, 1100) != stood);
    let Ok(sizes) = std::fs::read_to_string(format!("{}/sizes.txt", f.symbols)) else { return };
    let sizes: Vec<usize> = sizes.split_whitespace().map(|n| n.parse().unwrap()).collect();
    let first = symbol(&f.symbols, "instrument").unwrap() as usize + (4 + 3 * sizes[0] + 3) / 4 * 4;
    let moments = |k: &mut Keyboard| -> Vec<Option<i16>> { (0..5).map(|m| { let at = (first + m * sizes[0]) as u32; (k.m.soc.read8(at + sizes[2] as u32) == 1).then(|| i16::from_le_bytes([k.m.soc.read8(at + 2), k.m.soc.read8(at + 3)])) }).collect() };
    let made = |salt: usize, count: usize| -> Vec<Option<i16>> { (0..5).map(|m| (m < count).then(|| ((7 + salt * 131 + m * 17) % 16000) as i16)).collect() };
    let large = moments(&mut k);
    k.wait(3000);
    k.button(GLOBE, true);
    k.wait(500);
    k.key(9, true);
    k.wait(60);
    k.key(9, false);
    k.button(GLOBE, false);
    k.wait(2500);
    k.picture("the old set loaded");
    let old = moments(&mut k);
    r.expect(&format!("S18 the old set still loads: moments {large:?} before, {old:?} after"), large == made(60, 5) && old[..3] == made(5, 3)[..3] && old[3..] != large[3..]);
}

fn stores_again(f: &Files, old: &[u8], moments: usize, cut: Option<u32>) -> (u32, Vec<u8>) {
    let mut k = Keyboard::on(&f.ours, "store cut", &f.out, false, Some(old));
    k.wait(5000);
    let before = k.m.soc.flash.ops;
    k.m.soc.flash.cut_at = cut.map(|at| before + at);
    stores_a_set(f, &mut k, 60, moments);
    (k.m.soc.flash.ops - before, k.flash())
}

fn cut_everywhere(f: &Files, name: &str, old: &[u8], moments: usize, r: &mut Report) {
    let (acts, new) = stores_again(f, old, moments, None);
    let (was, is) = (kept(old), kept(&new));
    r.expect(&format!("S10 {name}: a second store replaces the first in {acts} acts"), acts > 2 && was.contains_key(&1) && is.contains_key(&1) && was[&1].1 != is[&1].1 && was.keys().eq(is.keys()));
    let table = table_in_memory(f, old);
    r.expect(&format!("S10 {name}: the firmware's own table of places is found at {table:x?}"), table.is_some());
    let Some(table) = table else { return };
    if acts == 0 { return; }
    let ends: Vec<(u32, bool, bool, bool)> = in_turn(acts as usize, |at| {
            let at = at as u32 + 1;
            let (_, flash) = stores_again(f, old, moments, Some(at));
            let mut w = Watch::on(f, &f.ours, Some(&flash));
            w.wait(4000);
            let taken = taken_by_ours(&mut w.k, table);
            let fine = w.sounds() && w.restarts == 0 && w.downloads == 0 && w.ops() == 0;
            let after = w.k.flash();
            let there = taken.get(&1).map(|p| p.1.clone());
            let outside = after[..PLACES_AT.start] == old[..PLACES_AT.start] && after[PLACES_AT.end..] == old[PLACES_AT.end..];
            let neighbours = was.iter().filter(|(place, _)| **place != 1).all(|(place, had)| taken.get(place) == Some(had));
            (at, there.as_ref() == Some(&was[&1].1), there.as_ref() == Some(&is[&1].1), fine && outside && neighbours)
    });
    let wrong: Vec<_> = ends.iter().filter(|(_, was, is, fine)| !(*was || *is) || !fine).collect();
    r.expect(&format!("S10 {name}: the power cut in each of {acts} acts of STORE: the old set {} times, the new one {} times, the start after it writes nothing and nothing outside changed; wrong {wrong:?}", ends.iter().filter(|e| e.1).count(), ends.iter().filter(|e| e.2).count()), wrong.is_empty() && ends.iter().any(|e| e.1));
    let mut spoiled = old.to_vec();
    for s in spoiled[PLACES_AT].chunks_mut(SECTOR) { if word(s, 0) == MAGIC { s[HEAD + 1] ^= 1; } }
    r.expect("S11 a set with one wrong bit is not taken by the reader of this check", !kept(&spoiled).contains_key(&1));
}

pub fn dump(f: &Files, base: &[u8], r: &mut Report) {
    let sound = stored(f, base, 5, (7, 20));
    let all = stored(f, &sound, 5, (7, -20));
    let places = kept(&all);
    r.expect(&format!("a real store of this package: places {:?}, layout {}", places.keys(), all[PLACES_AT][18]), places.contains_key(&1));
    std::fs::write(format!("{}/places.bin", f.symbols), &all[PLACES_AT]).unwrap();
}

pub fn old_layouts(f: &Files, base: &[u8], r: &mut Report) {
    let noise = |salt: usize, n: usize| -> Vec<u8> { (0..n).map(|i| ((i + salt) * 197 >> 3) as u8).collect() };
    let mut stores: Vec<(String, Vec<u8>)> = [1u8, 2, 3, 5].iter().map(|&l| (format!("sectors of layout {l}: start, set of three, sound, pairing"), [
        sector(l, 9, 0, 5, 0, 1, &noise(1, 700)), sector(l, 8, 1, 4, 0, 3, &noise(2, SECTOR - HEAD)), sector(l, 8, 1, 4, 1, 3, &noise(3, SECTOR - HEAD)), sector(l, 8, 1, 4, 2, 3, &noise(4, 1200)),
        sector(l, 7, 2, 1, 0, 1, &noise(5, 60)), sector(l, 6, 7, 6, 0, 1, &noise(6, 120)), vec![0xFF; 3 * SECTOR]].concat())).collect();
    for old in std::env::var("OLD_PLACES").unwrap_or_default().split(',').filter(|p| !p.is_empty()) { stores.push((format!("the real store of {}", std::path::Path::new(old).parent().unwrap().file_name().unwrap().to_string_lossy()), std::fs::read(old).unwrap())); }
    for (name, left) in stores {
        let layout = left[18];
        let mut flash = base.to_vec();
        flash[PLACES_AT].copy_from_slice(&left);
        let mut k = Keyboard::on(&f.ours, "old layout", &f.out, false, Some(&flash));
        k.wait(5000);
        let before = k.m.soc.flash.ops;
        k.picture(&format!("after the start over layout {layout}"));
        r.expect(&format!("S25 {name}: the start writes nothing, {before} acts"), k.flash()[PLACES_AT] == left);
        k.forget();
        k.key(20, true);
        k.wait(300);
        k.key(20, false);
        r.expect(&format!("S25 {name}: it starts and a key sounds"), k.loudest() > 200);
        k.wait(2000);
        k.button(GLOBE, true);
        k.wait(500);
        k.key(9, true);
        k.wait(60);
        k.key(9, false);
        k.button(GLOBE, false);
        k.wait(2500);
        k.picture(&format!("place 1 asked for over layout {layout}"));
        k.forget();
        k.key(22, true);
        k.wait(300);
        k.key(22, false);
        r.expect(&format!("S25 {name}: asked for, it is left out and the keys go on"), k.loudest() > 200);
        k.wait(2000);
        stores_a_set(f, &mut k, 5, 3);
        let after = k.flash();
        let ours: Vec<u8> = after[PLACES_AT].chunks(SECTOR).filter(|s| word(s, 0) == MAGIC && s[18] != layout).map(|s| s[14]).collect();
        r.expect(&format!("S25 {name}: a new set goes into place 1, sectors of ours for places {ours:?}"), ours.contains(&1));
        let mut again = Keyboard::on(&f.ours, "old layout, again", &f.out, false, Some(&after));
        again.wait(5000);
        again.forget();
        again.key(20, true);
        again.wait(300);
        again.key(20, false);
        r.expect(&format!("S25 {name}: it starts again and sounds"), again.loudest() > 200 && again.flash()[PLACES_AT] == after[PLACES_AT]);
    }
}

struct Spots { bring: u32, store: u32, full: u32, notes: u32, choice: u32, places: [i16; 2], what: u32, start: u8, stopped: u32 }

fn spots(f: &Files) -> Option<Spots> {
    let text = std::fs::read_to_string(format!("{}/spots.txt", f.symbols)).ok()?;
    let n: Vec<u32> = text.split_whitespace().map(|n| n.parse().unwrap()).collect();
    let from = symbol(&f.symbols, "instrument")?;
    Some(Spots { bring: from + n[0], store: from + n[1], full: from + n[2], notes: from + n[3], choice: from + n[4], places: [n[5] as i16, n[6] as i16], what: from + n[7], start: n[8] as u8, stopped: from + n[9] })
}

fn until(k: &mut Keyboard, at: u32, wanted: impl Fn(u8) -> bool, most_ms: u64) -> Option<u64> {
    let from = k.microseconds();
    while k.microseconds() < from + most_ms * 1000 {
        if wanted(k.m.soc.read8(at)) { return Some(k.microseconds() - from); }
        k.wait(1);
    }
    None
}

fn runs(k: &mut Keyboard, at: &Spots, wanted: bool) { if (k.m.soc.read8(at.stopped) == 0) != wanted { k.tap(PLAY); } }

thread_local! { static PROFILE: std::cell::Cell<bool> = const { std::cell::Cell::new(false) }; static SAMPLES: std::cell::RefCell<Vec<(u64, u32, u8, u64)>> = const { std::cell::RefCell::new(Vec::new()) }; }

fn loads(k: &mut Keyboard, at: &Spots, place: usize) -> (Option<u64>, u64, u32) {
    for (n, b) in at.places[place - 1].to_le_bytes().iter().enumerate() { k.m.soc.write8(at.choice + n as u32, *b); }
    k.button(GLOBE, true);
    k.wait(500);
    let missed = k.starved();
    k.act(fm1_soc::Action::Vel { us: 8000 });
    k.act(fm1_soc::Action::Key { id: 9, down: true });
    if PROFILE.with(|p| p.get()) {
        let until_us = k.microseconds() + 200_000;
        while k.microseconds() < until_us {
            k.m.run(150).unwrap();
            let sample = (k.microseconds(), k.m.cpu.pc, k.m.soc.read8(at.bring), k.m.soc.periph.cycles);
            SAMPLES.with(|s| s.borrow_mut().push(sample));
        }
        return (Some(1), k.starved() - missed, 1 << 20);
    }
    let took = until(k, at.bring, |s| s != 0, 500).and_then(|_| until(k, at.bring, |s| s == 0, 8000));
    let missed = k.starved() - missed;
    k.key(9, false);
    k.button(GLOBE, false);
    k.wait(1500);
    let notes = u16::from_le_bytes([k.m.soc.read8(at.notes), k.m.soc.read8(at.notes + 1)]) as u32;
    (took, missed, notes)
}

pub fn times(f: &Files, base: &[u8], r: &mut Report) {
    let Some(at) = spots(f) else { r.expect("S37 spots.txt is there", false); return };
    let mut seen = 0;
    let mut names: Vec<String> = std::fs::read_dir(&f.symbols).unwrap().filter_map(|e| e.unwrap().file_name().into_string().ok()).filter(|n| n.starts_with("large-") && n.ends_with(".bin")).collect();
    names.sort();
    for name in names {
        let left = std::fs::read(format!("{}/{name}", f.symbols)).unwrap();
        let of: Vec<u32> = name[6..name.len() - 4].split('-').map(|n| n.parse().unwrap()).collect();
        let parts = format!("{} moves in {}", of[1], of[0]);
        seen += 1;
        let mut flash = base.to_vec();
        flash[PLACES_AT].copy_from_slice(&left);
        let beside = kept(&flash).contains_key(&2);
        for (chip, times) in [("a usual chip", FlashTimes::TYPICAL), ("the slowest chip", FlashTimes::SLOWEST)] {
            if beside || of[0] > 0 { continue; }
            if chip != "a usual chip" && of[0] < 6 { continue; }
            let mut k = Keyboard::on(&f.ours, "times", &f.out, true, Some(&flash));
            k.m.soc.make_real(Reality::default(), Some(times));
            k.wait(5000);
            let (took, missed, notes) = loads(&mut k, &at, 1);
            println!("  S37 {parts} sectors, {chip}: loading at rest takes {:?} ms, {missed} halves missed, {notes} notes there", took.map(|t| t as f32 / 1000.0));
            r.expect(&format!("S37 {parts} sectors, {chip}: loaded at rest without a missed block"), took.is_some() && missed == 0 && notes > 0);
            let missed = k.starved();
            runs(&mut k, &at, true);
            k.forget();
            k.wait(8000);
            let (missed, loud) = (k.starved() - missed, k.loudest());
            r.expect(&format!("S37 {parts} sectors, {chip}: it is heard, {loud}"), loud > 200);
            runs(&mut k, &at, false);
            k.wait(4000);
            println!("  S37 {parts} sectors, {chip}: loaded at rest, then playing for 8 s: {missed} halves missed");
            r.expect(&format!("S37 {parts} sectors, {chip}: plays without a missed block"), missed == 0);
            k.both(OCTAVE_DOWN, OCTAVE_UP, 1300);
            k.knob(0, 90);
            k.wait(3000);
            k.button(OCTAVE_UP, true);
            k.wait(1400);
            k.button(OCTAVE_UP, false);
            k.wait(6000);
            let gone = !kept(&k.flash()).contains_key(&1);
            r.expect(&format!("S37 {parts} sectors, {chip}: emptied by hand"), gone);
            k.both(OCTAVE_DOWN, OCTAVE_UP, 1300);
            k.wait(1500);
            let ops = k.m.soc.flash.ops;
            k.act(fm1_soc::Action::Key { id: fm1_soc::smk::BTN0 + OCTAVE_UP, down: true });
            let took = until(&mut k, at.store, |s| s == 2, 500).and_then(|_| until(&mut k, at.store, |s| s != 2, 20_000));
            let (state, full) = (k.m.soc.read8(at.store), k.m.soc.read8(at.full));
            k.button(OCTAVE_UP, false);
            k.wait(1500);
            println!("  S37 {parts} sectors, {chip}: STORE takes {:?} ms, state {state}, full {full}, {} acts", took.map(|t| t as f32 / 1000.0), k.m.soc.flash.ops - ops);
            r.expect(&format!("S37 {parts} sectors, {chip}: stored again"), took.is_some() && kept(&k.flash()).contains_key(&1));
        }
        if !beside { continue; }
        let mut k = Keyboard::on(&f.ours, "times playing", &f.out, true, Some(&flash));
        k.wait(5000);
        let (small, _, had) = loads(&mut k, &at, 2);
        runs(&mut k, &at, true);
        for key in [20, 24, 27, 31, 34] { k.key(key, true); }
        k.wait(3000);
        k.forget();
        k.wait(500);
        let loud = k.loudest();
        let most = |k: &mut Keyboard, part: u32| -> Option<u32> { symbol(&f.symbols, "instrument_cost").map(|at| { let mut word = [0u8; 4]; for (n, b) in word.iter_mut().enumerate() { *b = k.m.soc.read8(at + 4 * (1 + part) + n as u32); k.m.soc.write8(at + 4 * (1 + part) + n as u32, 0); } u32::from_le_bytes(word) / 24 }) };
        let usual = (most(&mut k, 7), most(&mut k, 8));
        let hands = symbol(&f.symbols, "hands_cost").unwrap();
        let word_at = |k: &mut Keyboard, at: u32| u32::from_le_bytes([0, 1, 2, 3].map(|n| k.m.soc.read8(at + n)));
        let clear = |k: &mut Keyboard| for n in 0..(14 * 4 + 1) * 4 { k.m.soc.write8(hands + n, 0); };
        println!("  LAB before: most {:?}", (0..14).map(|n| word_at(&mut k, hands + 4 * n) / 24).collect::<Vec<_>>());
        clear(&mut k);
        PROFILE.with(|p| p.set(true));
        let (took, missed, notes) = loads(&mut k, &at, 1);
        PROFILE.with(|p| p.set(false));
        println!("  LAB while: most {:?} worst {:?}", (0..14).map(|n| word_at(&mut k, hands + 4 * n) / 24).collect::<Vec<_>>(), (28..42).map(|n| word_at(&mut k, hands + 4 * n) / 24).collect::<Vec<_>>());
        let table: Vec<(u32, String)> = { let mut t: Vec<(u32, String)> = std::fs::read_to_string(format!("{}/symbols.txt", f.symbols)).unwrap_or_default().lines().filter_map(|l| { let w: Vec<&str> = l.split_whitespace().collect(); if w.len() < 4 { return None; } u32::from_str_radix(w[0], 16).ok().map(|a| (a, w[w.len() - 1].to_string())) }).collect(); t.sort(); t };
        SAMPLES.with(|all| {
            let all = all.borrow();
            let mut last = 3u8;
            let mut ends = Vec::new();
            for (n, s) in all.iter().enumerate() { if s.2 != last { ends.push((n, last, s.2)); last = s.2; } }
            println!("  LAB {} samples, state changes {:?}", all.len(), ends.iter().map(|e| (all[e.0].0, e.1, e.2)).collect::<Vec<_>>());
            for (n, was, is) in ends.iter().filter(|e| e.1 == 3 || e.1 == 2) {
                let end = all[*n].0;
                let mut sums: BTreeMap<String, u64> = BTreeMap::new();
                for w in all.windows(2) { if w[1].0 <= end && end - w[1].0 < 1100 { let at = w[0].1; let k = table.partition_point(|t| t.0 <= at); *sums.entry(if k > 0 { table[k - 1].1.clone() } else { format!("{at:x}") }).or_default() += w[1].3 - w[0].3; } }
                let mut list: Vec<_> = sums.into_iter().collect();
                list.sort_by_key(|x| std::cmp::Reverse(x.1));
                println!("  LAB {was} to {is}, the 1100 us before: {:?}", list.iter().take(24).map(|x| format!("{} {}", x.0, x.1 / 320)).collect::<Vec<_>>());
            }
        });
        SAMPLES.with(|s| s.borrow_mut().clear());
        let longest = (most(&mut k, 7), most(&mut k, 8));
        println!("  S37 {parts} sectors: the longest block, whole and hands: {usual:?} us before, {longest:?} us while it loads");
        println!("  S37 {parts} sectors while a small set plays and five keys are held: {:?} ms, {missed} halves missed, notes {had} then {notes}, loudest before {loud}", took.map(|t| t as f32 / 1000.0));
        r.expect(&format!("S37 {parts} sectors loaded while it plays without a missed block"), small.is_some() && took.is_some() && missed == 0 && loud > 200 && notes > had);
        let missed = k.starved();
        k.wait(8000);
        let missed = k.starved() - missed;
        println!("  S37 {parts} sectors playing for 8 s afterwards, five keys held: {missed} halves missed");
        r.expect(&format!("S37 {parts} sectors play on with five keys held without a missed block"), missed == 0);
    }
    r.expect("S37 the largest sets were there to load", seen >= 5);
}

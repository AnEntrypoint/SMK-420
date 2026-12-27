use crate::{in_turn, stream, Files};
use fm1_core::Bus;
use fm1_soc::fwsc;
use smk37::keyboard::*;
use smk37::Report;
use std::ops::Range;
use std::panic::{catch_unwind, AssertUnwindSafe};

pub const BODY: Range<usize> = 0x4000..0x9D000;
const STORE: Range<usize> = 0x9D000..0xBB000;
const STAGING: Range<usize> = 0xBB000..0xC0000;
const PAIRING: Range<usize> = 0xC0000..0xC1000;
const CALIBRATION: Range<usize> = 0xC1000..0xC2000;
pub const RECORD: Range<usize> = 0xC1000..0xC122C;
const SETTINGS: Range<usize> = 0xC2000..0xC3000;
pub const MAKERS_DATA: Range<usize> = 0xC2000..0xEB000;
pub const MARK_SECTOR: Range<usize> = 0xEA000..0xEB000;
const MARK: Range<usize> = 0xEAFF8..0xEB000;
const COPY: usize = 0xFF000;
pub const KEPT: [(&str, Range<usize>); 6] = [("boot loader", 0..0x4000), ("pairing", PAIRING), ("calibration", CALIBRATION), ("V016's data and mark", MAKERS_DATA), ("sounds", 0xF4000..0xFE000), ("last sector", COPY..0x100000)];
const LEFT_IN_RAM: Range<u32> = 0x01C7FD80..0x01C7FE00;
const LOADER_HOME: u32 = 0x01C0A800;
const FIRST_START_MS: u64 = 8000;

fn crc(bytes: &[u8]) -> u16 {
    bytes.iter().fold(0u16, |c, &b| (0..8).fold(c ^ (b as u16) << 8, |c, _| if c & 0x8000 != 0 { c << 1 ^ 0x1021 } else { c << 1 }))
}

pub fn own_record(flash: &mut [u8]) {
    flash[CALIBRATION].fill(0xFF);
    fwsc::smk_trim_fill_defaults(flash);
    for at in (0xC1008..0xC1224).step_by(2) {
        let value = u16::from_le_bytes([flash[at], flash[at + 1]]) + 3;
        flash[at..at + 2].copy_from_slice(&value.to_le_bytes());
    }
    flash[0xC1000..0xC1008].fill(0);
}

pub fn home(f: &Files) -> Vec<u8> {
    let mut k = Keyboard::on(&f.stock, "V016 for the first time", &f.out, false, None);
    k.wait(FIRST_START_MS);
    let mut flash = starts(f, &k.flash());
    assert_eq!(&flash[MARK], b"usrdata\0", "V016 has not set up its data area");
    assert!(flash[PAIRING].iter().any(|&b| b != 0xFF), "V016 has not written its own pairing record");
    own_record(&mut flash);
    for (at, value) in [(0xC2060, 0x0123u16), (0xC2080, 0x0217)] { flash[at..at + 2].copy_from_slice(&value.to_le_bytes()); }
    flash
}

pub fn layout(package: &[u8], home: &[u8]) -> Vec<u8> {
    let mut flash = home.to_vec();
    flash[BODY].copy_from_slice(&Keyboard::on(package, "layout", ".", false, None).flash()[BODY]);
    flash[STORE].fill(0xFF);
    flash[STAGING].fill(0xFF);
    flash
}

fn the_other_boot_loader_starts(flash: &mut [u8]) -> &'static str {
    let has_record = &flash[0xC1224..0xC122C] == b"trimdat\0";
    let head = [&b"TRIMCOPY"[..], &0xC1000u32.to_le_bytes(), &0x22Cu16.to_le_bytes()].concat();
    let copy = COPY + 16..COPY + 16 + 0x22C;
    let sum = crc(&flash[copy.clone()]).to_le_bytes();
    let has_copy = flash[COPY..COPY + 14] == head[..] && flash[COPY + 14..COPY + 16] == sum;
    if !has_copy && has_record && flash[COPY..copy.end].iter().all(|&b| b == 0xFF) {
        flash.copy_within(RECORD, copy.start);
        let sum = crc(&flash[copy]).to_le_bytes();
        flash[COPY..COPY + 14].copy_from_slice(&head);
        flash[COPY + 14..COPY + 16].copy_from_slice(&sum);
        return "copies the record";
    }
    if !has_record && has_copy {
        flash[CALIBRATION].fill(0xFF);
        flash.copy_within(copy, RECORD.start);
        return "brings the record back";
    }
    "does nothing"
}

pub fn apart(was: &[u8], now: &[u8]) -> String {
    let told: Vec<String> = KEPT.iter().filter_map(|(name, span)| {
        let at: Vec<usize> = span.clone().filter(|&i| was[i] != now[i]).collect();
        let (first, last) = (at.first()?, at.last()?);
        let blank = at.iter().all(|&i| now[i] == 0xFF);
        Some(format!("{name} {} bytes {first:05x}..{last:05x}{}", at.len(), if blank { " all blank now" } else { "" }))
    }).collect();
    if told.is_empty() { "nothing kept changed".into() } else { told.join("; ") }
}

pub fn starts(f: &Files, flash: &[u8]) -> Vec<u8> {
    let mut k = Keyboard::on(&f.stock, "V016", &f.out, false, Some(flash));
    k.wait(FIRST_START_MS);
    k.flash()
}

fn same(a: &[u8], b: &[u8], span: Range<usize>) -> bool { a[span.clone()] == b[span] }

fn two_starts(f: &Files, name: &str, flash: &[u8], keeps: bool, r: &mut Report) {
    let first = starts(f, flash);
    let second = starts(f, &first);
    println!("  {name}: first start: {}", apart(flash, &first));
    println!("  {name}: second start: {}", apart(&first, &second));
    if keeps {
        r.expect(&format!("K1 {name}: pairing and calibration stay through two starts of V016"), same(flash, &first, PAIRING.start..CALIBRATION.end) && same(flash, &second, PAIRING.start..CALIBRATION.end));
    } else {
        r.expect(&format!("K2 {name}: V016's start is seen to lose the calibration"), first[RECORD].iter().all(|&b| b == 0xFF) && !same(flash, &second, RECORD));
    }
    let mut guarded = flash.to_vec();
    let mut told = vec![the_other_boot_loader_starts(&mut guarded)];
    for _ in 0..2 {
        guarded = starts(f, &guarded);
        told.push(the_other_boot_loader_starts(&mut guarded));
    }
    println!("  {name}: with the rule of the other boot loader, rebuilt from its specification: {told:?}; {}", apart(flash, &guarded));
    r.expect(&format!("K3 {name}: with that rule the record is back before the third start"), same(flash, &guarded, RECORD));
}

pub fn data_of_others(f: &Files, r: &mut Report) {
    let own = home(f);
    two_starts(f, "its own data", &own, true, r);
    let changed = |change: &dyn Fn(&mut Vec<u8>)| { let mut flash = own.clone(); change(&mut flash); flash };
    let foreign = |flash: &mut Vec<u8>, to: usize| {
        flash[STORE].fill(0xFF);
        for (i, b) in flash[MAKERS_DATA.start..to].iter_mut().enumerate() { *b = (i * 37 >> 3) as u8; }
        flash[SETTINGS.start..SETTINGS.start + 4].copy_from_slice(b"FELU");
    };
    two_starts(f, "only the mark missing", &changed(&|x| x[MARK].fill(0xFF)), false, r);
    two_starts(f, "0xC2000 to 0xEAFFF blank", &changed(&|x| x[MAKERS_DATA].fill(0xFF)), false, r);
    two_starts(f, "FELU data, no mark, 0x9D000 blank", &changed(&|x| { foreign(x, MARK_SECTOR.start); x[MARK_SECTOR].fill(0xFF); }), false, r);
    two_starts(f, "FELU data under a standing mark", &changed(&|x| foreign(x, MARK_SECTOR.start)), true, r);
    let mut worst = own.clone();
    worst[0xE0000..0xE3000].fill(0);
    worst[MARK].fill(0xFF);
    let (after, clean) = (starts(f, &worst), starts(f, &changed(&|x| x[MAKERS_DATA].fill(0xFF))));
    println!("  data left at 0xE0000 to 0xE2FFF, no mark: V016's fresh data area is {}", if same(&after, &clean, MAKERS_DATA) { "as after a blank one" } else { "damaged by what was left" });
}

pub fn signs(f: &Files, flash: &[u8]) -> [bool; 4] {
    let seen = std::cell::Cell::new([false; 4]);
    let _ = catch_unwind(AssertUnwindSafe(|| {
        let mut k = Keyboard::on(&f.stock, "signs", &f.out, false, Some(flash));
        let mut now = [false; 4];
        k.wait(FIRST_START_MS);
        now[0] = k.m.soc.lcd.fb.iter().filter(|&&p| p != 0).count() > 1000;
        seen.set(now);
        now[1] = !k.asks_who().is_empty();
        seen.set(now);
        k.forget();
        k.key(20, true);
        k.wait(300);
        now[2] = k.notes().iter().any(|m| m[0] & 0xF0 == 0x90);
        seen.set(now);
        k.key(20, false);
        k.tap(PATCH);
        k.wait(500);
        k.forget();
        k.key(20, true);
        k.wait(500);
        now[3] = k.loudest() > 200;
        seen.set(now);
    }));
    seen.get()
}

pub fn signs_of_life(f: &Files, r: &mut Report) {
    let own = home(f);
    let whole = signs(f, &own);
    r.expect(&format!("K4 V016 shows a picture, answers, sends a note and sounds after PATCH: {whole:?}"), whole == [true; 4]);
    for at in [0x4000usize, 0x5000, 0xA000, 0x20000] {
        let mut damaged = own.clone();
        damaged[at..at + 0x1000].fill(0);
        let seen = signs(f, &damaged);
        println!("  V016 with the sector {at:05x} damaged: {seen:?}");
        if at == 0xA000 { r.expect("K5 V016 with its start code damaged shows none of them", seen == [false; 4]); }
    }
}

pub fn factory_reset(f: &Files, _: &mut Report) {
    let own = home(f);
    for clicks in [1, -1] {
        let mut k = Keyboard::on(&f.stock, "V016 reset", &f.out, false, Some(&own));
        k.wait(FIRST_START_MS);
        k.button(GLOBE, true);
        k.tap(OUT);
        k.button(GLOBE, false);
        k.wait(500);
        k.picture("asked");
        k.knob(7, clicks);
        k.wait(4000);
        k.picture("answered");
        let now = k.flash();
        println!("  GLOBE and Right, then knob 8 by {clicks}: {}", apart(&own, &now));
        println!("  the start after it: {}", apart(&now, &starts(f, &now)));
    }
}

struct Handed { flash: Vec<u8>, loader: Keyboard }

fn unpacked(flash: &[u8], at: usize) -> Vec<u8> {
    let word = |i: usize| u32::from_le_bytes(flash[i..i + 4].try_into().unwrap()) as usize;
    let (size, mut i, mut out) = (word(at + 0x24), at + 0x40, vec![]);
    while out.len() < size {
        let block = &flash[i + 8..i + 8 + word(i)];
        i += 8 + word(i);
        let mut p = 0;
        let length = |p: &mut usize, mut n: usize| {
            if n == 15 { loop { let b = block[*p] as usize; *p += 1; n += b; if b != 255 { break; } } }
            n
        };
        while p < block.len() {
            let token = block[p] as usize;
            p += 1;
            let plain = length(&mut p, token >> 4);
            out.extend(&block[p..p + plain]);
            p += plain;
            if p >= block.len() { break; }
            let back = block[p] as usize | (block[p + 1] as usize) << 8;
            p += 2;
            for _ in 0..length(&mut p, token & 15) + 4 { out.push(out[out.len() - back]); }
        }
    }
    out
}

fn hands_over(mut from: Keyboard, at: usize) -> Handed {
    let flash = from.flash();
    let left: Vec<u8> = LEFT_IN_RAM.map(|i| from.m.soc.read8(i)).collect();
    let word = |i: usize| u32::from_le_bytes(flash[i..i + 4].try_into().unwrap());
    let mut loader = Keyboard::loader(&unpacked(&flash, at), &flash, "loader");
    for (i, &b) in left.iter().enumerate() { loader.m.soc.write8(LEFT_IN_RAM.start + i as u32, b); }
    let (context, clock) = (LOADER_HOME - 0x200, LOADER_HOME - 0x180);
    for i in 0..0x200 { loader.m.soc.write8(context + i, 0); }
    let key = fwsc::flash_key(&flash).expect("the chip's key") as u32;
    for (i, value) in [0x0200_0120, 0x4000, clock, key, 0, LEFT_IN_RAM.start + 8 + 40].into_iter().enumerate() { loader.m.soc.write32(context + 4 * i as u32, value); }
    for (i, value) in [0, 24_000_000, 360_000_000].into_iter().enumerate() { loader.m.soc.write32(clock + 4 * i as u32, value); }
    loader.m.cpu.sp = context - 0x100;
    loader.m.cpu.user = true;
    loader.m.cpu.regs[0] = context;
    loader.m.cpu.regs[1] = word(at + 4).wrapping_add(word(at + 8));
    println!("  handed over: the 128 bytes left in RAM, a stream at {:x} of {:x} bytes", word(at + 4), word(at + 8));
    Handed { flash, loader }
}

fn record_at(flash: &[u8], at: usize) -> bool {
    let kept = u16::from_le_bytes([flash[at], flash[at + 1]]);
    flash[at + 6..at + 8] == [0x41, 0x54] && kept != 0 && kept == crc(&flash[at + 2..at + 80])
}

fn watched(k: &mut Keyboard) { for (_, span) in KEPT { k.guard(span.start, span.end); } }

pub fn installs(f: &Files, name: &str, from: &[u8], flash: &[u8], package: &[u8], confirms: bool, r: &mut Report) -> Option<Vec<u8>> {
    let mut k = Keyboard::on(from, name, &f.out, false, Some(flash));
    k.wait(5000);
    let started = k.flash();
    watched(&mut k);
    k.confirms = confirms;
    let end = k.serve_update(&stream(package), 60);
    let staged = k.flash();
    let written: Vec<String> = (0..started.len()).step_by(4096).filter(|&at| started[at..at + 4096] != staged[at..at + 4096]).map(|at| format!("{at:05x}")).collect();
    r.expect(&format!("K6 {name}: staging ends with {end:x?}, writes {written:?} and touches nothing kept, {:05x?}", k.touched), k.touched.is_empty());
    let Ok(at) = end else { return None };
    if at == 0 { return None; }
    let Handed { flash, loader: mut k } = hands_over(k, at);
    watched(&mut k);
    let end = catch_unwind(AssertUnwindSafe(|| k.serve_update(&stream(package), 240)));
    if end.is_err() { println!("  {name}: the loader halted at {:08x}, rets {:08x}, sp {:08x}, registers {:08x?}", k.m.cpu.pc, k.m.cpu.rets, k.m.cpu.sp, k.m.cpu.regs); }
    let whole = matches!(end, Ok(Ok(0)));
    r.expect(&format!("K7 {name}: the loader ends the installation"), whole);
    r.expect(&format!("K8 {name}: no write on the way touches anything kept, {:05x?}; {}", k.touched, apart(&flash, &k.flash())), k.touched.is_empty());
    let done = k.flash();
    let wanted = Keyboard::on(package, "fresh", ".", false, None).flash();
    r.expect(&format!("K9 {name}: the application is the package's"), same(&done, &wanted, 0x4000..0x91000));
    let records: Vec<String> = (STORE.start + 0xF00..STORE.end).step_by(4096).filter(|&at| record_at(&flash, at)).map(|at| format!("{at:05x}")).collect();
    let lost: Vec<usize> = STORE.filter(|&at| done[at] != flash[at] && !((0xF00..0xF08).contains(&(at % 4096)) && done[at] == 0)).collect();
    r.expect(&format!("K29 {name}: the loader leaves the maker's settings as staging left them but for 8 bytes of a record, records there {records:?}, {} bytes changed from {:05x?}", lost.len(), lost.first()), lost.is_empty());
    whole.then_some(done)
}

fn ours_runs(f: &Files, flash: &[u8], r: &mut Report) -> Vec<u8> {
    let mut k = Keyboard::on(&f.ours, "ours", &f.out, false, Some(flash));
    watched(&mut k);
    k.wait(6000);
    for key in [0, 12, 20, 30] { k.key(key, true); k.wait(200); k.key(key, false); }
    k.pad(0, 700);
    k.pad(0, 0);
    k.knob(0, 3);
    k.fader(0, 300);
    k.wait(20_000);
    r.expect(&format!("K10 a run of ours leaves everything kept byte for byte, {:05x?}; {}", k.touched, apart(flash, &k.flash())), k.touched.is_empty() && KEPT.iter().all(|(_, span)| same(flash, &k.flash(), span.clone())));
    k.flash()
}

pub fn ours_leaves_it(f: &Files, r: &mut Report) {
    let own = home(f);
    ours_runs(f, &layout(&f.ours, &own), r);
}

pub fn there_and_back(f: &Files, r: &mut Report) {
    let own = home(f);
    let Some(new) = installs(f, "V016 to ours", &f.stock, &own, &f.ours, false, r) else { r.expect("K7 ours is installed from V016", false); return };
    r.expect(&format!("K8 from V016 to ours nothing kept changed: {}", apart(&own, &new)), KEPT.iter().all(|(_, span)| same(&own, &new, span.clone())));
    let left = ours_runs(f, &new, r);
    let mut written = left.clone();
    written[BODY].copy_from_slice(&own[BODY]);
    two_starts(f, "V016 written to 0x4000 to 0x9CFFF over ours", &written, true, r);
    written[MARK_SECTOR].fill(0xFF);
    two_starts(f, "the same after a build of ours that erased 0xEA000", &written, false, r);
}

pub fn way_back(f: &Files, r: &mut Report) {
    let own = home(f);
    let before = layout(&f.ours, &own);
    let mut k = Keyboard::on(&f.ours, "ours to V016", &f.out, false, Some(&before));
    watched(&mut k);
    k.wait(5000);
    k.confirms = true;
    let ops = k.m.soc.flash.ops;
    let end = k.serve_update(&stream(&f.stock), 60);
    k.wait(12_000);
    let answers = !k.asks_who().is_empty();
    r.expect(&format!("K11 ours refuses V016 as an update, writes nothing and answers afterwards: {end:x?}, {} writes, answers {answers}", k.m.soc.flash.ops - ops), !matches!(end, Ok(at) if at > 0) && k.m.soc.flash.ops == ops && k.flash() == before && answers);
}

pub fn damaged_mapping(f: &Files, _: &mut Report) {
    let own = home(f);
    let mut foreign = own.clone();
    for (i, b) in foreign[MAKERS_DATA.start..MARK_SECTOR.start].iter_mut().enumerate() { *b = (i * 37 >> 3) as u8; }
    let mut zeroed = own.clone();
    zeroed[MAKERS_DATA.start..MARK_SECTOR.start].fill(0);
    for (name, flash) in [("its own data", &own), ("foreign data under a standing mark", &foreign), ("zeros under a standing mark", &zeroed)] {
        let mut k = Keyboard::on(&f.stock, "mapping", &f.out, false, Some(flash));
        k.wait(FIRST_START_MS);
        let mut notes = vec![];
        for key in [0, 5, 12, 20, 31, 36] {
            k.forget();
            k.key(key, true);
            k.wait(100);
            notes.push(k.notes().iter().find(|m| m[0] & 0xF0 == 0x90).map(|m| m[1]));
            k.key(key, false);
        }
        k.tap(PATCH);
        k.wait(500);
        k.forget();
        k.key(20, true);
        k.wait(500);
        println!("  V016 with {name}: keys 1 6 13 21 32 37 send {notes:?}, loudest after PATCH {}", k.loudest());
    }
}

const WRITTEN: Range<usize> = 0x4000..0x100000;
const HEAD: usize = 0x4000;

fn in_order(head_last: bool) -> Vec<usize> {
    let all = WRITTEN.step_by(4096);
    if head_last { all.filter(|&at| at != HEAD).chain([HEAD]).collect() } else { all.collect() }
}

fn cut_at(before: &[u8], image: &[u8], order: &[usize], done: usize, head_last: bool) -> Vec<u8> {
    let mut flash = before.to_vec();
    if head_last { flash[HEAD..HEAD + 4096].fill(0xFF); }
    for &at in &order[..done] { flash[at..at + 4096].copy_from_slice(&image[at..at + 4096]); }
    if let Some(&at) = order.get(done) { flash[at..at + 4096].fill(0xFF); }
    flash
}

fn started_as_it_is(f: &Files, flash: &[u8]) -> (bool, Vec<u8>) {
    let mut k = Keyboard::on(&f.stock, "cut", &f.out, false, Some(flash));
    let runs = catch_unwind(AssertUnwindSafe(|| k.wait(3000))).is_ok();
    (runs, k.flash())
}

pub fn restore(f: &Files, r: &mut Report) {
    let image = home(f);
    let ours = layout(&f.ours, &image);
    let mut others = ours.clone();
    others[0xC0000..0xEB000].fill(0xFF);
    others[0xC2000..0xC2004].copy_from_slice(b"FELU");
    for (name, before) in [("over ours", &ours), ("over a firmware that took V016's data and mark", &others)] {
        let mut whole = before.clone();
        whole[WRITTEN].copy_from_slice(&image[WRITTEN]);
        let mut now = whole.clone();
        for _ in 0..2 { now = starts(f, &now); }
        r.expect(&format!("K12 a whole restore {name}: after two starts of V016 {}", apart(&image, &now)), KEPT.iter().all(|(_, span)| same(&image, &now, span.clone())));
        for head_last in [false, true] {
            let order = in_order(head_last);
            let tried: Vec<usize> = (0..=order.len()).filter(|&i| order.get(i).is_none_or(|&at| at >= 0x9C000 || at == HEAD || at % 0x10000 == 0)).collect();
            let (order, tried) = (&order, &tried);
            let mut lost: Vec<(usize, bool)> = in_turn(tried.len(), |at| {
                        let i = tried[at];
                        let flash = cut_at(before, &image, order, i, head_last);
                        let had = same(&flash, &image, RECORD);
                        let (runs, after) = started_as_it_is(f, &flash);
                        (had && !same(&after, &image, RECORD)).then(|| (order.get(i).copied().unwrap_or(0), runs))
            }).into_iter().flatten().collect();
            lost.sort();
            let places: Vec<String> = lost.iter().map(|(at, _)| format!("{at:05x}")).collect();
            if head_last {
                r.expect(&format!("K13 restore {name}, 0x4000 erased first and written last: of {} cuts, started as they are, these lose the calibration: {places:?}", tried.len()), lost.is_empty());
            } else {
                r.expect(&format!("K14 restore {name}, from 0x4000 upwards: of {} cuts, started as they are, these are seen to lose the calibration: {places:?}", tried.len()), !lost.is_empty());
                let worst = cut_at(before, &image, order, order.iter().position(|&at| at == MARK_SECTOR.start).unwrap(), false);
                let mut again = starts(f, &worst);
                r.expect("K14 the cut at 0xEA000 leaves V016 without its mark, and its start loses the calibration", !same(&again, &image, RECORD));
                again[WRITTEN].copy_from_slice(&image[WRITTEN]);
                let after = starts(f, &starts(f, &again));
                r.expect(&format!("K15 the restore repeated in full brings everything back: {}", apart(&image, &after)), KEPT.iter().all(|(_, span)| same(&image, &after, span.clone())));
            }
        }
    }
}

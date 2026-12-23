use fm1_core::watch::{self, Found, Object, RAM, SIZE};
use smk37::keyboard::Keyboard;
use smk37_audit::*;

const TOLD: [&str; 4] = ["", "written there, read here", "written by both", "read there, written here"];

fn main() {
    let a: Vec<String> = std::env::args().collect();
    let (package, folder, planted) = (std::fs::read(&a[1]).expect("package"), &a[2], a.iter().any(|x| x == "planted"));
    let ms: u64 = a[3].parse().unwrap();
    let all = symbols(folder);
    let mut k = Keyboard::on(&package, "watched", folder, false, None);
    k.m.soc.loop_skip.enabled = false;
    k.m.soc.radio_on();
    let present: Vec<bool> = (0..SIZE as u32).map(|i| k.m.soc.ram.read8(i) != 0).collect();
    let data = [".data", ".bss", ".pool", ".noinit", ".audio_scratch", ".dsp_tables"];
    let objects: Vec<Object> = all.iter().filter(|s| !s.code && s.length > 0 && data.contains(&s.section.as_str())).map(|s| Object { at: s.at, length: s.length, name: s.name.clone() }).collect();
    let bounds: Vec<(u32, u32)> = data.iter().filter_map(|d| {
        let of: Vec<_> = all.iter().filter(|s| !s.code && s.length > 0 && s.section == *d).collect();
        Some((of.iter().map(|s| s.at).min()?, of.iter().map(|s| s.at + s.length).max()?))
    }).collect();
    let worker = all.iter().find(|s| s.name == "audio_worker").map(|s| (s.at, s.at + s.length));
    println!("{} objects in {} areas; the cores meet in {worker:x?}", objects.len(), bounds.len());
    watch::start(objects, bounds, &worker.into_iter().collect::<Vec<_>>(), &present);
    let mut dice = Dice(7);
    k.wait(3000);
    k.m.soc.radio.central.connect(9, 247);
    random_playing(&mut k, &mut dice, ms);
    k.wait(500);
    println!("played {} ms, peak {}", k.microseconds() / 1000, k.loudest());
    let w = watch::watch();
    let code = |pc: u32| named(&all, pc, true);
    let object = |at: u32| named(&all, at, false);
    let mut names: Vec<String> = vec![];
    let list = |title: &str, found: Vec<(String, Found)>| {
        println!("== {title}: {}", found.len());
        let mut found = found;
        found.sort_by(|x, y| y.1.count.cmp(&x.1.count).then(x.0.cmp(&y.0)));
        for (what, f) in found.iter().take(150) { println!("  {:9} times {what} at {}, called from {}", f.count, object(f.at), code(f.caller)); }
    };
    let unknown: Vec<_> = w.unknown.iter().map(|(&pc, &f)| (code(pc), f)).collect();
    let races: Vec<_> = w.races.iter().map(|(&(there, here), &f)| (format!("{} <> {} ({})", code(there), code(here), TOLD[f.other as usize]), f)).collect();
    let lost: Vec<_> = w.lost.iter().map(|(&(load, cut), &f)| (format!("{} cut by {}", code(load), code(cut)), f)).collect();
    let outside: Vec<_> = w.outside.iter().map(|(&(pc, write), &f)| (format!("{} {}", if write { "WRITE" } else { "read" }, code(pc)), f)).collect();
    let across: Vec<_> = w.across.iter().map(|(&(pc, write), &f)| (format!("{} {} from {}", if write { "WRITE" } else { "read" }, code(pc), object(f.other)), f)).collect();
    for (title, found) in [("unset", &unknown), ("race", &races), ("lost", &lost), ("beyond", &across)] {
        let hit = match title { "unset" => "planted_unset", "race" => "planted_race", "lost" => "planted_loses", _ => "planted_beyond" };
        if found.iter().any(|(what, _)| what.contains(hit)) || (title == "beyond" && outside.iter().any(|(what, _)| what.contains(hit))) { names.push(title.into()); }
    }
    list("read before anything was put there", unknown);
    list("both cores without an order", races);
    list("an interrupt changed it between load and store", lost);
    list("outside every object", outside);
    list("ran on from one object into the next", across);
    for core in 0..2 {
        let (mut whole, mut touched, mut functions, mut entered) = (0u64, 0u64, 0, 0);
        let mut never: Vec<(u32, String)> = vec![];
        for s in all.iter().filter(|s| s.code && s.length > 0) {
            let base = if s.at >= watch::FLASH { (s.at - watch::FLASH) as usize / 2 } else if s.at >= RAM { SIZE / 2 + (s.at - RAM) as usize / 2 } else { continue };
            let Some(steps) = w.ran[core].get(base..base + s.length as usize / 2) else { continue };
            let ran = steps.iter().filter(|&&n| n > 0).count() as u64;
            whole += s.length as u64 / 2;
            touched += ran;
            functions += 1;
            if ran > 0 { entered += 1; } else { never.push((s.length, s.name.clone())); }
        }
        println!("== core {core}: {entered} of {functions} functions entered, {touched} instructions of {whole} halfwords of code");
        never.sort_by(|x, y| y.cmp(x));
        if core == 0 { println!("  never entered by core 0: {}", never.iter().take(120).map(|(n, s)| format!("{s} {n}")).collect::<Vec<_>>().join(", ")); }
    }
    let mut unmodelled: Vec<String> = k.m.soc.unknown_accesses().iter().map(|u| format!("{} {:#07x}", if u.is_write { "write" } else { "read" }, u.addr)).collect();
    unmodelled.sort();
    unmodelled.dedup();
    println!("== registers this emulator does not know: {}", unmodelled.join(", "));
    if planted {
        println!("== planted faults seen: {names:?}");
        std::process::exit((names.len() < 4) as i32);
    }
}

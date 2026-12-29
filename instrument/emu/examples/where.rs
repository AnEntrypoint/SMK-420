mod fit {
    #![allow(dead_code)]
    include!("../src/bin/fit.rs");

    use std::collections::HashMap;

    struct Names(Vec<(u32, u32, String)>);

    impl Names {
        fn read(folder: &str) -> Names {
            let text = std::fs::read_to_string(format!("{folder}/symbols.txt")).unwrap();
            let mut places: Vec<_> = text.lines().filter_map(|l| {
                let w: Vec<_> = l.split_whitespace().collect();
                let from = u32::from_str_radix(w.first()?, 16).ok()?;
                let long = u32::from_str_radix(w.get(w.len().checked_sub(2)?)?, 16).ok()?;
                (long > 0).then(|| (from, long, w[w.len() - 1].to_string()))
            }).collect();
            places.sort();
            Names(places)
        }
        fn of(&self, at: u32) -> String {
            let n = self.0.partition_point(|p| p.0 <= at);
            if n == 0 { return format!("{at:08x}"); }
            let p = &self.0[n - 1];
            if at < p.0 + p.1 { p.2.clone() } else { format!("{:08x} past {}", at, p.2) }
        }
        fn line(&self, at: u32) -> String {
            let first = self.0.partition_point(|p| p.0 + p.1 <= at);
            let inside: Vec<_> = self.0[first..].iter().take_while(|p| p.0 < at + 64).map(|p| p.2.as_str()).collect();
            if inside.is_empty() { self.of(at) } else { inside.join("+") }
        }
    }

    struct Block { took: f64, parts: Vec<f64>, spent: HashMap<String, u64>, missed: Vec<(u64, u64)>, pcs: HashMap<u32, u64>, serial: HashMap<String, u64>, serial_pcs: HashMap<u32, u64> }

    pub fn probe() {
        let a: Vec<String> = std::env::args().collect();
        let package = std::fs::read(&a[1]).expect("package");
        let (pictures, folder, out) = (&a[2], &a[3], &a[4]);
        let names = Names::read(folder);
        let cost = symbol(folder, "instrument_cost").expect("instrument_cost");
        let entry = symbol(folder, "instrument_block").expect("instrument_block");
        let jobs = symbol(folder, "jobs").expect("jobs");
        let mut timeline = String::new();
        let most_whole = cost + 4 + 4 * NAMES.iter().position(|n| *n == "whole").unwrap() as u32;
        let mut k = Keyboard::on(&package, "where", pictures, true, None);
        k.wait(2500);
        for channel in 0..5u8 { for control in [91, 93, 71, 75] { k.send(&[0xB0 | channel, control, 90]); } }
        k.wait(200);
        move_everything(&mut k);
        for i in 0..1 + 2 * NAMES.len() as u32 { for b in 0..4 { k.m.soc.write8(cost + i * 4 + b, 0); } }
        k.forget();
        let played_from = k.m.soc.periph.audio.len();
        k.m.soc.miss_hist = Some(Default::default());
        let hz = k.m.soc.periph.hz as f64;
        let mut blocks: Vec<Block> = vec![];
        let mut inside: Option<(u32, HashMap<u64, u64>, HashMap<String, u64>)> = None;
        let (mut began_at, mut seen, mut events) = (0u64, [0u32; 5], String::new());
        let mut pcs: HashMap<u32, u64> = HashMap::new();
        let (mut released, mut serial, mut serial_pcs) = (0u8, HashMap::<String, u64>::new(), HashMap::<u32, u64>::new());
        for beat in 0..16u8 {
            for (part, notes) in CHORDS.iter().enumerate() {
                for &note in notes.iter() {
                    if part < 4 { k.send(&[0x80 | part as u8, note, 0]); }
                    k.send(&[0x90 | part as u8, note, 110 - (beat % 4)]);
                }
            }
            let until = k.microseconds() + 180_000;
            let mut step = 0u32;
            while k.microseconds() < until {
                let pc = k.m.cpu.pc;
                if inside.is_none() && pc == entry {
                    inside = Some((k.word(cost), k.m.soc.miss_hist.as_deref().unwrap().clone(), HashMap::new()));
                    began_at = k.m.soc.periph.cycles;
                    seen = [0; 5];
                    events.clear();
                    pcs.clear();
                    released = 0;
                    serial.clear();
                    serial_pcs.clear();
                }
                let was = k.m.soc.periph.cycles;
                if let Err(why) = k.m.run(1) { panic!("the firmware halted: {why}"); }
                if let Some((began, _, spent)) = inside.as_mut() {
                    *spent.entry(names.of(pc)).or_insert(0) += k.m.soc.periph.cycles - was;
                    *pcs.entry(pc).or_insert(0) += k.m.soc.periph.cycles - was;
                    step += 1;
                    if released < 2 {
                        *serial.entry(names.of(pc)).or_insert(0) += k.m.soc.periph.cycles - was;
                        *serial_pcs.entry(pc).or_insert(0) += k.m.soc.periph.cycles - was;
                        let claimed = k.word(jobs);
                        if released == 0 && claimed == 0 { released = 1; } else if released == 1 && claimed != 0 { released = 2; }
                    }
                    let at = (k.m.soc.periph.cycles - began_at) as f64 * 1e6 / hz;
                    for (slot, (what, core, offset)) in [("take", 0u32, 0u32), ("take", 1, 32), ("done", 0, 16), ("done", 1, 48), ("go", 0, 64)].into_iter().enumerate() {
                        let word = k.word(jobs + offset);
                        let mut fresh = word & !seen[slot];
                        if word > 0x3FFFFF { fresh = 0; } else { seen[slot] = word; }
                        while fresh != 0 {
                            events.push_str(&format!(" {what}:{core}:{}:{at:.2}", fresh.trailing_zeros()));
                            fresh &= fresh - 1;
                        }
                    }
                    if step % 8 == 0 && k.word(cost) != *began {
                        let (_, before, spent) = inside.take().unwrap();
                        let took = k.word(most_whole) as f64 / 24.0;
                        let parts: Vec<f64> = (0..NAMES.len() as u32).map(|n| k.word(cost + 4 + 4 * n) as f64 / 24.0).collect();
                        for b in 0..4 * NAMES.len() as u32 { k.m.soc.write8(cost + 4 + b, 0); }
                        let missed = k.m.soc.miss_hist.as_deref().unwrap().iter().filter_map(|(&at, &n)| {
                            let more = n - before.get(&at).copied().unwrap_or(0);
                            (more > 0).then_some((at, more))
                        }).collect();
                        timeline.push_str(&format!("{} took:{took:.2} hands:{:.2} mix:{:.2} end:{at:.2}{events}\n", blocks.len(), parts[8], parts[6]));
                        blocks.push(Block { took, parts, spent, missed, pcs: if took > 415.0 { std::mem::take(&mut pcs) } else { HashMap::new() }, serial: std::mem::take(&mut serial), serial_pcs: if took > 415.0 { std::mem::take(&mut serial_pcs) } else { HashMap::new() } });
                    }
                } else {
                    step += 1;
                    if step % 4096 == 0 { k.m.soc.usb.events.clear(); k.m.soc.usb.midi_take(); }
                }
            }
        }
        let audio: Vec<u8> = k.m.soc.periph.audio[played_from..].iter().flat_map(|s| s.to_le_bytes()).collect();
        std::fs::write(format!("{out}/audio.raw"), audio).unwrap();
        std::fs::write(format!("{out}/jobs.txt"), &timeline).unwrap();
        let heavy = blocks.iter().filter(|b| !b.pcs.is_empty()).count().max(1) as f64;
        let mut at_pc: HashMap<u32, u64> = HashMap::new();
        for b in &blocks { for (&pc, &t) in &b.pcs { *at_pc.entry(pc).or_insert(0) += t; } }
        let mut at_pc: Vec<_> = at_pc.into_iter().collect();
        at_pc.sort();
        let listed: String = at_pc.iter().map(|&(pc, t)| format!("{pc:x} {:.4} {}\n", t as f64 * 1e6 / hz / heavy, names.of(pc))).collect();
        std::fs::write(format!("{out}/pcs.txt"), listed).unwrap();
        println!("{heavy} blocks above 415 us counted by address");
        let mut serial_at: HashMap<u32, u64> = HashMap::new();
        let mut serial_by: HashMap<&String, u64> = HashMap::new();
        for b in blocks.iter().filter(|b| !b.serial_pcs.is_empty()) {
            for (&pc, &t) in &b.serial_pcs { *serial_at.entry(pc).or_insert(0) += t; }
            for (name, t) in &b.serial { *serial_by.entry(name).or_insert(0) += t; }
        }
        let mut serial_at: Vec<_> = serial_at.into_iter().collect();
        serial_at.sort();
        let listed: String = serial_at.iter().map(|&(pc, t)| format!("{pc:x} {:.4} {}\n", t as f64 * 1e6 / hz / heavy, names.of(pc))).collect();
        std::fs::write(format!("{out}/serial.txt"), listed).unwrap();
        let mut serial_by: Vec<_> = serial_by.into_iter().collect();
        serial_by.sort_by(|a, c| c.1.cmp(&a.1));
        println!("before the jobs are released, mean us of those blocks: {:.1}: {}", serial_by.iter().map(|x| x.1).sum::<u64>() as f64 * 1e6 / hz / heavy, serial_by.iter().take(50).map(|(name, t)| format!("{name} {:.2}", *t as f64 * 1e6 / hz / heavy)).collect::<Vec<_>>().join(", "));
        let mut took: Vec<f64> = blocks.iter().map(|b| b.took).collect();
        took.sort_by(f64::total_cmp);
        println!("{} blocks seen; us per block: median {:.1}, 99% {:.1}, most {:.1}", took.len(), took[took.len() / 2], took[took.len() * 99 / 100], took[took.len() - 1]);
        let core_misses = |b: &Block, core: u64| b.missed.iter().filter(|m| m.0 >> 32 == core).map(|m| m.1).sum::<u64>();
        for core in 0..2u64 {
            let mut all: Vec<u64> = blocks.iter().map(|b| core_misses(b, core)).collect();
            all.sort();
            let mut lines: HashMap<u32, u64> = HashMap::new();
            for b in &blocks { for &(at, n) in b.missed.iter().filter(|m| m.0 >> 32 == core) { *lines.entry(at as u32).or_insert(0) += n; } }
            let mut lines: Vec<_> = lines.into_iter().collect();
            lines.sort_by(|a, b| b.1.cmp(&a.1).then(a.0.cmp(&b.0)));
            println!("core {core}: flash misses in a block: median {}, 99% {}, most {}; {} lines in all", all[all.len() / 2], all[all.len() * 99 / 100], all[all.len() - 1], lines.len());
            for (at, n) in lines.iter().take(260) { println!("  core {core} line {at:08x} missed {n:6} {}", names.line(*at)); }
        }
        let mut order: Vec<usize> = (0..blocks.len()).collect();
        order.sort_by(|&x, &y| blocks[y].took.total_cmp(&blocks[x].took));
        for &n in order.iter().take(6) {
            let b = &blocks[n];
            let mut spent: Vec<_> = b.spent.iter().collect();
            spent.sort_by(|a, c| c.1.cmp(a.1));
            println!("block {n}: {:.1} us, misses core0 {} core1 {}", b.took, core_misses(b, 0), core_misses(b, 1));
            println!("  parts: {}", NAMES.iter().zip(&b.parts).map(|(n, v)| format!("{n} {v:.1}")).collect::<Vec<_>>().join(", "));
            let mut first: Vec<_> = b.serial.iter().collect();
            first.sort_by(|a, c| c.1.cmp(a.1));
            println!("  before the release {:.1}: {}", first.iter().map(|x| *x.1).sum::<u64>() as f64 * 1e6 / hz, first.iter().take(30).map(|(name, t)| format!("{name} {:.1}", **t as f64 * 1e6 / hz)).collect::<Vec<_>>().join(", "));
            println!("  time by function: {}", spent.iter().take(40).map(|(name, t)| format!("{name} {:.1}", **t as f64 * 1e6 / hz)).collect::<Vec<_>>().join(", "));
            println!("  core0 lines: {}", b.missed.iter().filter(|m| m.0 >> 32 == 0).map(|m| format!("{:08x} x{} {}", m.0 as u32, m.1, names.line(m.0 as u32))).collect::<Vec<_>>().join(", "));
        }
        println!("mean us a block by part: {}", NAMES.iter().enumerate().map(|(i, n)| format!("{n} {:.1}", blocks.iter().map(|b| b.parts[i]).sum::<f64>() / blocks.len() as f64)).collect::<Vec<_>>().join(", "));
        let mut mean: HashMap<&String, u64> = HashMap::new();
        for b in &blocks { for (name, t) in &b.spent { *mean.entry(name).or_insert(0) += t; } }
        let mut mean: Vec<_> = mean.into_iter().collect();
        mean.sort_by(|a, c| c.1.cmp(&a.1));
        println!("mean us a block by function: {}", mean.iter().take(50).map(|(name, t)| format!("{name} {:.2}", *t as f64 * 1e6 / hz / blocks.len() as f64)).collect::<Vec<_>>().join(", "));
    }
}

fn main() {
    fit::probe();
}

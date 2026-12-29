mod fit {
    include!("../src/bin/fit.rs");
    pub fn probe() {
        let a: Vec<String> = std::env::args().collect();
        let package = std::fs::read(&a[1]).expect("package");
        let (folder, pictures) = (a[2].as_str(), a[3].as_str());
        let starts: u64 = a[4].parse().unwrap();
        let cached = a[5] == "cache";
        let cost = symbol(folder, "instrument_cost").expect("instrument_cost");
        let at = |name: &str| cost + 4 + 4 * NAMES.iter().position(|n| *n == name).unwrap() as u32;
        let next = std::sync::atomic::AtomicU64::new(0);
        let found = std::sync::Mutex::new(vec![]);
        std::thread::scope(|s| for _ in 0..4 {
            s.spawn(|| loop {
                let n = next.fetch_add(1, std::sync::atomic::Ordering::Relaxed);
                if n >= starts { break; }
                let mut k = Keyboard::on(&package, "phase", pictures, true, None);
                if !cached { k.m.soc.xip_cache = None; }
                let hz = k.m.soc.periph.hz as f64;
                k.wait(2500);
                let later = k.m.soc.periph.cycles + (hz * 32.0 / 44100.0) as u64 * n / starts;
                while k.m.soc.periph.cycles < later { k.m.run(8).unwrap(); }
                for channel in 0..5u8 { for control in [91, 93, 71, 75] { k.send(&[0xB0 | channel, control, 90]); } }
                k.wait(200);
                move_everything(&mut k);
                for i in 0..1 + 2 * NAMES.len() as u32 { for b in 0..4 { k.m.soc.write8(cost + i * 4 + b, 0); } }
                k.forget();
                k.m.soc.miss_hist = Some(Default::default());
                for beat in 0..16u8 {
                    for (part, notes) in CHORDS.iter().enumerate() {
                        for &note in notes.iter() {
                            if part < 4 { k.send(&[0x80 | part as u8, note, 0]); }
                            k.send(&[0x90 | part as u8, note, 110 - (beat % 4)]);
                        }
                    }
                    k.wait(180);
                }
                let mut us = |name: &str| k.word(at(name)) as f64 / 24.0;
                let (whole, hands, mix, effects) = (us("whole"), us("hands"), us("mix"), us("effects"));
                let blocks = k.word(cost).max(1);
                let misses: Vec<f64> = (0..2u64).map(|core| k.m.soc.miss_hist.as_deref().unwrap().iter().filter(|m| m.0 >> 32 == core).map(|m| *m.1).sum::<u64>() as f64 / blocks as f64).collect();
                found.lock().unwrap().push((n, whole, hands, mix, effects, misses[0], misses[1]));
            });
        });
        let mut found = found.into_inner().unwrap();
        found.sort_by_key(|f| f.0);
        for f in &found { println!("start {:2} of a block: first core {:6.1} us at most, hands {:6.1}, mix {:5.1}, effects {:5.1}, flash misses a block {:.2} {:.2}", f.0, f.1, f.2, f.3, f.4, f.5, f.6); }
        let mut whole: Vec<f64> = found.iter().map(|f| f.1).collect();
        whole.sort_by(f64::total_cmp);
        println!("{} starts, flash cache {}: first core least {:.1}, median {:.1}, most {:.1} us", whole.len(), if cached { "on" } else { "off" }, whole[0], whole[whole.len() / 2], whole[whole.len() - 1]);
    }
}

fn main() {
    fit::probe();
}

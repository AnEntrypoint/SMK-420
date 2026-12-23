use smk37::keyboard::*;
use smk37::update::*;
use smk37::Report;

const CALIBRATION: std::ops::Range<usize> = 0xC1000..0xC122C;

fn starts(package: &[u8], name: &str, flash: &[u8], pictures: &str, ours: bool, r: &mut Report) -> Vec<u8> {
    let mut k = Keyboard::on(package, name, pictures, false, Some(flash));
    guard(&mut k);
    k.wait(6000);
    k.picture("start");
    let answer = k.asks_who();
    r.expect(&format!("{name}: it starts and answers {answer:?}"), !answer.is_empty());
    if ours {
        k.forget();
        k.key(20, true);
        k.wait(300);
        r.expect(&format!("{name}: it sounds"), k.loudest() > 200);
        k.key(20, false);
        let changed = sectors_apart(flash, &k.flash());
        r.expect(&format!("{name}: its first start clears at most the staging place"), changed.iter().all(|&at| at >= 0xBB000 && at < 0xC0000));
        let left = k.flash();
        let mut again = Keyboard::on(package, name, pictures, false, Some(&left));
        again.wait(6000);
        r.expect(&format!("{name}: its second start writes nothing at all"), again.writes.is_empty() && again.flash() == left);
    }
    println!("  {name}: its start changes the sectors {:05x?}", sectors_apart(flash, &k.flash()));
    r.expect(&format!("{name}: the calibration stays"), k.flash()[CALIBRATION] == flash[CALIBRATION]);
    k.flash()
}

fn main() {
    let a: Vec<String> = std::env::args().collect();
    let read = |name: &str| std::fs::read(format!("{}/../{name}", a[3])).expect("package");
    let ours = std::fs::read(&a[1]).expect("package");
    let (stock, dee, melodee) = (read("stock-016.fwsc"), read("smk-dee.fwsc"), read("melodee.fwsc"));
    let mut r = Report::default();

    let used = as_the_maker_left_it(&stock);
    r.expect("V016's first start leaves its end mark", has_mark(&used));
    let mut damaged = with_calibration(&stock, &used, false);
    for b in &mut damaged[0x8000..0x10000] { *b = 0; }
    let silent = std::panic::catch_unwind(|| {
        let mut k = Keyboard::on(&stock, "V016 damaged", ".", false, Some(&damaged));
        k.wait(6000);
        k.asks_who().is_empty()
    }).unwrap_or(true);
    r.expect("a damaged V016 is seen not to answer", silent);
    let mut unmarked = with_calibration(&stock, &used, false);
    for b in &mut unmarked[MARK..MARK + 8] { *b = 0xFF; }
    let mut k = Keyboard::on(&stock, "V016 without its mark", ".", false, Some(&unmarked));
    k.wait(8000);
    r.expect("without its end mark V016 loses the calibration, as on the real keyboard", k.flash()[CALIBRATION] != unmarked[CALIBRATION]);

    for own_bootloader in [false, true] {
        println!("== {} bootloader: V016, then ours", if own_bootloader { "another" } else { "the maker's" });
        let before = with_calibration(&stock, &used, own_bootloader);
        let settled = starts(&stock, "V016", &before, &a[2], false, &mut r);
        let Some(new) = install(&stock, "V016", &settled, &ours, &mut r) else { r.expect("ours installs", false); continue; };
        r.expect("the installed application is the package's", Keyboard::on(&ours, "fresh", ".", false, None).flash()[0x4000..0x93000] == new.flash[0x4000..0x93000]);
        println!("  from V016 to ours the sectors above the application changed: {:05x?}", sectors_apart(&settled, &new.flash).into_iter().filter(|&at| at >= 0x9D000).collect::<Vec<_>>());
        r.expect("V016 still finds its mark", has_mark(&new.flash));
        finish_after_a_cut(&new, &ours, &mut r);
        let running = starts(&ours, "ours", &new.flash, &a[2], true, &mut r);
        let refused = stage(&ours, "ours", &running, &stock, &mut r).is_err();
        r.expect("ours refuses V016 before anything is erased", refused);
        let same = install(&ours, "ours", &running, &ours, &mut r).is_some_and(|again| again.flash[0x4000..0x9D000] == running[0x4000..0x9D000]);
        r.expect("ours updates itself", same);
        let mut left = running.clone();
        left[0x4000..0x9D000].copy_from_slice(&settled[0x4000..0x9D000]);
        starts(&stock, "V016 on what ours leaves behind", &left, &a[2], false, &mut r);
        let after = starts(&stock, "V016 restored in download mode", &restored_in_download_mode(&settled, &running), &a[2], false, &mut r);
        r.expect("the restore keeps the bootloader", after[..0x4000] == running[..0x4000]);
        for (i, cut) in new.cuts.iter().enumerate() {
            starts(&stock, &format!("V016 restored after cut {}", i + 1), &restored_in_download_mode(&settled, cut), &a[2], false, &mut r);
        }
        for (name, package) in [("SMK-dee", &dee), ("Melodee", &melodee)] {
            println!("== {} bootloader: {name}, then ours; then V016 for comparison only", if own_bootloader { "another" } else { "the maker's" });
            let flash = with_calibration(package, &used, own_bootloader);
            if let Some(new) = install(package, name, &flash, &ours, &mut r) { starts(&ours, &format!("ours after {name}"), &new.flash, &a[2], true, &mut r); }
            else { r.expect(&format!("ours installs from {name}"), false); }
            let theirs = std::panic::catch_unwind(|| {
                let mut seen = Report::default();
                let back = install(package, name, &flash, &stock, &mut seen).is_some();
                (back, seen.failed)
            });
            println!("  not ours, for comparison: V016 from {name}: installed and checks failed {theirs:?}");
        }
    }
    std::process::exit((r.failed > 0) as i32);
}

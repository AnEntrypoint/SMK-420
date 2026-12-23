use smk37::keyboard::*;
use smk37::update::*;
use smk37::Report;

fn starts(package: &[u8], name: &str, flash: &[u8], pictures: &str, quiet_start: bool, r: &mut Report) -> Vec<u8> {
    let mut k = Keyboard::on(package, name, pictures, false, Some(flash));
    guard(&mut k);
    k.wait(6000);
    k.picture("start");
    k.forget();
    k.key(20, true);
    k.wait(300);
    r.expect(&format!("{name}: it starts and sounds"), k.loudest() > 200);
    k.key(20, false);
    if quiet_start { r.expect(&format!("{name}: its start leaves the guarded sectors alone"), k.touched.is_empty()); }
    else { println!("  {name}: its start changes the guarded sectors {:x?}", k.touched); }
    k.flash()
}

fn main() {
    let a: Vec<String> = std::env::args().collect();
    let read = |name: &str| std::fs::read(format!("{}/../{name}", a[3])).expect("package");
    let ours = std::fs::read(&a[1]).expect("package");
    let (stock, dee, melodee) = (read("stock-016.fwsc"), read("smk-dee.fwsc"), read("melodee.fwsc"));
    let mut r = Report::default();

    for own_bootloader in [false, true] {
        println!("== {} bootloader: V016, then ours", if own_bootloader { "another" } else { "the maker's" });
        let before = with_calibration(&stock, own_bootloader);
        let settled = starts(&stock, "V016", &before, &a[2], false, &mut r);
        r.expect("the watch sees what V016's own start changes", settled[0xC0000..0xC3000] != before[0xC0000..0xC3000]);
        let Some(new) = install(&stock, "V016", &before, &ours, &mut r) else { r.expect("ours installs", false); continue; };
        r.expect("the installed application is the package's", Keyboard::on(&ours, "fresh", ".", false, None).flash()[0x4000..0x93000] == new.flash[0x4000..0x93000]);
        finish_after_a_cut(&new, &ours, &mut r);
        let running = starts(&ours, "ours", &new.flash, &a[2], true, &mut r);
        let restored = restored_in_download_mode(&settled, &running);
        let after = starts(&stock, "V016 restored in download mode", &restored, &a[2], false, &mut r);
        r.expect("the restore keeps the bootloader and brings the calibration back", after[..0x4000] == running[..0x4000] && after[0xC1000..0xC122C] == settled[0xC1000..0xC122C]);
        for (i, cut) in new.cuts.iter().enumerate() {
            starts(&stock, &format!("V016 restored after cut {}", i + 1), &restored_in_download_mode(&settled, cut), &a[2], false, &mut r);
        }
        for (name, package, flash) in [("ours", &ours, running), ("SMK-dee", &dee, with_calibration(&dee, own_bootloader)), ("Melodee", &melodee, with_calibration(&melodee, own_bootloader))] {
            println!("== {} bootloader: {name}, then V016", if own_bootloader { "another" } else { "the maker's" });
            let back = install(package, name, &flash, &stock, &mut r);
            r.expect(if own_bootloader { "V016 is refused, for it would replace the bootloader" } else { "V016 installs" }, back.is_none() == own_bootloader);
            if let Some(back) = back {
                finish_after_a_cut(&back, &stock, &mut r);
                starts(&stock, &format!("V016 after {name}"), &back.flash, &a[2], false, &mut r);
            }
        }
    }
    std::process::exit((r.failed > 0) as i32);
}

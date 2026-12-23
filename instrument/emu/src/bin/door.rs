use fm1_core::Bus;
use fm1_soc::{smk, Action};
use smk37::keyboard::*;
use smk37::Report;

const MAILBOX: u32 = 0x01C7FD80;
const WORD: &[u8] = b"usb_update_mode";

struct End { download: Option<u64>, dark: bool, plain: bool, sounds: bool }

fn start(package: &[u8], folder: &str, flash: Option<&[u8]>, buttons: &[u8], let_go_ms: u64) -> End {
    let mut k = Keyboard::on(package, "door", &format!("{folder}/pictures"), false, flash);
    for &b in buttons { k.act(Action::Key { id: smk::BTN0 + b, down: true }); }
    let ready = symbol(folder, "_pool_start").expect("_pool_start");
    let operations = k.m.soc.flash.ops;
    let mut held = !buttons.is_empty();
    while k.microseconds() < 6_000_000 {
        let ms = k.microseconds() / 1000;
        if held && ms >= let_go_ms {
            held = false;
            for &b in buttons { k.act(Action::Key { id: smk::BTN0 + b, down: false }); }
        }
        if k.m.run(1000).is_err() { return End { download: None, dark: true, plain: true, sounds: false }; }
        if (0..WORD.len() as u32).all(|i| k.m.soc.read8(MAILBOX + i) == WORD[i as usize]) {
            let dark = k.m.soc.lcd.fb.iter().all(|&p| p == 0);
            let plain = k.m.soc.flash.ops == operations && k.word(ready) == 0;
            return End { download: Some(ms), dark, plain, sounds: false };
        }
    }
    k.forget();
    k.key(20, true);
    k.wait(300);
    k.key(20, false);
    End { download: None, dark: false, plain: false, sounds: k.loudest() > 200 }
}

fn main() {
    let a: Vec<String> = std::env::args().collect();
    let package = std::fs::read(&a[1]).expect("package");
    let folder = &a[3];
    let mut r = Report::default();
    let held = start(&package, folder, None, &[KNOB_BANK, REC], 5000);
    println!("  both held from power-on: download mode after {:?} ms", held.download);
    r.expect("both held: download mode after about half a second", held.download.is_some_and(|ms| (450..900).contains(&ms)));
    r.expect("before the screen, the flash and the memory were touched", held.dark && held.plain);
    for (name, buttons, ms) in [
        ("nothing held", &[][..], 0),
        ("KNOB BANK alone", &[KNOB_BANK][..], 3000),
        ("REC alone", &[REC][..], 3000),
        ("a third button too", &[KNOB_BANK, REC, 5][..], 3000),
        ("another pair", &[KNOB_BANK, 16][..], 3000),
        ("let go after 300 ms", &[KNOB_BANK, REC][..], 300),
    ] {
        let end = start(&package, folder, None, buttons, ms);
        r.expect(&format!("{name}: it starts and sounds"), end.download.is_none() && end.sounds);
    }
    let rescue = start(&package, folder, None, &[OCTAVE_DOWN], 5000);
    println!("  OCTAVE- held from power-on: download mode after {:?} ms", rescue.download);
    r.expect("OCTAVE- alone: download mode by the stub", rescue.download.is_some());
    let bank = start(&package, folder, None, &[FADER_BANK], 3000);
    r.expect("FADER BANK alone: it starts and sounds", bank.download.is_none() && bank.sounds);
    let mut spoiled = Keyboard::on(&package, "door", &a[2], false, None).flash();
    let packed = (symbol(folder, "_rt_load").expect("_rt_load") - 0x0200_0000 + 0x4000) as usize;
    for byte in &mut spoiled[packed + 0x200..packed + 0x400] { *byte ^= 0x5A; }
    let broken = start(&package, folder, Some(&spoiled), &[], 0);
    r.expect("spoiled contents do not start", !broken.sounds);
    r.expect("spoiled contents, nothing held: download mode by itself", broken.download.is_some());
    std::process::exit((r.failed > 0) as i32);
}

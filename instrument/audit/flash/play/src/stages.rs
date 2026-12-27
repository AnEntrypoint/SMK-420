use crate::Files;
use fm1_core::Bus;
use fm1_soc::{smk, Action};
use smk37::keyboard::*;
use smk37::Report;
use std::panic::{catch_unwind, AssertUnwindSafe};

const FLASH_WINDOW: u32 = 0x0200_0000;
const APPLICATION: u32 = 0x0200_1000;
const MAILBOX: u32 = 0x01C7FD80;
const WORD: &[u8] = b"usb_update_mode";
const FOR_EVER: [u8; 2] = [0xF7, 0x9F];
const DEAF_FOR_EVER: [u8; 4] = [0x60, 0x00, 0xF7, 0x9F];
const RETURN: [u8; 2] = [0x80, 0x00];
const ANSWER_NO: [u8; 4] = [0x40, 0x20, 0x80, 0x00];
const AFTER_POWER: std::ops::Range<u64> = 450..1200;

#[derive(Clone, Copy, PartialEq)]
enum Press { Never, FromPowerOn, After(u64) }

struct Seen { reached: bool, download: Option<u64>, resets: u32, halted: Option<String>, first: Option<(u64, u32)> }

fn starts(f: &Files, patches: &[(u32, &[u8])], press: Press, limit_ms: u64) -> Seen {
    let mut k = Keyboard::on(&f.ours, "stages", &f.out, false, None);
    let whole = k.m.soc.xip.clone();
    let (mut spoiled, mut resets_seen) = (false, k.m.soc.resets);
    let hold = |k: &mut Keyboard| for b in [KNOB_BANK, REC] { k.act(Action::Key { id: smk::BTN0 + b, down: true }); };
    if press == Press::FromPowerOn { hold(&mut k); }
    let place = patches.first().map(|(at, bytes)| *at..=at + bytes.len() as u32);
    let mut seen = Seen { reached: place.is_none(), download: None, resets: 0, halted: None, first: None };
    let (mut pressed, from) = (press == Press::FromPowerOn, k.m.soc.resets);
    loop {
        let ms = k.microseconds() / 1000;
        if ms >= limit_ms { break; }
        if let Press::After(when) = press { if !pressed && ms >= when { pressed = true; hold(&mut k); } }
        let pc = k.m.cpu.pc;
        if k.m.soc.resets != resets_seen {
            resets_seen = k.m.soc.resets;
            spoiled = false;
            for (at, bytes) in patches { let from = (at - FLASH_WINDOW) as usize; k.m.soc.xip[from..from + bytes.len()].copy_from_slice(&whole[from..from + bytes.len()]); }
        }
        if !spoiled && pc >= APPLICATION {
            spoiled = true;
            for (at, bytes) in patches { let from = (at - FLASH_WINDOW) as usize; k.m.soc.xip[from..from + bytes.len()].copy_from_slice(bytes); }
        }
        if let Err(why) = k.m.run(if spoiled { 1000 } else { 100 }) { seen.halted = Some(why); break; }
        if seen.first.is_none() && k.m.soc.resets != from { seen.first = Some((ms, pc)); }
        seen.reached |= place.as_ref().is_some_and(|span| span.contains(&k.m.cpu.pc));
        if (0..WORD.len() as u32).all(|i| k.m.soc.read8(MAILBOX + i) == WORD[i as usize]) { seen.download = Some(k.microseconds() / 1000); break; }
    }
    seen.resets = k.m.soc.resets as u32 - from as u32;
    seen
}

fn told(seen: &Seen) -> String {
    let end = match (&seen.download, &seen.halted) { (Some(ms), _) => format!("download mode after {ms} ms"), (None, Some(why)) => format!("the emulator halted: {why}"), _ => "no download mode".into() };
    let first = seen.first.map(|(ms, pc)| format!(", the first at {ms} ms from {pc:08x}")).unwrap_or_default();
    format!("{end}, {} restarts{first}", seen.resets)
}

pub fn stages(f: &Files, r: &mut Report) {
    let has_door = symbol(&f.symbols, "door_held").is_some();
    let whole = starts(f, &[], Press::Never, 12_000);
    r.expect(&format!("K16 nothing stuck: it starts and stays: {}", told(&whole)), whole.download.is_none() && whole.resets == 0 && whole.halted.is_none());
    let mut changed = Keyboard::on(&f.ours, "changed", &f.out, false, None);
    let last = symbol(&f.symbols, "fm1_main").expect("fm1_main") - FLASH_WINDOW;
    changed.m.soc.xip[last as usize] ^= 1;
    let caught = catch_unwind(AssertUnwindSafe(|| { changed.wait(3000); (0..WORD.len() as u32).all(|i| changed.m.soc.read8(MAILBOX + i) == WORD[i as usize]) }));
    println!("  one wrong bit in the application: the boot stub's own check ends in download mode {caught:?}");
    if has_door {
        let free = starts(f, &[], Press::FromPowerOn, 6_000);
        r.expect(&format!("K17 nothing stuck, both buttons held from power-on: {}", told(&free)), free.download.is_some_and(|ms| AFTER_POWER.contains(&ms)));
    }
    println!("  the door is {} this build", if has_door { "in" } else { "not in" });
    let usb_name = if symbol(&f.symbols, "usb_start").is_some() { "usb_start" } else { "usb_prepare" };
    for (stage, name, patch) in [
        ("before memory is cleared, in the door itself", "door_held", &FOR_EVER[..]),
        ("in unpacking", "boot_lzma", &FOR_EVER[..]),
        ("at the entry of the main program", "fm1_main", &FOR_EVER[..]),
        ("in the screen", "lcd_fill", &FOR_EVER[..]),
        ("in the flash check", "ota_boot_cleanup", &FOR_EVER[..]),
        ("in USB", usb_name, &FOR_EVER[..]),
        ("in USB with interrupts closed", usb_name, &DEAF_FOR_EVER[..]),
        ("in the second core", "fm1_core1_start", &FOR_EVER[..]),
    ] {
        let Some(at) = symbol(&f.symbols, name) else { println!("  {stage}: {name} is not a function of its own in this build, not tried"); continue };
        let alone = starts(f, &[(at, patch)], Press::Never, 60_000);
        println!("  stuck {stage}, nobody presses: {}", told(&alone));
        if name == "fm1_core1_start" { println!("  the place was {}reached", if alone.reached { "" } else { "not " }); }
        else { r.expect(&format!("K16 stuck {stage}: the place is reached and download mode opens without a cut of power: {}", told(&alone)), alone.reached && alone.download.is_some()); }
        if !has_door || name == "door_held" { continue; }
        let held = starts(f, &[(at, patch)], Press::FromPowerOn, 6_000);
        r.expect(&format!("K17 stuck {stage}, both buttons held from power-on: {}", told(&held)), held.resets == 1 && held.download.is_some_and(|ms| AFTER_POWER.contains(&ms)));
        let later = starts(f, &[(at, patch)], Press::After(3_000), 30_000);
        println!("  stuck {stage}, both held only after 3 s: {}", told(&later));
    }
    let first = symbol(&f.symbols, "fm1_cstart").expect("fm1_cstart");
    println!("  stuck in the first instruction, before the watchdog is armed: {}", told(&starts(f, &[(first, &FOR_EVER)], Press::FromPowerOn, 60_000)));
    let Some(usb) = symbol(&f.symbols, usb_name) else { println!("  {usb_name} is not a function of its own in this build: USB dead not tried"); return };
    let gives_up: &[u8] = if usb_name == "usb_start" { &RETURN } else { &ANSWER_NO };
    println!("  USB dead, all else works, nobody presses: {}", told(&starts(f, &[(usb, gives_up)], Press::Never, 40_000)));
    if has_door {
        let door = symbol(&f.symbols, "door_held").unwrap();
        let dead = starts(f, &[(usb, gives_up)], Press::FromPowerOn, 6_000);
        r.expect(&format!("K18 USB dead, all else works, both held from power-on: {}", told(&dead)), dead.download.is_some_and(|ms| AFTER_POWER.contains(&ms)));
        let shut = starts(f, &[(door, &ANSWER_NO)], Press::FromPowerOn, 6_000);
        r.expect(&format!("K19 a door that always answers no is seen: {}", told(&shut)), shut.download.is_none() && shut.halted.is_none());
    }
}

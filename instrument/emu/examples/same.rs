use fm1_core::Bus;
use smk37::keyboard::*;

const CHORDS: [&[u8]; 5] = [&[36, 43], &[60, 67], &[60, 63, 67, 70], &[48, 55, 60, 63, 67], &[36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 46, 47]];
const FIRST_BLOCK: u32 = 6000;
const BEAT_BLOCKS: u32 = 248;
const BEATS: u32 = 16;
const BLOCKS_A_MESSAGE: u32 = 4;

fn until_block(k: &mut Keyboard, counter: u32, block: u32) {
    while k.word(counter) < block {
        if let Err(why) = k.m.run(50) { panic!("the firmware halted: {why}"); }
        k.m.soc.usb.events.clear();
        k.m.soc.usb.midi_take();
    }
}

fn main() {
    let a: Vec<String> = std::env::args().collect();
    let package = std::fs::read(&a[1]).expect("package");
    let (pictures, folder, out) = (&a[2], &a[3], &a[4]);
    let counter = symbol(folder, "instrument_cost").expect("instrument_cost");
    let mut k = Keyboard::on(&package, "same", pictures, false, None);
    until_block(&mut k, counter, FIRST_BLOCK - 400);
    for (n, message) in (0..5u8).flat_map(|channel| [91, 93, 71, 75].map(|control| [0xB0 | channel, control, 90])).enumerate() {
        until_block(&mut k, counter, FIRST_BLOCK - 400 + n as u32 * BLOCKS_A_MESSAGE);
        k.send(&message);
    }
    until_block(&mut k, counter, FIRST_BLOCK);
    let from = k.m.soc.periph.audio.len();
    for beat in 0..BEATS {
        let mut messages = vec![];
        for (part, notes) in CHORDS.iter().enumerate() {
            for &note in notes.iter() {
                if part < 4 { messages.push([0x80 | part as u8, note, 0]); }
                messages.push([0x90 | part as u8, note, 110 - (beat % 4) as u8]);
            }
        }
        assert!((messages.len() as u32) * BLOCKS_A_MESSAGE < BEAT_BLOCKS);
        for (n, message) in messages.iter().enumerate() {
            until_block(&mut k, counter, FIRST_BLOCK + beat * BEAT_BLOCKS + n as u32 * BLOCKS_A_MESSAGE);
            k.send(message);
        }
    }
    until_block(&mut k, counter, FIRST_BLOCK + BEATS * BEAT_BLOCKS);
    let audio: Vec<u8> = k.m.soc.periph.audio[from..].iter().flat_map(|s| s.to_le_bytes()).collect();
    let loudest = k.m.soc.periph.audio[from..].iter().map(|s| s.unsigned_abs()).max().unwrap_or(0);
    println!("{} frames, loudest {loudest}, late blocks and starved halves {} {}", audio.len() / 4, k.word(symbol(folder, "smk_sound").expect("smk_sound") + 4), k.starved());
    std::fs::write(out, audio).unwrap();
}

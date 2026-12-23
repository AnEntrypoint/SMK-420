use fm1_soc::check::{Checks, Kind, StackLimit, Symbol};
use fm1_soc::faults::{FaultKind, Faults};
use smk37::keyboard::Keyboard;
use smk37_audit::*;
use std::collections::BTreeMap;

const PLANTED: [(&str, &[Kind]); 4] = [
    ("planted_unset", &[Kind::UndefinedBranch]),
    ("planted_race", &[Kind::Race]),
    ("planted_loses", &[Kind::LostUpdate]),
    ("planted_beyond", &[Kind::WroteOutside, Kind::IndexedOutside]),
];
const SHOWN_OF_A_KIND: usize = 40;

fn main() {
    let a: Vec<String> = std::env::args().collect();
    let (package, folder, planted) = (std::fs::read(&a[1]).expect("package"), &a[2], a.iter().any(|x| x == "planted"));
    let ms: u64 = a[3].parse().unwrap();
    let seed: Option<u64> = std::env::var("FAULTS").ok().and_then(|s| s.parse().ok());
    let all = symbols(folder);
    let mut k = Keyboard::on(&package, "watched", folder, false, None);
    k.m.soc.radio_on();
    let at = |name: &str| at_of(&all, name);
    let stack = |name: &str, low: &str, high: &str| Some(StackLimit { name: name.into(), low: at(low)?, high: at(high)? });
    let stack_limits: Vec<StackLimit> = [stack("main", "_ustack_lo", "_ustack_top"), stack("interrupts", "_sstack_lo", "_sstack_top"), stack("second core", "_cpu1_stacks_lo", "_cpu1_stacks_hi")].into_iter().flatten().collect();
    let known: Vec<Symbol> = all.iter().filter(|s| !s.section.starts_with('*') && !s.name.starts_with('.')).map(|s| Symbol { name: s.name.clone(), address: s.at, size: s.length, is_code: s.code }).collect();
    println!("{} names, {} stacks", known.len(), stack_limits.len());
    if let Some(seed) = seed {
        let faults = Faults::from_seed(seed, &FaultKind::ALL, 1_500_000..ms * 1000);
        print!("{faults}");
        faults.apply(&mut k.m);
    }
    k.m.check(Checks { stop: false, late_us: 700.0, symbols: known, stack_limits, ..Checks::default() });
    k.wait(2500);
    k.m.soc.radio.central.connect(9, 247);
    random_playing(&mut k, &mut Dice(7), ms);
    println!("played {} ms, peak {}, {} resets", k.microseconds() / 1000, k.loudest(), k.m.soc.resets);
    if let Some(f) = k.m.faults() { for (at, what) in f.happened() { println!("at {at} us {what}"); } }
    let mut kinds: BTreeMap<Kind, Vec<(u32, String)>> = BTreeMap::new();
    for f in k.m.findings() { kinds.entry(f.kind).or_default().push((f.times, f.text.clone())); }
    let count: BTreeMap<_, _> = kinds.iter().map(|(kind, all)| (*kind, all.len())).collect();
    println!("findings: {count:?}");
    for (kind, found) in &kinds {
        println!("== {kind:?}");
        for (times, text) in found.iter().take(SHOWN_OF_A_KIND) { println!("  {times} times: {}", text.chars().take(420).collect::<String>()); }
    }
    for s in k.m.stacks() { println!("stack core {} level {:?} from {:#010x}: {} bytes, deepest at {}", s.core, s.interrupt_level, s.from, s.depth(), named(&all, s.pc, true)); }
    for i in k.m.interrupts() { println!("{i:?}"); }
    let covered = k.m.covered();
    let ran = |s: &Listed| covered.iter().map(|r| r.end.min(s.at + s.length).saturating_sub(r.start.max(s.at))).sum::<u32>();
    let code: Vec<&Listed> = all.iter().filter(|s| s.code && s.length > 0).collect();
    let whole: u32 = code.iter().map(|s| s.length).sum();
    let touched: u32 = code.iter().map(|s| ran(s)).sum();
    println!("covered {touched} of {whole} bytes of code, {} of {} functions", code.iter().filter(|s| ran(s) > 0).count(), code.len());
    let mut least: Vec<(u32, &str)> = code.iter().map(|s| (s.length - ran(s), s.name.as_str())).filter(|x| x.0 > 40).collect();
    least.sort_by(|x, y| y.cmp(x));
    println!("bytes not run: {}", least.iter().take(110).map(|(n, s)| format!("{s} {n}")).collect::<Vec<_>>().join(", "));
    if planted {
        let seen: Vec<&str> = PLANTED.iter().filter(|(name, of)| of.iter().any(|kind| kinds.get(kind).is_some_and(|all| all.iter().any(|(_, text)| text.contains(name))))).map(|(name, _)| *name).collect();
        println!("== planted faults seen: {seen:?}");
        std::process::exit((seen.len() < PLANTED.len()) as i32);
    }
    std::process::exit(k.m.findings().iter().any(|f| f.kind.stops() || matches!(f.kind, Kind::Race | Kind::LostUpdate)) as i32);
}

import pathlib, sys

path = pathlib.Path(sys.argv[1]) / 'crates/smk37-live/src/cases.rs'
assert not (pathlib.Path(sys.argv[1]) / '.git').exists(), 'only a copy is broken, never the checkout'
text = path.read_text()


def put(old, new, times=1):
    global text
    assert text.count(old) == times, (text.count(old), old)
    text = text.replace(old, new)


assert text.count('self.k.act(') > 8 and text.count('self.k.send(') > 2
text = text.replace('self.k.act(', 'self.act(').replace('self.k.send(', 'self.send(')
put('    problems: Vec<Problem>,\n}\n\nstruct NotHere', '    problems: Vec<Problem>,\n    skew: u64,\n    dead: String,\n    frozen: bool,\n    stale: HashMap<u32, u8>,\n}\n\nstruct NotHere')
put('problems: vec![] })', 'problems: vec![], skew: 0, dead: String::new(), frozen: false, stale: HashMap::new() })')
put('fn now(&self) -> u64 { self.k.microseconds() / 1000 }', '''fn now(&self) -> u64 { (self.k.microseconds() + self.skew) / 1000 }
    fn act(&mut self, a: Action) { if self.dead != "deaf" { self.k.act(a); } }
    fn send(&mut self, b: &[u8]) { if self.dead != "deaf" { self.k.send(b); } }
    fn seen(&mut self, at: u32) -> u8 { self.stale.get(&at).copied().unwrap_or_else(|| self.k.m.soc.read8(at)) }''')
put('            self.k.wait(1);\n', '            if self.frozen { self.skew += 1000; } else { self.k.wait(1); }\n')
text = text.replace('self.k.m.soc.read8(at + i)', 'self.seen(at + i)').replace('i16::from_le_bytes([self.k.m.soc.read8(at), self.k.m.soc.read8(at + 1)])', 'i16::from_le_bytes([self.seen(at), self.seen(at + 1)])')
assert text.count('self.k.m.soc.read8(') == 1 and text.count('self.seen(') == 3
put('        let from = self.k.m.soc.periph.audio.len();\n        let mut at = 0;\n', '        self.dead = std::env::var("DEAD").unwrap_or_default();\n        self.frozen = self.dead == "frozen";\n        if self.dead == "stale" { for at in self.known.shown..self.known.shown + 696 { let b = self.k.m.soc.read8(at); self.stale.insert(at, b); } }\n        let from = self.k.m.soc.periph.audio.len();\n        let mut at = 0;\n')
put('        let sound = Sound::after(before, heard);\n',
    '        let hush = if self.dead == "mute" || self.dead == "frozen" { vec![0i16; (ms as f32 * RATE / 1000.0) as usize * 2] } else { vec![] };\n        let sound = if hush.is_empty() { Sound::after(before, heard) } else { Sound::after(&[], &hush) };\n')
put('            self.around.insert(name.into(), Around::new(before, heard, &after, during.is_empty(), calm_before));\n',
    '            let (before, heard, after) = if hush.is_empty() { (before.to_vec(), heard.to_vec(), after) } else { (hush.clone(), hush.clone(), hush.clone()) };\n            self.around.insert(name.into(), Around::new(&before, &heard, &after, during.is_empty(), calm_before));\n')
put('self.looks.push(Look { at, pads: self.k.pads(), lamps });', '''let mut pads = self.k.pads();
                if self.dead == "bright" { pads[15] = 49; }
                self.looks.push(Look { at, pads, lamps });''')
path.write_text(text)
